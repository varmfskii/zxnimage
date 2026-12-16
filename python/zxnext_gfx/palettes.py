"""Palette construction, loading, and serialization for classic and Next modes."""

import math
from pathlib import Path
from PIL import Image

from .color import (
    MAX_PALETTE_COLORS,
    MAX_ULA_PALETTE_ENTRIES,
    RGB,
    ULANEXT_TIERS,
    next_8bit_byte_to_rgb,
    next_9bit_bytes_to_rgb,
    quantize_to_next_8bit_rgb,
    quantize_to_next_9bit,
    rgb_to_next_8bit_byte,
    rgb_to_next_9bit_bytes,
    rgb_to_ulaplus_byte,
)


def quantize_for_pal_bits(rgb: RGB, pal_bits: int = 9) -> RGB:
    """Quantize an RGB color to either Next 8-bit (pal_bits=8) or 9-bit (pal_bits=9) precision."""
    if pal_bits == 8:
        return quantize_to_next_8bit_rgb(rgb)
    if pal_bits == 9:
        return quantize_to_next_9bit(rgb)
    raise ValueError(f"pal_bits must be 8 or 9, got {pal_bits}")


def build_classic_16_palette(bright_black: RGB = (0, 0, 0)) -> list[RGB]:
    """Build the 16-color ULA/TS2068 palette (0..7 normal, 8..15 bright)."""
    return [
        (0, 0, 0),          # 0: Black
        (0, 0, 215),        # 1: Blue
        (215, 0, 0),        # 2: Red
        (215, 0, 215),      # 3: Magenta
        (0, 215, 0),        # 4: Green
        (0, 215, 215),      # 5: Cyan
        (215, 215, 0),      # 6: Yellow
        (215, 215, 215),    # 7: White
        bright_black,       # 8: Bright Black
        (0, 0, 255),        # 9: Bright Blue
        (255, 0, 0),        # 10: Bright Red
        (255, 0, 255),      # 11: Bright Magenta
        (0, 255, 0),        # 12: Bright Green
        (0, 255, 255),      # 13: Bright Cyan
        (255, 255, 0),      # 14: Bright Yellow
        (255, 255, 255),    # 15: Bright White
    ]


def build_9bit_helper_image(image: Image.Image) -> Image.Image:
    """Build a helper image quantized directly into Next 9-bit RGB space."""
    width, height = image.size
    src = image.convert("RGB")
    helper = Image.new("RGB", (width, height))
    src_px = src.load()
    dst_px = helper.load()
    cache: dict[RGB, RGB] = {}

    for y in range(height):
        for x in range(width):
            p = src_px[x, y]
            q = cache.get(p)
            if q is None:
                q = quantize_to_next_9bit(p)
                cache[p] = q
            dst_px[x, y] = q

    return helper


def build_indexed_palette(
    helper_9bit: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
) -> list[RGB]:
    """Build up to `palette_size` (2..256) quantized 9-bit palette colors ranked by frequency."""
    count = min(max(2, palette_size), MAX_ULA_PALETTE_ENTRIES)
    px = helper_9bit.load()
    freq: dict[RGB, int] = {}
    for y in range(helper_9bit.height):
        for x in range(helper_9bit.width):
            q = quantize_to_next_9bit(px[x, y])
            freq[q] = freq.get(q, 0) + 1

    ranked = [c for c, _ in sorted(freq.items(), key=lambda kv: kv[1], reverse=True)]
    pal: list[RGB] = []
    seen: set[RGB] = set()
    for c in ranked:
        if len(pal) >= count:
            break
        if c not in seen:
            seen.add(c)
            pal.append(c)
    while len(pal) < count:
        pal.append((0, 0, 0))
    return pal


def _weighted_median_cut_buckets(
    items: list[tuple[RGB, int]],
    target_buckets: int,
) -> list[list[tuple[RGB, int]]]:
    """Split weighted `(rgb, count)` items into up to `target_buckets` boxes via weighted median-cut."""
    if not items or target_buckets <= 0:
        return []
    buckets: list[list[tuple[RGB, int]]] = [items]

    while len(buckets) < target_buckets:
        splittable_idx = -1
        best_span = -1
        for idx, bucket in enumerate(buckets):
            if len(bucket) < 2:
                continue
            b_rs = [c[0] for c, _ in bucket]
            b_gs = [c[1] for c, _ in bucket]
            b_bs = [c[2] for c, _ in bucket]
            span = max(max(b_rs) - min(b_rs), max(b_gs) - min(b_gs), max(b_bs) - min(b_bs))
            if span > best_span:
                best_span = span
                splittable_idx = idx

        if splittable_idx < 0 or best_span == 0:
            break

        bucket = buckets.pop(splittable_idx)
        b_rs = [c[0] for c, _ in bucket]
        b_gs = [c[1] for c, _ in bucket]
        b_bs = [c[2] for c, _ in bucket]
        r_span = max(b_rs) - min(b_rs)
        g_span = max(b_gs) - min(b_gs)
        b_span = max(b_bs) - min(b_bs)

        if r_span >= g_span and r_span >= b_span:
            ch = 0
        elif g_span >= r_span and g_span >= b_span:
            ch = 1
        else:
            ch = 2

        bucket.sort(key=lambda item: item[0][ch])
        total_w = sum(w for _, w in bucket)
        half_w = total_w / 2.0
        acc = 0.0
        split_at = 1
        for i, (_, w) in enumerate(bucket[:-1], start=1):
            acc += w
            if acc >= half_w:
                split_at = i
                break

        buckets.append(bucket[:split_at])
        buckets.append(bucket[split_at:])

    return buckets


def _bucket_weighted_centroid_9bit(bucket: list[tuple[RGB, int]]) -> RGB:
    """Return the pixel-count weighted average RGB of `bucket` snapped to Next 9-bit RGB."""
    w_sum = sum(w for _, w in bucket)
    if w_sum <= 0:
        return bucket[0][0]
    r_avg = round(sum(c[0] * w for c, w in bucket) / w_sum)
    g_avg = round(sum(c[1] * w for c, w in bucket) / w_sum)
    b_avg = round(sum(c[2] * w for c, w in bucket) / w_sum)
    return quantize_to_next_9bit((r_avg, g_avg, b_avg))


def build_nodither_palette(
    image: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
) -> list[RGB]:
    """
    Build up to `palette_size` Next 9-bit colors using pure weighted median-cut
    (no corner anchors) so nearest-color no-dither matching minimizes average RGB error.
    """
    count = min(max(2, palette_size), MAX_PALETTE_COLORS)
    helper = build_9bit_helper_image(image)
    px = helper.load()
    freq: dict[RGB, int] = {}
    for y in range(helper.height):
        for x in range(helper.width):
            c = px[x, y]
            freq[c] = freq.get(c, 0) + 1

    items: list[tuple[RGB, int]] = list(freq.items())
    if not items:
        return [(0, 0, 0)] * count

    buckets = _weighted_median_cut_buckets(items, count)
    pal: list[RGB] = []
    seen: set[RGB] = set()

    for bucket in buckets:
        if len(pal) >= count:
            break
        avg = _bucket_weighted_centroid_9bit(bucket)
        if avg not in seen:
            seen.add(avg)
            pal.append(avg)

    if len(pal) < count:
        ranked_fallback = [c for c, _ in sorted(items, key=lambda kv: kv[1], reverse=True)]
        for c in ranked_fallback:
            if len(pal) >= count:
                break
            if c not in seen:
                seen.add(c)
                pal.append(c)

    while len(pal) < count:
        pal.append((0, 0, 0))

    return pal[:count]


def build_corner_mediancut_palette(
    image: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
) -> list[RGB]:
    """
    Build up to `palette_size` Next 9-bit colors for dithered modes (counts > 8) by:
      1. Finding the image's RGB bounding box and anchoring up to 8 corner colors
         (each geometric box corner snapped to the nearest occupied 9-bit color).
      2. Generating the remaining slots via weighted median-cut across the image's
         quantized 9-bit color histogram.
    """
    count = min(max(2, palette_size), MAX_PALETTE_COLORS)
    helper = build_9bit_helper_image(image)
    px = helper.load()
    freq: dict[RGB, int] = {}
    for y in range(helper.height):
        for x in range(helper.width):
            c = px[x, y]
            freq[c] = freq.get(c, 0) + 1

    items: list[tuple[RGB, int]] = list(freq.items())
    if not items:
        return [(0, 0, 0)] * count

    occupied = [c for c, _ in items]
    rs = [c[0] for c in occupied]
    gs = [c[1] for c in occupied]
    bs = [c[2] for c in occupied]
    r_bounds = (min(rs), max(rs))
    g_bounds = (min(gs), max(gs))
    b_bounds = (min(bs), max(bs))

    corner_order: list[RGB] = [
        (r_bounds[0], g_bounds[0], b_bounds[0]),
        (r_bounds[1], g_bounds[1], b_bounds[1]),
        (r_bounds[1], g_bounds[0], b_bounds[0]),
        (r_bounds[0], g_bounds[1], b_bounds[0]),
        (r_bounds[0], g_bounds[0], b_bounds[1]),
        (r_bounds[1], g_bounds[1], b_bounds[0]),
        (r_bounds[1], g_bounds[0], b_bounds[1]),
        (r_bounds[0], g_bounds[1], b_bounds[1]),
    ]

    pal: list[RGB] = []
    seen: set[RGB] = set()
    max_corners = min(count, 8)

    for target_corner in corner_order:
        if len(pal) >= max_corners:
            break
        nearest = min(
            occupied,
            key=lambda c: (
                (c[0] - target_corner[0]) ** 2
                + (c[1] - target_corner[1]) ** 2
                + (c[2] - target_corner[2]) ** 2
            ),
        )
        if nearest not in seen:
            seen.add(nearest)
            pal.append(nearest)

    remaining_slots = count - len(pal)
    if remaining_slots > 0:
        buckets = _weighted_median_cut_buckets(items, remaining_slots)
        for bucket in buckets:
            if len(pal) >= count:
                break
            avg = _bucket_weighted_centroid_9bit(bucket)
            if avg not in seen:
                seen.add(avg)
                pal.append(avg)

    if len(pal) < count:
        ranked_fallback = [c for c, _ in sorted(items, key=lambda kv: kv[1], reverse=True)]
        for c in ranked_fallback:
            if len(pal) >= count:
                break
            if c not in seen:
                seen.add(c)
                pal.append(c)

    while len(pal) < count:
        pal.append((0, 0, 0))

    return pal[:count]


def _looks_like_9bit_pairs(raw_bytes: bytes) -> bool:
    """
    Check whether an even-length byte buffer looks like 2-byte Next 9-bit entries
    rather than 1-byte-per-color 8-bit entries. In Next 9-bit entries, byte 1
    (index 2*i + 1) only uses bit 0 (`0x00` or `0x01`).
    """
    if len(raw_bytes) < 2 or len(raw_bytes) % 2 != 0:
        return False
    for i in range(1, len(raw_bytes), 2):
        if raw_bytes[i] > 0x01:
            return False
    return True


def load_external_palette(
    palette_path: str | Path,
    pal_bits: int | None = None,
) -> list[RGB]:
    """
    Load an external palette file (up to 257 colors).
    Supports ASCII RGB lists, Next 8-bit binary palettes (1 byte/color),
    and Next 9-bit binary palettes (2 bytes/color).
    """
    path = Path(palette_path)
    if not path.is_file():
        raise FileNotFoundError(f"Palette file not found: {path}")

    raw_bytes = path.read_bytes()

    try:
        text = raw_bytes.decode("ascii")
        colors: list[RGB] = []
        for line in text.splitlines():
            stripped = line.strip()
            if not stripped or stripped.startswith(("#", ";", "JASC-PAL", "0100", "GIMP", "Name:", "Columns:")):
                continue
            tokens = [tok for tok in stripped.replace(",", " ").split()]
            if len(tokens) == 1 and tokens[0].isdigit():
                continue
            if len(tokens) >= 3 and all(tok.lstrip("-").isdigit() for tok in tokens[:3]):
                r, g, b = int(tokens[0]), int(tokens[1]), int(tokens[2])
                if not (0 <= r <= 255 and 0 <= g <= 255 and 0 <= b <= 255):
                    raise ValueError(f"Palette RGB out of range 0..255: ({r}, {g}, {b})")
                colors.append((r, g, b))
                if len(colors) > MAX_PALETTE_COLORS:
                    raise ValueError(f"Palette exceeds maximum of {MAX_PALETTE_COLORS} colors")
        if colors:
            return colors
    except UnicodeDecodeError:
        pass

    if pal_bits == 8:
        if 1 <= len(raw_bytes) <= MAX_PALETTE_COLORS:
            return [next_8bit_byte_to_rgb(b) for b in raw_bytes]
        raise ValueError(
            f"Invalid 8-bit palette file size: {path} ({len(raw_bytes)} bytes; expected 1..{MAX_PALETTE_COLORS})"
        )

    if pal_bits == 9:
        if len(raw_bytes) >= 2 and len(raw_bytes) % 2 == 0 and len(raw_bytes) <= MAX_PALETTE_COLORS * 2:
            return [
                next_9bit_bytes_to_rgb(raw_bytes[i], raw_bytes[i + 1])
                for i in range(0, len(raw_bytes), 2)
            ]
        raise ValueError(
            f"Invalid 9-bit palette file size: {path} ({len(raw_bytes)} bytes; expected even 2..{MAX_PALETTE_COLORS * 2})"
        )

    # Auto-detect when pal_bits is not specified:
    # - Any file larger than 257 bytes (up to 514 even) must be 9-bit pairs.
    # - Any file with odd length <= 257 must be 8-bit bytes.
    # - For even length <= 256, decode as 9-bit pairs only if high bytes stay within 0..1;
    #   otherwise treat as 8-bit 1-byte-per-color entries.
    if len(raw_bytes) > MAX_PALETTE_COLORS:
        if len(raw_bytes) % 2 == 0 and len(raw_bytes) <= MAX_PALETTE_COLORS * 2:
            return [
                next_9bit_bytes_to_rgb(raw_bytes[i], raw_bytes[i + 1])
                for i in range(0, len(raw_bytes), 2)
            ]
        raise ValueError(f"Unrecognized or oversized palette file: {path} ({len(raw_bytes)} bytes)")

    if len(raw_bytes) % 2 == 0 and _looks_like_9bit_pairs(raw_bytes):
        return [
            next_9bit_bytes_to_rgb(raw_bytes[i], raw_bytes[i + 1])
            for i in range(0, len(raw_bytes), 2)
        ]

    if 1 <= len(raw_bytes) <= MAX_PALETTE_COLORS:
        return [next_8bit_byte_to_rgb(b) for b in raw_bytes]

    raise ValueError(f"Unrecognized or oversized palette file: {path} ({len(raw_bytes)} bytes)")


def build_ulanext_banks_from_pairs(
    helper_9bit: Image.Image,
    unconstrained_pairs: list[tuple[RGB, RGB, float, int]],
    mask: int,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
    bright_black: RGB = (0, 0, 0),
    pal_bits: int = 9,
) -> tuple[list[RGB], list[RGB], list[RGB]]:
    """
    Build (ink_bank, paper_bank, full_saved_palette) for a ULANext mask.
    When mask == 0xFF (256 inks / 1 paper), paper_bank has 1 shared 8-bit color
    and full_saved_palette has up to 256 inks + that shared 8-bit paper color.
    """
    n_ink, n_paper = ULANEXT_TIERS[mask]
    max_total = min(max(2, palette_size), MAX_PALETTE_COLORS)
    width, height = helper_9bit.size

    px = helper_9bit.load()
    pixel_freq: dict[RGB, int] = {}
    for y in range(height):
        for x in range(width):
            c = px[x, y]
            pixel_freq[c] = pixel_freq.get(c, 0) + 1

    paper_scores: dict[RGB, float] = {}
    ink_scores: dict[RGB, float] = {}
    for p_cand, i_cand, _, weight in unconstrained_pairs:
        paper_scores[p_cand] = paper_scores.get(p_cand, 0.0) + float(weight)
        ink_scores[i_cand] = ink_scores.get(i_cand, 0.0) + float(weight)

    ranked_papers = [c for c, _ in sorted(paper_scores.items(), key=lambda kv: kv[1], reverse=True)]
    ranked_inks = [c for c, _ in sorted(ink_scores.items(), key=lambda kv: kv[1], reverse=True)]
    ranked_all = [c for c, _ in sorted(pixel_freq.items(), key=lambda kv: kv[1], reverse=True)]

    def extend_unique(target: list[RGB], candidates: list[RGB], limit: int) -> None:
        seen = set(target)
        for c in candidates:
            if len(target) >= limit:
                return
            q = quantize_for_pal_bits(c, pal_bits=pal_bits)
            if q not in seen:
                seen.add(q)
                target.append(q)

    if mask == 0xFF:
        ink_limit = min(256, max_total)
        ink_bank: list[RGB] = []
        extend_unique(ink_bank, ranked_inks + ranked_all + [(0, 0, 0)], ink_limit)
        while len(ink_bank) < ink_limit:
            ink_bank.append((0, 0, 0))

        shared_paper = quantize_to_next_8bit_rgb(
            ranked_papers[0] if ranked_papers else (0, 0, 0)
        )
        full_pal = ink_bank[:MAX_ULA_PALETTE_ENTRIES] + [shared_paper]
        return ink_bank, [shared_paper], full_pal[:MAX_PALETTE_COLORS]

    ink_bank = []
    extend_unique(ink_bank, ranked_inks + ranked_all, n_ink)
    extend_unique(ink_bank, [(0, 0, 0), quantize_for_pal_bits(bright_black, pal_bits=pal_bits)], n_ink)
    while len(ink_bank) < n_ink:
        ink_bank.append((0, 0, 0))

    paper_bank = []
    extend_unique(paper_bank, ranked_papers + ranked_all, n_paper)
    extend_unique(paper_bank, [(0, 0, 0), quantize_for_pal_bits(bright_black, pal_bits=pal_bits)], n_paper)
    while len(paper_bank) < n_paper:
        paper_bank.append((0, 0, 0))

    combined: list[RGB] = []
    extend_unique(combined, ink_bank + paper_bank + ranked_all, min(MAX_ULA_PALETTE_ENTRIES, max_total))
    while len(combined) < min(MAX_ULA_PALETTE_ENTRIES, max_total):
        combined.append((0, 0, 0))

    return ink_bank, paper_bank, combined[:max_total]


def build_ulaplus_palette_from_pairs(
    helper_9bit: Image.Image,
    unconstrained_pairs: list[tuple[RGB, RGB, float, int]],
    external_palette: list[RGB] | None = None,
) -> list[RGB]:
    """
    Build a 64-entry ULAplus palette (4 CLUTs x 16 entries, quantized to 8-bit GGGRRRBB):
      - CLUT c (0..3): entries 0..7 are INK colors, entries 8..15 are PAPER colors.
    """
    if external_palette is not None:
        quant = [quantize_to_next_8bit_rgb(c) for c in external_palette]
        if not quant:
            quant = [(0, 0, 0)]
        return [quant[i % len(quant)] for i in range(64)]

    sorted_pairs = sorted(
        unconstrained_pairs,
        key=lambda item: (
            item[0][0] * 299 + item[0][1] * 587 + item[0][2] * 114
            + item[1][0] * 299 + item[1][1] * 587 + item[1][2] * 114
        ),
    )

    width, height = helper_9bit.size
    px = helper_9bit.load()
    global_freq: dict[RGB, int] = {}
    for y in range(height):
        for x in range(width):
            q = quantize_to_next_8bit_rgb(px[x, y])
            global_freq[q] = global_freq.get(q, 0) + 1
    ranked_global = [c for c, _ in sorted(global_freq.items(), key=lambda kv: kv[1], reverse=True)]
    if not ranked_global:
        ranked_global = [(0, 0, 0), (255, 255, 255)]

    cluts: list[RGB] = []
    chunk_size = max(1, math.ceil(len(sorted_pairs) / 4))

    for clut_idx in range(4):
        chunk = sorted_pairs[clut_idx * chunk_size : (clut_idx + 1) * chunk_size]
        if not chunk:
            chunk = sorted_pairs

        ink_w: dict[RGB, float] = {}
        paper_w: dict[RGB, float] = {}
        for p_c, i_c, _, w in chunk:
            pq = quantize_to_next_8bit_rgb(p_c)
            iq = quantize_to_next_8bit_rgb(i_c)
            paper_w[pq] = paper_w.get(pq, 0.0) + float(w)
            ink_w[iq] = ink_w.get(iq, 0.0) + float(w)

        inks: list[RGB] = []
        for c, _ in sorted(ink_w.items(), key=lambda kv: kv[1], reverse=True):
            if c not in inks:
                inks.append(c)
            if len(inks) == 8:
                break
        for c in ranked_global:
            if len(inks) == 8:
                break
            if c not in inks:
                inks.append(c)
        while len(inks) < 8:
            inks.append((0, 0, 0))

        papers: list[RGB] = []
        for c, _ in sorted(paper_w.items(), key=lambda kv: kv[1], reverse=True):
            if c not in papers:
                papers.append(c)
            if len(papers) == 8:
                break
        for c in ranked_global:
            if len(papers) == 8:
                break
            if c not in papers:
                papers.append(c)
        while len(papers) < 8:
            papers.append((255, 255, 255))

        cluts.extend(inks[:8])
        cluts.extend(papers[:8])

    return cluts[:64]


def build_ulaplus_extension(ulaplus_palette_64: list[RGB]) -> bytes:
    """Build the 64-byte ULAplus palette extension block (GGGRRRBB per byte) per FORMAT.md."""
    if len(ulaplus_palette_64) != 64:
        raise ValueError(f"ULAplus palette requires 64 entries, got {len(ulaplus_palette_64)}")
    return bytes(rgb_to_ulaplus_byte(rgb) for rgb in ulaplus_palette_64)


def encode_palette_bytes(palette: list[RGB], pal_bits: int = 9) -> bytes:
    """Serialize palette entries to bytes (1 byte/entry for 8-bit, 2 bytes/entry for 9-bit)."""
    if pal_bits not in (8, 9):
        raise ValueError(f"pal_bits must be 8 or 9, got {pal_bits}")
    if not (1 <= len(palette) <= MAX_PALETTE_COLORS):
        raise ValueError(f"Palette must have 1..{MAX_PALETTE_COLORS} colors, got {len(palette)}")

    buf = bytearray()
    for rgb in palette:
        if pal_bits == 9:
            b0, b1 = rgb_to_next_9bit_bytes(rgb)
            buf.append(b0)
            buf.append(b1)
        else:
            buf.append(rgb_to_next_8bit_byte(rgb))
    return bytes(buf)


def build_ulanext_extension(
    mask: int,
    ink_bank: list[RGB],
    paper_bank: list[RGB],
    pal_bits: int = 9,
) -> bytes:
    """
    Build the ULANext extension block per FORMAT.md:
      - 1 byte ULANext attribute mask ($01, $03, $07, $0F, $1F, $3F, $7F, or $FF)
      - Palette data for ink and paper slots (1 byte/entry for 8-bit, 2 bytes/entry for 9-bit).
      - When mask == $FF, the single paper color is always 8-bit (1 byte), even in 9-bit mode.
    """
    if mask not in ULANEXT_TIERS:
        raise ValueError(f"Unsupported ULANext mask: 0x{mask:02X}")
    if pal_bits not in (8, 9):
        raise ValueError(f"pal_bits must be 8 or 9, got {pal_bits}")

    n_ink, n_paper = ULANEXT_TIERS[mask]
    ext = bytearray()
    ext.append(mask & 0xFF)

    def append_color(rgb: RGB, force_8bit: bool = False) -> None:
        if force_8bit or pal_bits == 8:
            ext.append(rgb_to_next_8bit_byte(rgb))
        else:
            b0, b1 = rgb_to_next_9bit_bytes(rgb)
            ext.append(b0)
            ext.append(b1)

    for i in range(n_ink):
        append_color(ink_bank[i % len(ink_bank)], force_8bit=False)

    if mask == 0xFF:
        shared_paper = paper_bank[0] if paper_bank else (0, 0, 0)
        append_color(shared_paper, force_8bit=True)
    else:
        for j in range(n_paper):
            append_color(paper_bank[j % len(paper_bank)], force_8bit=False)

    return bytes(ext)

def build_next_standard_slot_palette(
    scaled_image: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
    dither_mode: str = "bayer",
    pal_bits: int = 9,
    bright_black: RGB = (0, 0, 0),
    preserve_standard_16: bool = True,
) -> list[RGB]:
    """
    Build a Next mode palette where standard color slots (0..15) can be redefined
    in place, optionally keeping the 16 standard colors as slots 0..15 and filling
    additional slots from the image.
    """
    count = min(max(2, palette_size), MAX_ULA_PALETTE_ENTRIES)
    std_16 = [
        quantize_for_pal_bits(c, pal_bits=pal_bits)
        for c in build_classic_16_palette(bright_black=bright_black)
    ]

    if dither_mode == "none":
        raw_img_pal = build_nodither_palette(scaled_image, palette_size=count)
    elif count > 8:
        raw_img_pal = build_corner_mediancut_palette(scaled_image, palette_size=count)
    else:
        helper_9bit = build_9bit_helper_image(scaled_image)
        raw_img_pal = build_indexed_palette(helper_9bit, palette_size=count)

    img_pal = [quantize_for_pal_bits(c, pal_bits=pal_bits) for c in raw_img_pal]

    if not preserve_standard_16:
        return img_pal[:count]

    out: list[RGB] = list(std_16[: min(count, 16)])
    seen = set(out)
    for c in img_pal:
        if len(out) >= count:
            break
        if c not in seen:
            seen.add(c)
            out.append(c)

    while len(out) < count:
        out.append((0, 0, 0))

    return out[:count]
