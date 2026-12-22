"""Palette construction, quantization helpers, and external palette loading."""

from __future__ import annotations

import math
from pathlib import Path

from PIL import Image

from color import (
    DEFAULT_TS2068_BRIGHT_BLACK,
    MAX_PALETTE_COLORS,
    MAX_ULA_PALETTE_ENTRIES,
    RGB,
    ULANEXT_TIERS,
    next_8bit_byte_to_rgb,
    next_9bit_bytes_to_rgb,
    quantize_to_next_8bit_rgb,
    quantize_to_next_9bit,
    resolve_ulanext_mask,
)


def quantize_for_pal_bits(rgb: RGB, pal_bits: int = 9) -> RGB:
    """Quantize and expand an RGB triplet in its native bit-depth space."""
    if pal_bits == 9:
        return quantize_to_next_9bit(rgb)
    if pal_bits == 8:
        return quantize_to_next_8bit_rgb(rgb)
    raise ValueError(f"pal_bits must be 8 or 9, got {pal_bits}")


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


def build_8bit_helper_image(image: Image.Image) -> Image.Image:
    """Build a helper image quantized directly into Next 8-bit RGB space."""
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
                q = quantize_to_next_8bit_rgb(p)
                cache[p] = q
            dst_px[x, y] = q

    return helper


def build_helper_image(image: Image.Image, pal_bits: int = 9) -> Image.Image:
    """Dispatch to the native 8-bit or 9-bit helper image builder."""
    if pal_bits == 9:
        return build_9bit_helper_image(image)
    if pal_bits == 8:
        return build_8bit_helper_image(image)
    raise ValueError(f"pal_bits must be 8 or 9, got {pal_bits}")


def build_indexed_palette(
    helper: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
    pal_bits: int = 9,
) -> list[RGB]:
    """Build up to `palette_size` (2..256) palette colors ranked by frequency."""
    count = min(max(2, palette_size), MAX_ULA_PALETTE_ENTRIES)
    px = helper.load()
    freq: dict[RGB, int] = {}

    for y in range(helper.height):
        for x in range(helper.width):
            q = quantize_for_pal_bits(px[x, y], pal_bits=pal_bits)
            freq[q] = freq.get(q, 0) + 1

    ranked = sorted(freq.items(), key=lambda kv: (-kv[1], kv[0]))
    palette = [rgb for rgb, _ in ranked[:count]]
    while len(palette) < count:
        palette.append((0, 0, 0))
    return palette


def _bucket_weighted_centroid(
    bucket: list[tuple[RGB, int]],
    pal_bits: int = 9,
) -> RGB:
    total_w = sum(w for _, w in bucket)
    if total_w <= 0:
        return (0, 0, 0)
    r = round(sum(rgb[0] * w for rgb, w in bucket) / total_w)
    g = round(sum(rgb[1] * w for rgb, w in bucket) / total_w)
    b = round(sum(rgb[2] * w for rgb, w in bucket) / total_w)
    return quantize_for_pal_bits((r, g, b), pal_bits=pal_bits)


def _median_cut_buckets(
    hist: list[tuple[RGB, int]],
    target_count: int,
    pal_bits: int = 9,
) -> list[RGB]:
    if not hist:
        return [(0, 0, 0)]

    buckets: list[list[tuple[RGB, int]]] = [hist]
    while len(buckets) < target_count:
        best_idx = -1
        best_span = -1
        best_axis = 0

        for i, b in enumerate(buckets):
            if len(b) < 2:
                continue
            spans = [
                max(c[0][ax] for c in b) - min(c[0][ax] for c in b)
                for ax in range(3)
            ]
            axis = max(range(3), key=lambda ax: spans[ax])
            if spans[axis] > best_span:
                best_span = spans[axis]
                best_idx = i
                best_axis = axis

        if best_idx < 0 or best_span <= 0:
            break

        target = buckets[best_idx]
        target.sort(key=lambda item: (item[0][best_axis], item[0]))
        total_w = sum(w for _, w in target)
        half = total_w / 2.0
        acc = 0.0
        split = 1
        for k in range(len(target) - 1):
            acc += target[k][1]
            if acc >= half:
                split = k + 1
                break

        buckets[best_idx] = target[:split]
        buckets.insert(best_idx + 1, target[split:])

    palette = [_bucket_weighted_centroid(b, pal_bits=pal_bits) for b in buckets]
    return palette[:target_count]


def _histogram_from_helper(helper: Image.Image, pal_bits: int = 9) -> list[tuple[RGB, int]]:
    px = helper.load()
    freq: dict[RGB, int] = {}
    for y in range(helper.height):
        for x in range(helper.width):
            q = quantize_for_pal_bits(px[x, y], pal_bits=pal_bits)
            freq[q] = freq.get(q, 0) + 1
    return sorted(freq.items(), key=lambda kv: (-kv[1], kv[0]))


def build_nodither_palette(
    image: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
    pal_bits: int = 9,
) -> list[RGB]:
    """Build up to `palette_size` colors in native `pal_bits` space via median-cut."""
    count = min(max(2, palette_size), MAX_PALETTE_COLORS)
    helper = build_helper_image(image, pal_bits=pal_bits)
    hist = _histogram_from_helper(helper, pal_bits=pal_bits)
    palette = _median_cut_buckets(hist, count, pal_bits=pal_bits)
    for rgb, _ in hist:
        if len(palette) >= count:
            break
        if rgb not in palette:
            palette.append(rgb)
    while len(palette) < count:
        palette.append((0, 0, 0))
    return palette


def build_corner_mediancut_palette(
    image: Image.Image,
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
    pal_bits: int = 9,
) -> list[RGB]:
    """Anchor up to 8 bounding-box corners and fill remaining slots via median-cut."""
    count = min(max(2, palette_size), MAX_PALETTE_COLORS)
    helper = build_helper_image(image, pal_bits=pal_bits)
    hist = _histogram_from_helper(helper, pal_bits=pal_bits)

    palette: list[RGB] = []
    if hist:
        mins = [min(c[0][ax] for c in hist) for ax in range(3)]
        maxs = [max(c[0][ax] for c in hist) for ax in range(3)]
        corners = [
            (mins[0], mins[1], mins[2]),
            (mins[0], mins[1], maxs[2]),
            (mins[0], maxs[1], mins[2]),
            (mins[0], maxs[1], maxs[2]),
            (maxs[0], mins[1], mins[2]),
            (maxs[0], mins[1], maxs[2]),
            (maxs[0], maxs[1], mins[2]),
            (maxs[0], maxs[1], maxs[2]),
        ]
        for corner in corners:
            q_corner = quantize_for_pal_bits(corner, pal_bits=pal_bits)
            nearest = min(
                hist,
                key=lambda item: (
                    (item[0][0] - q_corner[0]) ** 2
                    + (item[0][1] - q_corner[1]) ** 2
                    + (item[0][2] - q_corner[2]) ** 2,
                    -item[1],
                    item[0],
                ),
            )[0]
            if nearest not in palette and len(palette) < count:
                palette.append(nearest)

    cut = _median_cut_buckets(hist, count, pal_bits=pal_bits)
    for rgb in cut:
        if len(palette) >= count:
            break
        if rgb not in palette:
            palette.append(rgb)

    for rgb, _ in hist:
        if len(palette) >= count:
            break
        if rgb not in palette:
            palette.append(rgb)

    while len(palette) < count:
        palette.append((0, 0, 0))
    return palette


def _parse_ascii_palette(text: str) -> list[RGB] | None:
    colors: list[RGB] = []
    for raw_line in text.splitlines():
        line = raw_line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = [p.strip() for p in line.replace(",", " ").split() if p.strip()]
        if len(parts) != 3:
            return None
        try:
            r, g, b = (int(p, 0) for p in parts)
        except ValueError:
            return None
        if not all(0 <= v <= 255 for v in (r, g, b)):
            return None
        colors.append((r, g, b))
    return colors or None


def load_external_palette(
    palette_path: str | Path,
    pal_bits: int,
) -> list[RGB]:
    """
    Load an external palette file with explicit `pal_bits` (8 or 9).
    Size-based autodetection is intentionally disabled.
    """
    if pal_bits not in (8, 9):
        raise ValueError(f"pal_bits must be 8 or 9, got {pal_bits}")

    path = Path(palette_path)
    raw_bytes = path.read_bytes()

    try:
        text = raw_bytes.decode("utf-8")
    except UnicodeDecodeError:
        text = None

    if text is not None:
        parsed = _parse_ascii_palette(text)
        if parsed is not None:
            if len(parsed) > MAX_PALETTE_COLORS:
                raise ValueError(f"Palette too large ({len(parsed)} entries) in {path}")
            return [quantize_for_pal_bits(c, pal_bits=pal_bits) for c in parsed]

    if pal_bits == 8:
        if 1 <= len(raw_bytes) <= MAX_PALETTE_COLORS:
            return [next_8bit_byte_to_rgb(b) for b in raw_bytes]
        raise ValueError(
            f"Invalid 8-bit palette file size: {path} ({len(raw_bytes)} bytes; expected 1..{MAX_PALETTE_COLORS})"
        )

    if (
        len(raw_bytes) >= 2
        and len(raw_bytes) % 2 == 0
        and len(raw_bytes) <= MAX_PALETTE_COLORS * 2
    ):
        return [
            next_9bit_bytes_to_rgb(raw_bytes[i], raw_bytes[i + 1])
            for i in range(0, len(raw_bytes), 2)
        ]
    raise ValueError(
        f"Invalid 9-bit palette file size: {path} ({len(raw_bytes)} bytes; expected even 2..{MAX_PALETTE_COLORS * 2})"
    )


def build_ulanext_banks_from_pairs(
    image: Image.Image,
    unconstrained_pairs: list[tuple[RGB, RGB]],
    palette_size: int = MAX_ULA_PALETTE_ENTRIES,
    ink_colors: int | None = None,
    paper_colors: int | None = None,
    pal_bits: int = 9,
) -> tuple[list[RGB], list[RGB], int, RGB | None]:
    """Build ULANext ink/paper banks in native `pal_bits`, keeping 0xFF shared paper 8-bit."""
    mask = resolve_ulanext_mask(ink_colors=ink_colors, paper_colors=paper_colors)
    n_ink, n_paper = ULANEXT_TIERS[mask]
    max_total = min(max(2, palette_size), MAX_PALETTE_COLORS)

    helper = build_helper_image(image, pal_bits=pal_bits)
    hist = _histogram_from_helper(helper, pal_bits=pal_bits)
    ranked_colors = [rgb for rgb, _ in hist]

    pair_freq: dict[RGB, int] = {}
    for ink_rgb, paper_rgb in unconstrained_pairs:
        qi = quantize_for_pal_bits(ink_rgb, pal_bits=pal_bits)
        qp = quantize_for_pal_bits(paper_rgb, pal_bits=pal_bits)
        pair_freq[qi] = pair_freq.get(qi, 0) + 1
        pair_freq[qp] = pair_freq.get(qp, 0) + 1

    ranked_pairs = [rgb for rgb, _ in sorted(pair_freq.items(), key=lambda kv: (-kv[1], kv[0]))]
    candidates = ranked_pairs + [c for c in ranked_colors if c not in pair_freq]

    ink_bank: list[RGB] = []
    for c in candidates:
        if len(ink_bank) >= min(n_ink, max_total):
            break
        if c not in ink_bank:
            ink_bank.append(c)
    while len(ink_bank) < min(n_ink, max_total):
        ink_bank.append((0, 0, 0))

    shared_paper: RGB | None = None
    if mask == 0xFF:
        base_paper = ranked_colors[0] if ranked_colors else (0, 0, 0)
        shared_paper = quantize_to_next_8bit_rgb(base_paper)
        paper_bank = [shared_paper]
    else:
        paper_bank = []
        for c in reversed(candidates):
            if len(paper_bank) >= n_paper:
                break
            if c not in paper_bank:
                paper_bank.append(c)
        while len(paper_bank) < n_paper:
            paper_bank.append((0, 0, 0))

    return ink_bank, paper_bank, mask, shared_paper


def build_ulaplus_palette_from_pairs(
    image: Image.Image,
    unconstrained_pairs: list[tuple[RGB, RGB]],
) -> list[RGB]:
    """Build a 64-entry ULA+ palette strictly in 8-bit RGB space."""
    helper = build_8bit_helper_image(image)
    hist = _histogram_from_helper(helper, pal_bits=8)

    freq: dict[RGB, int] = {rgb: cnt for rgb, cnt in hist}
    for ink_rgb, paper_rgb in unconstrained_pairs:
        qi = quantize_to_next_8bit_rgb(ink_rgb)
        qp = quantize_to_next_8bit_rgb(paper_rgb)
        freq[qi] = freq.get(qi, 0) + 1
        freq[qp] = freq.get(qp, 0) + 1

    ranked = [rgb for rgb, _ in sorted(freq.items(), key=lambda kv: (-kv[1], kv[0]))]
    if not ranked:
        ranked = [quantize_to_next_8bit_rgb(DEFAULT_TS2068_BRIGHT_BLACK)]

    palette: list[RGB] = []
    for i in range(64):
        palette.append(ranked[i % len(ranked)])
    return palette
