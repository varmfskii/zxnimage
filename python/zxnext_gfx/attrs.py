"""Attribute selection and color-pair solvers for classic, ULAplus, ULANext, and SHR."""

import math
from PIL import Image

from .color import RGB, ULANEXT_TIERS, quantize_to_next_9bit
from .palettes import build_9bit_helper_image


def point_to_segment_sq_dist(p: RGB, a: RGB, b: RGB) -> float:
    """Squared Euclidean distance in 3D RGB space from point P to segment AB."""
    ab_x = b[0] - a[0]
    ab_y = b[1] - a[1]
    ab_z = b[2] - a[2]
    ab_len_sq = ab_x * ab_x + ab_y * ab_y + ab_z * ab_z

    ap_x = p[0] - a[0]
    ap_y = p[1] - a[1]
    ap_z = p[2] - a[2]

    if ab_len_sq == 0:
        return float(ap_x * ap_x + ap_y * ap_y + ap_z * ap_z)

    t = (ap_x * ab_x + ap_y * ab_y + ap_z * ab_z) / ab_len_sq
    if t < 0.0:
        t = 0.0
    elif t > 1.0:
        t = 1.0

    dx = ap_x - t * ab_x
    dy = ap_y - t * ab_y
    dz = ap_z - t * ab_z
    return dx * dx + dy * dy + dz * dz


def _cell_pixel_groups(image: Image.Image, mode: str) -> list[tuple[int, int, list[RGB]]]:
    """Return list of (bx, y_or_by, pixels) for 8x8 ('scr') or 8x1 ('shc'/'mlt'/'mc') cells."""
    px = image.convert("RGB").load()
    groups: list[tuple[int, int, list[RGB]]] = []
    if mode in ("shc", "mlt", "mc"):
        for y in range(192):
            for bx in range(32):
                x0 = bx * 8
                groups.append((bx, y, [px[x0 + dx, y] for dx in range(8)]))
        return groups

    for by in range(24):
        y0 = by * 8
        for bx in range(32):
            x0 = bx * 8
            groups.append((bx, by, [px[x0 + dx, y0 + dy] for dy in range(8) for dx in range(8)]))
    return groups


def find_unconstrained_best_pairs(
    helper_9bit: Image.Image,
    mode: str,
) -> list[tuple[RGB, RGB, float, int]]:
    """
    For each 8x8 (scr) or 8x1 (shc/mlt/mc) cell on the 9-bit helper image, find the
    best pair of 9-bit colors (paper_cand, ink_cand) minimizing segment error.
    """
    width, height = helper_9bit.size
    px = helper_9bit.load()
    freq: dict[RGB, int] = {}
    for y in range(height):
        for x in range(width):
            c = px[x, y]
            freq[c] = freq.get(c, 0) + 1

    top_colors = [c for c, _ in sorted(freq.items(), key=lambda kv: kv[1], reverse=True)[:96]]
    if not top_colors:
        top_colors = [(0, 0, 0)]

    seg_cache: dict[tuple[RGB, RGB, RGB], float] = {}

    def seg_err(p: RGB, a: RGB, b: RGB) -> float:
        key = (p, a, b) if a <= b else (p, b, a)
        val = seg_cache.get(key)
        if val is None:
            val = point_to_segment_sq_dist(p, a, b)
            seg_cache[key] = val
        return val

    groups = _cell_pixel_groups(helper_9bit, mode)
    chosen_pairs: list[tuple[RGB, RGB, float, int]] = []

    for _, _, cell_px in groups:
        uniq_cell = list(dict.fromkeys(cell_px))
        if len(uniq_cell) == 1:
            c0 = uniq_cell[0]
            chosen_pairs.append((c0, c0, 0.0, len(cell_px)))
            continue

        local_cands: list[RGB] = list(uniq_cell)
        for c in top_colors:
            if c not in local_cands:
                local_cands.append(c)
            if len(local_cands) >= 24:
                break

        best_a = local_cands[0]
        best_b = local_cands[1] if len(local_cands) > 1 else local_cands[0]
        best_err = float("inf")

        m = len(local_cands)
        for i in range(m):
            a = local_cands[i]
            for j in range(i + 1, m):
                b = local_cands[j]
                err = 0.0
                for p in cell_px:
                    err += seg_err(p, a, b)
                    if err >= best_err:
                        break
                if err < best_err:
                    best_err = err
                    best_a, best_b = a, b

        lum_a = best_a[0] * 299 + best_a[1] * 587 + best_a[2] * 114
        lum_b = best_b[0] * 299 + best_b[1] * 587 + best_b[2] * 114
        if lum_a <= lum_b:
            chosen_pairs.append((best_a, best_b, best_err, len(cell_px)))
        else:
            chosen_pairs.append((best_b, best_a, best_err, len(cell_px)))

    return chosen_pairs


def choose_shr_two_colors(
    image: Image.Image,
    ulanext_enabled: bool,
    ulaplus_enabled: bool,
    palette_16: list[RGB],
    ulaplus_palette_64: list[RGB],
    ink_bank: list[RGB],
    paper_bank: list[RGB],
) -> tuple[RGB, RGB, int]:
    """
    Select the best two colors (c_paper, c_ink, hires_attr_byte) across a 512x192 SHR image.
    """
    helper = build_9bit_helper_image(image)
    px = helper.load()
    all_pixels = [px[x, y] for y in range(192) for x in range(512)]

    if ulaplus_enabled:
        best_attr = 0x38
        best_ink = ulaplus_palette_64[0]
        best_paper = ulaplus_palette_64[15]
        best_err = float("inf")

        for clut in range(4):
            base = clut * 16
            flash_bit = (clut >> 1) & 1
            bright_bit = clut & 1
            for paper in range(8):
                c_p = ulaplus_palette_64[base + 8 + paper]
                for ink in range(8):
                    c_i = ulaplus_palette_64[base + ink]
                    if c_i == c_p:
                        continue
                    err = 0.0
                    for p in all_pixels:
                        err += point_to_segment_sq_dist(p, c_i, c_p)
                        if err >= best_err:
                            break
                    if err < best_err:
                        best_err = err
                        best_ink = c_i
                        best_paper = c_p
                        best_attr = (flash_bit << 7) | (bright_bit << 6) | (paper << 3) | ink

        return best_paper, best_ink, best_attr

    if not ulanext_enabled:
        best_attr = 0x38
        best_ink = palette_16[0]
        best_paper = palette_16[7]
        best_err = float("inf")

        for bright in (0, 1):
            offset = 8 if bright else 0
            for paper in range(8):
                c_p = palette_16[offset + paper]
                for ink in range(8):
                    if ink == paper:
                        continue
                    c_i = palette_16[offset + ink]
                    err = 0.0
                    for p in all_pixels:
                        err += point_to_segment_sq_dist(p, c_i, c_p)
                        if err >= best_err:
                            break
                    if err < best_err:
                        best_err = err
                        best_ink = c_i
                        best_paper = c_p
                        best_attr = (bright << 6) | (paper << 3) | ink

        return best_paper, best_ink, best_attr

    candidates: list[RGB] = []
    for c in (paper_bank + ink_bank):
        q = quantize_to_next_9bit(c)
        if q not in candidates:
            candidates.append(q)
    if len(candidates) < 2:
        candidates = [(0, 0, 0), (255, 255, 255)]

    freq: dict[RGB, int] = {}
    for p in all_pixels:
        freq[p] = freq.get(p, 0) + 1
    top_pool = [c for c, _ in sorted(freq.items(), key=lambda kv: kv[1], reverse=True)[:32]]
    pool = list(dict.fromkeys(candidates[:32] + top_pool))

    best_a = pool[0]
    best_b = pool[1] if len(pool) > 1 else pool[0]
    best_err = float("inf")

    for i in range(len(pool)):
        a = pool[i]
        for j in range(i + 1, len(pool)):
            b = pool[j]
            err = 0.0
            for p in all_pixels:
                err += point_to_segment_sq_dist(p, a, b)
                if err >= best_err:
                    break
            if err < best_err:
                best_err = err
                best_a, best_b = a, b

    lum_a = best_a[0] * 299 + best_a[1] * 587 + best_a[2] * 114
    lum_b = best_b[0] * 299 + best_b[1] * 587 + best_b[2] * 114
    c_paper, c_ink = (best_a, best_b) if lum_a <= lum_b else (best_b, best_a)
    return c_paper, c_ink, 0x38


def _classic_candidates(palette_16: list[RGB]) -> list[tuple[int, RGB, RGB]]:
    """All valid classic ZX/TS2068 attribute bytes: (attr_byte, c_ink, c_paper)."""
    candidates: list[tuple[int, RGB, RGB]] = []
    for bright in (0, 1):
        offset = 8 if bright else 0
        for paper in range(8):
            c_paper = palette_16[offset + paper]
            for ink in range(8):
                if ink == paper:
                    continue
                attr_byte = (bright << 6) | (paper << 3) | ink
                c_ink = palette_16[offset + ink]
                candidates.append((attr_byte, c_ink, c_paper))
    return candidates


def _ulaplus_candidates(ulaplus_palette_64: list[RGB]) -> list[tuple[int, RGB, RGB]]:
    """All 256 ULAplus attribute bytes across 4 CLUTs: (attr_byte, c_ink, c_paper)."""
    candidates: list[tuple[int, RGB, RGB]] = []
    for attr_byte in range(256):
        clut = ((attr_byte >> 6) & 0x03) * 16
        paper = (attr_byte >> 3) & 0x07
        ink = attr_byte & 0x07
        c_ink = ulaplus_palette_64[clut + ink]
        c_paper = ulaplus_palette_64[clut + 8 + paper]
        if c_ink != c_paper:
            candidates.append((attr_byte, c_ink, c_paper))
    return candidates


def _ulanext_candidates(
    mask: int,
    ink_bank: list[RGB],
    paper_bank: list[RGB],
) -> list[tuple[int, RGB, RGB]]:
    """Build (attr_byte, c_ink, c_paper) candidates for a ULANext mask."""
    n_ink, n_paper = ULANEXT_TIERS[mask]
    shift = int(math.log2(n_ink))
    candidates: list[tuple[int, RGB, RGB]] = []

    if mask == 0xFF:
        c_paper = paper_bank[0] if paper_bank else (0, 0, 0)
        for attr_byte in range(256):
            c_ink = ink_bank[attr_byte % len(ink_bank)]
            candidates.append((attr_byte, c_ink, c_paper))
        return candidates

    paper_shift_mask = n_paper - 1
    for attr_byte in range(256):
        ink_idx = attr_byte & mask
        paper_idx = (attr_byte >> shift) & paper_shift_mask
        c_ink = ink_bank[ink_idx % len(ink_bank)]
        c_paper = paper_bank[paper_idx % len(paper_bank)]
        candidates.append((attr_byte, c_ink, c_paper))

    return candidates


def _best_attr_for_pixels(
    block_pixels: list[RGB],
    candidates: list[tuple[int, RGB, RGB]],
) -> int:
    """Choose the attribute byte minimizing sum of squared segment distances over pixels."""
    best_attr = candidates[0][0] if candidates else 0
    best_sum_sq = float("inf")

    for attr_byte, c_ink, c_paper in candidates:
        total_sq = 0.0
        for p in block_pixels:
            total_sq += point_to_segment_sq_dist(p, c_ink, c_paper)
            if total_sq >= best_sum_sq:
                break

        if total_sq < best_sum_sq:
            best_sum_sq = total_sq
            best_attr = attr_byte

    return best_attr


def choose_attributes(
    image: Image.Image,
    mode: str,
    ulanext_enabled: bool,
    ulaplus_enabled: bool,
    mask: int,
    palette_16: list[RGB],
    ulaplus_palette_64: list[RGB],
    ink_bank: list[RGB],
    paper_bank: list[RGB],
) -> list[list[int]]:
    """Compute optimal attribute grid (24x32 for 'scr', 192x32 for 'shc'/'mlt'/'mc')."""
    width, height = image.size
    if width != 256 or height != 192:
        raise ValueError(f"Expected 256x192 image, got {width}x{height}")

    if ulanext_enabled:
        candidates = _ulanext_candidates(mask, ink_bank, paper_bank)
    elif ulaplus_enabled:
        candidates = _ulaplus_candidates(ulaplus_palette_64)
    else:
        candidates = _classic_candidates(palette_16)

    groups = _cell_pixel_groups(image, mode)

    if mode in ("shc", "mlt", "mc"):
        grid_192: list[list[int]] = [[0] * 32 for _ in range(192)]
        for bx, y, cell_px in groups:
            grid_192[y][bx] = _best_attr_for_pixels(cell_px, candidates)
        return grid_192

    grid_24: list[list[int]] = [[0] * 32 for _ in range(24)]
    for bx, by, cell_px in groups:
        grid_24[by][bx] = _best_attr_for_pixels(cell_px, candidates)
    return grid_24


def expand_attributes_to_scanlines(
    attr_grid: list[list[int]],
    mode: str,
) -> list[list[int]]:
    """Normalize either 24x32 (8x8) or 192x32 (8x1) attribute grid to 192x32 scanlines."""
    if mode in ("shc", "mlt", "mc"):
        if len(attr_grid) != 192 or any(len(r) != 32 for r in attr_grid):
            raise ValueError(f"{mode} attribute grid must be 192 rows by 32 columns")
        return attr_grid

    if len(attr_grid) != 24 or any(len(r) != 32 for r in attr_grid):
        raise ValueError("scr attribute grid must be 24 rows by 32 columns")
    return [attr_grid[y // 8] for y in range(192)]


def decode_attribute_colors(
    attr_byte: int,
    ulanext_enabled: bool,
    ulaplus_enabled: bool,
    mask: int,
    palette_16: list[RGB],
    ulaplus_palette_64: list[RGB],
    ink_bank: list[RGB],
    paper_bank: list[RGB],
) -> tuple[RGB, RGB]:
    """Return (ink_rgb, paper_rgb) for an attribute byte."""
    if ulaplus_enabled:
        clut = ((attr_byte >> 6) & 0x03) * 16
        paper_idx = (attr_byte >> 3) & 0x07
        ink_idx = attr_byte & 0x07
        return ulaplus_palette_64[clut + ink_idx], ulaplus_palette_64[clut + 8 + paper_idx]

    if not ulanext_enabled:
        bright_offset = 8 if (attr_byte & 0x40) else 0
        paper_idx = (attr_byte >> 3) & 0x07
        ink_idx = attr_byte & 0x07
        return palette_16[bright_offset + ink_idx], palette_16[bright_offset + paper_idx]

    n_ink, n_paper = ULANEXT_TIERS[mask]
    if mask == 0xFF:
        shared_paper = paper_bank[0] if paper_bank else (0, 0, 0)
        return ink_bank[attr_byte % len(ink_bank)], shared_paper

    shift = int(math.log2(n_ink))
    ink_idx = attr_byte & mask
    paper_idx = (attr_byte >> shift) & (n_paper - 1)
    return ink_bank[ink_idx % len(ink_bank)], paper_bank[paper_idx % len(paper_bank)]