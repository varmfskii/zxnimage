"""Dithering and direct nearest-color mapping for ZX and Next screen modes."""

from PIL import Image

from .attrs import decode_attribute_colors
from .color import RGB

BAYER_8X8: tuple[tuple[int, ...], ...] = (
    (0, 32, 8, 40, 2, 34, 10, 42),
    (48, 16, 56, 24, 50, 18, 58, 26),
    (12, 44, 4, 36, 14, 46, 6, 38),
    (60, 28, 52, 20, 62, 30, 54, 22),
    (3, 35, 11, 43, 1, 33, 9, 41),
    (51, 19, 59, 27, 49, 17, 57, 25),
    (15, 47, 7, 39, 13, 45, 5, 37),
    (63, 31, 55, 23, 61, 29, 53, 21),
)

DIFFUSION_KERNELS: dict[str, tuple[tuple[int, int, float], ...]] = {
    "floyd-steinberg": (
        (1, 0, 7.0 / 16.0),
        (-1, 1, 3.0 / 16.0),
        (0, 1, 5.0 / 16.0),
        (1, 1, 1.0 / 16.0),
    ),
    "atkinson": (
        (1, 0, 1.0 / 8.0),
        (2, 0, 1.0 / 8.0),
        (-1, 1, 1.0 / 8.0),
        (0, 1, 1.0 / 8.0),
        (1, 1, 1.0 / 8.0),
        (0, 2, 1.0 / 8.0),
    ),
}


def _sq_rgb_dist(a: RGB, b: RGB) -> int:
    dr = a[0] - b[0]
    dg = a[1] - b[1]
    db = a[2] - b[2]
    return dr * dr + dg * dg + db * db


def _nearest_palette_index(rgb: RGB, palette: list[RGB], cache: dict[RGB, int]) -> int:
    """Return index in `palette` closest in squared Euclidean RGB distance to `rgb`."""
    idx = cache.get(rgb)
    if idx is not None:
        return idx
    best_i = 0
    best_d = 1 << 60
    for i, c in enumerate(palette):
        d = _sq_rgb_dist(rgb, c)
        if d < best_d:
            best_d = d
            best_i = i
            if d == 0:
                break
    cache[rgb] = best_i
    return best_i


def dither_indexed_8bit(
    image: Image.Image,
    palette: list[RGB],
    dither_mode: str = "bayer",
    error_clamp: float = 128.0,
) -> tuple[Image.Image, bytes]:
    """
    Quantize/dither an image to 8-bit palette indices (0..len(palette)-1) in linear row order.
    Supports 'none', 'bayer', 'floyd-steinberg', and 'atkinson'.
    """
    if not palette:
        raise ValueError("Palette cannot be empty")
    width, height = image.size
    src_pixels = image.convert("RGB").load()
    out_img = Image.new("RGB", (width, height))
    out_pixels = out_img.load()
    indices = bytearray(width * height)
    idx_cache: dict[RGB, int] = {}

    if dither_mode == "none":
        for y in range(height):
            row_offset = y * width
            for x in range(width):
                p = src_pixels[x, y]
                pal_idx = _nearest_palette_index(p, palette, idx_cache)
                indices[row_offset + x] = pal_idx & 0xFF
                out_pixels[x, y] = palette[pal_idx]
        return out_img, bytes(indices)

    if dither_mode == "bayer":
        for y in range(height):
            bayer_row = BAYER_8X8[y & 7]
            row_offset = y * width
            for x in range(width):
                r, g, b = src_pixels[x, y]
                bias = ((bayer_row[x & 7] + 0.5) / 64.0 - 0.5) * 48.0
                sample = (
                    max(0, min(255, int(round(r + bias)))),
                    max(0, min(255, int(round(g + bias)))),
                    max(0, min(255, int(round(b + bias)))),
                )
                pal_idx = _nearest_palette_index(sample, palette, idx_cache)
                indices[row_offset + x] = pal_idx & 0xFF
                out_pixels[x, y] = palette[pal_idx]
        return out_img, bytes(indices)

    kernel = DIFFUSION_KERNELS[dither_mode]
    buf_r = [[float(src_pixels[x, y][0]) for x in range(width)] for y in range(height)]
    buf_g = [[float(src_pixels[x, y][1]) for x in range(width)] for y in range(height)]
    buf_b = [[float(src_pixels[x, y][2]) for x in range(width)] for y in range(height)]

    for y in range(height):
        if y % 2 == 0:
            x_range = range(0, width, 1)
            direction = 1
        else:
            x_range = range(width - 1, -1, -1)
            direction = -1

        row_offset = y * width
        for x in x_range:
            orig_r, orig_g, orig_b = src_pixels[x, y]
            tr = max(orig_r - error_clamp, min(orig_r + error_clamp, buf_r[y][x]))
            tg = max(orig_g - error_clamp, min(orig_g + error_clamp, buf_g[y][x]))
            tb = max(orig_b - error_clamp, min(orig_b + error_clamp, buf_b[y][x]))

            sample = (
                max(0, min(255, int(round(tr)))),
                max(0, min(255, int(round(tg)))),
                max(0, min(255, int(round(tb)))),
            )
            pal_idx = _nearest_palette_index(sample, palette, idx_cache)
            chosen = palette[pal_idx]
            indices[row_offset + x] = pal_idx & 0xFF
            out_pixels[x, y] = chosen

            err_r = tr - chosen[0]
            err_g = tg - chosen[1]
            err_b = tb - chosen[2]

            for dx_fwd, dy, weight in kernel:
                nx = x + dx_fwd * direction
                ny = y + dy
                if 0 <= nx < width and 0 <= ny < height:
                    buf_r[ny][nx] += err_r * weight
                    buf_g[ny][nx] += err_g * weight
                    buf_b[ny][nx] += err_b * weight

    return out_img, bytes(indices)


def dither_nibble_packed(
    image: Image.Image,
    palette: list[RGB],
    dither_mode: str = "bayer",
    error_clamp: float = 128.0,
) -> tuple[Image.Image, bytes, list[list[int]]]:
    """
    Quantize/dither an even-width image to 4-bit nibble indices (0..15).
    Returns (preview_image, linear_row_packed_bytes, nibble_grid[y][x]).
    """
    if not palette:
        raise ValueError("Nibble palette cannot be empty")
    width, height = image.size
    if width % 2 != 0:
        raise ValueError(f"Nibble-packed mode requires even width, got {width}")
    pal16 = palette[:16]
    src_pixels = image.convert("RGB").load()
    out_img = Image.new("RGB", (width, height))
    out_pixels = out_img.load()
    nibble_grid = [[0] * width for _ in range(height)]
    idx_cache: dict[RGB, int] = {}

    if dither_mode == "none":
        for y in range(height):
            for x in range(width):
                p = src_pixels[x, y]
                pal_idx = _nearest_palette_index(p, pal16, idx_cache) & 0x0F
                nibble_grid[y][x] = pal_idx
                out_pixels[x, y] = pal16[pal_idx]
    elif dither_mode == "bayer":
        for y in range(height):
            bayer_row = BAYER_8X8[y & 7]
            for x in range(width):
                r, g, b = src_pixels[x, y]
                bias = ((bayer_row[x & 7] + 0.5) / 64.0 - 0.5) * 48.0
                sample = (
                    max(0, min(255, int(round(r + bias)))),
                    max(0, min(255, int(round(g + bias)))),
                    max(0, min(255, int(round(b + bias)))),
                )
                pal_idx = _nearest_palette_index(sample, pal16, idx_cache) & 0x0F
                nibble_grid[y][x] = pal_idx
                out_pixels[x, y] = pal16[pal_idx]
    else:
        kernel = DIFFUSION_KERNELS[dither_mode]
        buf_r = [[float(src_pixels[x, y][0]) for x in range(width)] for y in range(height)]
        buf_g = [[float(src_pixels[x, y][1]) for x in range(width)] for y in range(height)]
        buf_b = [[float(src_pixels[x, y][2]) for x in range(width)] for y in range(height)]

        for y in range(height):
            if y % 2 == 0:
                x_range = range(0, width, 1)
                direction = 1
            else:
                x_range = range(width - 1, -1, -1)
                direction = -1

            for x in x_range:
                orig_r, orig_g, orig_b = src_pixels[x, y]
                tr = max(orig_r - error_clamp, min(orig_r + error_clamp, buf_r[y][x]))
                tg = max(orig_g - error_clamp, min(orig_g + error_clamp, buf_g[y][x]))
                tb = max(orig_b - error_clamp, min(orig_b + error_clamp, buf_b[y][x]))

                sample = (
                    max(0, min(255, int(round(tr)))),
                    max(0, min(255, int(round(tg)))),
                    max(0, min(255, int(round(tb)))),
                )
                pal_idx = _nearest_palette_index(sample, pal16, idx_cache) & 0x0F
                chosen = pal16[pal_idx]
                nibble_grid[y][x] = pal_idx
                out_pixels[x, y] = chosen

                err_r = tr - chosen[0]
                err_g = tg - chosen[1]
                err_b = tb - chosen[2]

                for dx_fwd, dy, weight in kernel:
                    nx = x + dx_fwd * direction
                    ny = y + dy
                    if 0 <= nx < width and 0 <= ny < height:
                        buf_r[ny][nx] += err_r * weight
                        buf_g[ny][nx] += err_g * weight
                        buf_b[ny][nx] += err_b * weight

    row_bytes = width // 2
    packed = bytearray(row_bytes * height)
    for y in range(height):
        row = nibble_grid[y]
        row_base = y * row_bytes
        for bx in range(row_bytes):
            hi = row[bx * 2] & 0x0F
            lo = row[bx * 2 + 1] & 0x0F
            packed[row_base + bx] = (hi << 4) | lo

    return out_img, bytes(packed), nibble_grid


def dither_ordered_bayer(
    image: Image.Image,
    attr_scanlines: list[list[int]],
    ulanext_enabled: bool,
    ulaplus_enabled: bool,
    mask: int,
    palette_16: list[RGB],
    ulaplus_palette_64: list[RGB],
    ink_bank: list[RGB],
    paper_bank: list[RGB],
    dither_mode: str = "bayer",
) -> tuple[Image.Image, list[list[bytes]]]:
    """
    Map or 8x8 Bayer-dither a 256x192 image using each cell's (c_ink, c_paper) pair.
    When `dither_mode == "none"`, selects the closer of `c_ink` or `c_paper` directly.
    """
    src_pixels = image.convert("RGB").load()
    out_img = Image.new("RGB", (256, 192))
    out_pixels = out_img.load()
    bitmap_grid: list[list[bytes]] = []

    for by in range(24):
        row_bitmaps: list[bytes] = []
        y0 = by * 8
        for bx in range(32):
            x0 = bx * 8
            cell_bytes = bytearray(8)

            for dy in range(8):
                y = y0 + dy
                c_ink, c_paper = decode_attribute_colors(
                    attr_scanlines[y][bx],
                    ulanext_enabled=ulanext_enabled,
                    ulaplus_enabled=ulaplus_enabled,
                    mask=mask,
                    palette_16=palette_16,
                    ulaplus_palette_64=ulaplus_palette_64,
                    ink_bank=ink_bank,
                    paper_bank=paper_bank,
                )
                ab_x = c_ink[0] - c_paper[0]
                ab_y = c_ink[1] - c_paper[1]
                ab_z = c_ink[2] - c_paper[2]
                ab_len_sq = ab_x * ab_x + ab_y * ab_y + ab_z * ab_z

                row_byte = 0
                bayer_row = BAYER_8X8[dy]
                for dx in range(8):
                    p = src_pixels[x0 + dx, y]
                    if dither_mode == "none":
                        use_ink = _sq_rgb_dist(p, c_ink) < _sq_rgb_dist(p, c_paper)
                    else:
                        if ab_len_sq == 0:
                            t = 0.0
                        else:
                            ap_x = p[0] - c_paper[0]
                            ap_y = p[1] - c_paper[1]
                            ap_z = p[2] - c_paper[2]
                            t = (ap_x * ab_x + ap_y * ab_y + ap_z * ab_z) / ab_len_sq
                            if t < 0.0:
                                t = 0.0
                            elif t > 1.0:
                                t = 1.0
                        threshold = (bayer_row[dx] + 0.5) / 64.0
                        use_ink = t > threshold

                    if use_ink:
                        row_byte |= 1 << (7 - dx)
                        out_pixels[x0 + dx, y] = c_ink
                    else:
                        out_pixels[x0 + dx, y] = c_paper

                cell_bytes[dy] = row_byte

            row_bitmaps.append(bytes(cell_bytes))
        bitmap_grid.append(row_bitmaps)

    return out_img, bitmap_grid


def dither_error_diffusion(
    image: Image.Image,
    attr_scanlines: list[list[int]],
    ulanext_enabled: bool,
    ulaplus_enabled: bool,
    mask: int,
    palette_16: list[RGB],
    ulaplus_palette_64: list[RGB],
    ink_bank: list[RGB],
    paper_bank: list[RGB],
    kernel_name: str = "floyd-steinberg",
    error_clamp: float = 128.0,
) -> tuple[Image.Image, list[list[bytes]]]:
    """Apply full-screen serpentine 3D RGB error diffusion across a 256x192 image."""
    if kernel_name not in DIFFUSION_KERNELS:
        raise ValueError(f"Unsupported diffusion kernel: {kernel_name}")
    kernel = DIFFUSION_KERNELS[kernel_name]

    width, height = 256, 192
    src_pixels = image.convert("RGB").load()

    buf_r = [[0.0] * width for _ in range(height)]
    buf_g = [[0.0] * width for _ in range(height)]
    buf_b = [[0.0] * width for _ in range(height)]
    for y in range(height):
        for x in range(width):
            r, g, b = src_pixels[x, y]
            buf_r[y][x] = float(r)
            buf_g[y][x] = float(g)
            buf_b[y][x] = float(b)

    cell_colors: list[list[tuple[RGB, RGB]]] = [
        [
            decode_attribute_colors(
                attr_scanlines[y][bx],
                ulanext_enabled=ulanext_enabled,
                ulaplus_enabled=ulaplus_enabled,
                mask=mask,
                palette_16=palette_16,
                ulaplus_palette_64=ulaplus_palette_64,
                ink_bank=ink_bank,
                paper_bank=paper_bank,
            )
            for bx in range(32)
        ]
        for y in range(height)
    ]

    out_img = Image.new("RGB", (width, height))
    out_pixels = out_img.load()
    bit_plane = [[0] * width for _ in range(height)]

    for y in range(height):
        if y % 2 == 0:
            x_range = range(0, width, 1)
            direction = 1
        else:
            x_range = range(width - 1, -1, -1)
            direction = -1

        row_cells = cell_colors[y]
        row_r = buf_r[y]
        row_g = buf_g[y]
        row_b = buf_b[y]

        for x in x_range:
            orig_r, orig_g, orig_b = src_pixels[x, y]
            tr = max(orig_r - error_clamp, min(orig_r + error_clamp, row_r[x]))
            tg = max(orig_g - error_clamp, min(orig_g + error_clamp, row_g[x]))
            tb = max(orig_b - error_clamp, min(orig_b + error_clamp, row_b[x]))

            c_ink, c_paper = row_cells[x >> 3]

            dr_i = tr - c_ink[0]
            dg_i = tg - c_ink[1]
            db_i = tb - c_ink[2]
            dist_ink = dr_i * dr_i + dg_i * dg_i + db_i * db_i

            dr_p = tr - c_paper[0]
            dg_p = tg - c_paper[1]
            db_p = tb - c_paper[2]
            dist_paper = dr_p * dr_p + dg_p * dg_p + db_p * db_p

            if dist_ink < dist_paper:
                chosen = c_ink
                bit_plane[y][x] = 1
                err_r, err_g, err_b = dr_i, dg_i, db_i
            else:
                chosen = c_paper
                bit_plane[y][x] = 0
                err_r, err_g, err_b = dr_p, dg_p, db_p

            out_pixels[x, y] = chosen

            for dx_fwd, dy, weight in kernel:
                nx = x + dx_fwd * direction
                ny = y + dy
                if 0 <= nx < width and 0 <= ny < height:
                    buf_r[ny][nx] += err_r * weight
                    buf_g[ny][nx] += err_g * weight
                    buf_b[ny][nx] += err_b * weight

    bitmap_grid: list[list[bytes]] = []
    for by in range(24):
        row_bitmaps: list[bytes] = []
        y0 = by * 8
        for bx in range(32):
            x0 = bx * 8
            cell_bytes = bytearray(8)
            for dy in range(8):
                bits = bit_plane[y0 + dy]
                row_byte = 0
                for dx in range(8):
                    if bits[x0 + dx]:
                        row_byte |= 1 << (7 - dx)
                cell_bytes[dy] = row_byte
            row_bitmaps.append(bytes(cell_bytes))
        bitmap_grid.append(row_bitmaps)

    return out_img, bitmap_grid


def dither_shr_two_color(
    image: Image.Image,
    c_paper: RGB,
    c_ink: RGB,
    dither_mode: str = "bayer",
    error_clamp: float = 128.0,
) -> tuple[Image.Image, bytes]:
    """
    Dither or map a 512x192 SHR image using a two-color (c_paper, c_ink) pair.
    Returns (preview_image_512x192, linear_12288_byte_bitmap).
    """
    width, height = 512, 192
    src_pixels = image.convert("RGB").load()
    out_img = Image.new("RGB", (width, height))
    out_pixels = out_img.load()
    bit_plane = [[0] * width for _ in range(height)]

    if dither_mode == "none":
        for y in range(height):
            for x in range(width):
                p = src_pixels[x, y]
                if _sq_rgb_dist(p, c_ink) < _sq_rgb_dist(p, c_paper):
                    bit_plane[y][x] = 1
                    out_pixels[x, y] = c_ink
                else:
                    bit_plane[y][x] = 0
                    out_pixels[x, y] = c_paper
    elif dither_mode == "bayer":
        ab_x = c_ink[0] - c_paper[0]
        ab_y = c_ink[1] - c_paper[1]
        ab_z = c_ink[2] - c_paper[2]
        ab_len_sq = ab_x * ab_x + ab_y * ab_y + ab_z * ab_z

        for y in range(height):
            bayer_row = BAYER_8X8[y & 7]
            for x in range(width):
                p = src_pixels[x, y]
                if ab_len_sq == 0:
                    t = 0.0
                else:
                    ap_x = p[0] - c_paper[0]
                    ap_y = p[1] - c_paper[1]
                    ap_z = p[2] - c_paper[2]
                    t = (ap_x * ab_x + ap_y * ab_y + ap_z * ab_z) / ab_len_sq
                    if t < 0.0:
                        t = 0.0
                    elif t > 1.0:
                        t = 1.0

                threshold = (bayer_row[x & 7] + 0.5) / 64.0
                if t > threshold:
                    bit_plane[y][x] = 1
                    out_pixels[x, y] = c_ink
                else:
                    bit_plane[y][x] = 0
                    out_pixels[x, y] = c_paper
    else:
        kernel = DIFFUSION_KERNELS[dither_mode]
        buf_r = [[float(src_pixels[x, y][0]) for x in range(width)] for y in range(height)]
        buf_g = [[float(src_pixels[x, y][1]) for x in range(width)] for y in range(height)]
        buf_b = [[float(src_pixels[x, y][2]) for x in range(width)] for y in range(height)]

        for y in range(height):
            if y % 2 == 0:
                x_range = range(0, width, 1)
                direction = 1
            else:
                x_range = range(width - 1, -1, -1)
                direction = -1

            for x in x_range:
                orig_r, orig_g, orig_b = src_pixels[x, y]
                tr = max(orig_r - error_clamp, min(orig_r + error_clamp, buf_r[y][x]))
                tg = max(orig_g - error_clamp, min(orig_g + error_clamp, buf_g[y][x]))
                tb = max(orig_b - error_clamp, min(orig_b + error_clamp, buf_b[y][x]))

                dr_i = tr - c_ink[0]
                dg_i = tg - c_ink[1]
                db_i = tb - c_ink[2]
                dist_ink = dr_i * dr_i + dg_i * dg_i + db_i * db_i

                dr_p = tr - c_paper[0]
                dg_p = tg - c_paper[1]
                db_p = tb - c_paper[2]
                dist_paper = dr_p * dr_p + dg_p * dg_p + db_p * db_p

                if dist_ink < dist_paper:
                    chosen = c_ink
                    bit_plane[y][x] = 1
                    err_r, err_g, err_b = dr_i, dg_i, db_i
                else:
                    chosen = c_paper
                    bit_plane[y][x] = 0
                    err_r, err_g, err_b = dr_p, dg_p, db_p

                out_pixels[x, y] = chosen

                for dx_fwd, dy, weight in kernel:
                    nx = x + dx_fwd * direction
                    ny = y + dy
                    if 0 <= nx < width and 0 <= ny < height:
                        buf_r[ny][nx] += err_r * weight
                        buf_g[ny][nx] += err_g * weight
                        buf_b[ny][nx] += err_b * weight

    packed_rows = bytearray(width // 8 * height)
    for y in range(height):
        row_bits = bit_plane[y]
        row_base = y * 64
        for bx in range(64):
            x0 = bx * 8
            byte_val = 0
            for dx in range(8):
                if row_bits[x0 + dx]:
                    byte_val |= 1 << (7 - dx)
            packed_rows[row_base + bx] = byte_val

    return out_img, bytes(packed_rows)