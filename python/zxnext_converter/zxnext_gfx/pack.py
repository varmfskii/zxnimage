"""Screen dump byte-packing helpers for SCR, SHC, SHR, MLT, MC, and SL2."""


def pack_sl2_320x256_linear(indices: bytes) -> bytes:
    """
    Pack 320x256 (81,920 bytes) 8-bit indices in x*256 + y linear order
    (x = 0..319 outer, y = 0..255 inner).
    """
    expected = 320 * 256
    if len(indices) != expected:
        raise ValueError(f"Expected {expected} bytes for 320x256 SL2, got {len(indices)}")
    out = bytearray(expected)
    for x in range(320):
        col_base = x * 256
        for y in range(256):
            out[col_base + y] = indices[y * 320 + x]
    return bytes(out)


def pack_sl2_640x256_linear(nibble_indices: list[list[int]]) -> bytes:
    """
    Pack 640x256 4-bit nibble indices (256 rows x 640 columns) into 81,920 bytes
    where byte at (x // 2) * 256 + y holds (nibble(x, y) << 4) | nibble(x + 1, y)
    for even x (0..638) and y (0..255).
    """
    if len(nibble_indices) != 256 or any(len(row) != 640 for row in nibble_indices):
        raise ValueError("nibble_indices must be 256 rows by 640 columns")
    out = bytearray((640 // 2) * 256)
    for x in range(0, 640, 2):
        col_base = (x // 2) * 256
        for y in range(256):
            hi = nibble_indices[y][x] & 0x0F
            lo = nibble_indices[y][x + 1] & 0x0F
            out[col_base + y] = (hi << 4) | lo
    return bytes(out)


def _interleaved_offset(y: int, bx: int) -> int:
    """Compute Spectrum/TS2068/Next interleaved video offset (0..6143)."""
    return ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2) | bx


def pack_shr_screen(linear_bitmap: bytes) -> bytes:
    """
    Pack 12,288 linear 512x192 bitmap bytes (64 bytes/scanline x 192 rows) into
    two 6,144-byte Spectrum-interleaved pages:
      - first 6,144 bytes: even 8-pixel columns (byte column 0, 2, 4, ... -> bx 0..31)
      - second 6,144 bytes: odd 8-pixel columns (byte column 1, 3, 5, ... -> bx 0..31)
    """
    if len(linear_bitmap) != 12288:
        raise ValueError(f"Expected 12,288 bytes for SHR bitmap, got {len(linear_bitmap)}")
    out = bytearray(12288)
    for y in range(192):
        src_row = y * 64
        for pair_idx in range(32):
            interleaved_idx = _interleaved_offset(y, pair_idx)
            out[interleaved_idx] = linear_bitmap[src_row + pair_idx * 2]
            out[6144 + interleaved_idx] = linear_bitmap[src_row + pair_idx * 2 + 1]
    return bytes(out)


def pack_zx_screen(
    bitmap_grid: list[list[bytes]],
    attr_grid: list[list[int]],
) -> tuple[bytes, bytes, bytes]:
    """Pack 32x24 bitmap cells and 32x24 attributes (6,144 + 768 = 6,912 bytes)."""
    if len(bitmap_grid) != 24 or any(len(r) != 32 for r in bitmap_grid):
        raise ValueError("bitmap_grid must be 24 rows by 32 columns")
    if len(attr_grid) != 24 or any(len(r) != 32 for r in attr_grid):
        raise ValueError("attr_grid must be 24 rows by 32 columns")

    bitmap_mem = bytearray(6144)
    attr_mem = bytearray(768)

    for by in range(24):
        for bx in range(32):
            cell = bitmap_grid[by][bx]
            if len(cell) != 8:
                raise ValueError(f"Cell ({bx}, {by}) must have 8 bytes, got {len(cell)}")

            for dy in range(8):
                y = by * 8 + dy
                bitmap_mem[_interleaved_offset(y, bx)] = cell[dy]

            attr_mem[by * 32 + bx] = attr_grid[by][bx] & 0xFF

    bitmap_bytes = bytes(bitmap_mem)
    attr_bytes = bytes(attr_mem)
    return bitmap_bytes, attr_bytes, bitmap_bytes + attr_bytes


def pack_ts2068_shc_screen(
    bitmap_grid: list[list[bytes]],
    attr_rows: list[list[int]],
) -> tuple[bytes, bytes, bytes]:
    """Pack 32x24 bitmap cells and 192x32 (8x1) attributes (6,144 + 6,144 = 12,288 bytes)."""
    if len(bitmap_grid) != 24 or any(len(r) != 32 for r in bitmap_grid):
        raise ValueError("bitmap_grid must be 24 rows by 32 columns")
    if len(attr_rows) != 192 or any(len(r) != 32 for r in attr_rows):
        raise ValueError("attr_rows must be 192 rows by 32 columns")

    bitmap_mem = bytearray(6144)
    attr_mem = bytearray(6144)

    for by in range(24):
        for bx in range(32):
            cell = bitmap_grid[by][bx]
            if len(cell) != 8:
                raise ValueError(f"Cell ({bx}, {by}) must have 8 bytes, got {len(cell)}")

            for dy in range(8):
                y = by * 8 + dy
                offset = _interleaved_offset(y, bx)
                bitmap_mem[offset] = cell[dy]
                attr_mem[offset] = attr_rows[y][bx] & 0xFF

    bitmap_bytes = bytes(bitmap_mem)
    attr_bytes = bytes(attr_mem)
    return bitmap_bytes, attr_bytes, bitmap_bytes + attr_bytes


def pack_mlt_screen(
    bitmap_grid: list[list[bytes]],
    attr_rows: list[list[int]],
) -> tuple[bytes, bytes, bytes]:
    """
    Pack 6,144 bitmap bytes in classic Spectrum interleaved order followed by
    6,144 attribute bytes (192x32, 8x1) in linear raster order (12,288 bytes total).
    """
    if len(bitmap_grid) != 24 or any(len(r) != 32 for r in bitmap_grid):
        raise ValueError("bitmap_grid must be 24 rows by 32 columns")
    if len(attr_rows) != 192 or any(len(r) != 32 for r in attr_rows):
        raise ValueError("attr_rows must be 192 rows by 32 columns")

    bitmap_mem = bytearray(6144)
    attr_mem = bytearray(6144)

    for y in range(192):
        by = y // 8
        dy = y % 8
        raster_row_base = y * 32
        for bx in range(32):
            cell = bitmap_grid[by][bx]
            if len(cell) != 8:
                raise ValueError(f"Cell ({bx}, {by}) must have 8 bytes, got {len(cell)}")
            bitmap_mem[_interleaved_offset(y, bx)] = cell[dy]
            attr_mem[raster_row_base + bx] = attr_rows[y][bx] & 0xFF

    bitmap_bytes = bytes(bitmap_mem)
    attr_bytes = bytes(attr_mem)
    return bitmap_bytes, attr_bytes, bitmap_bytes + attr_bytes


def pack_mc_screen(
    bitmap_grid: list[list[bytes]],
    attr_rows: list[list[int]],
) -> tuple[bytes, bytes, bytes]:
    """
    Pack 6,144 bitmap bytes in linear raster order followed by 6,144 attribute bytes
    (192x32, 8x1) in linear raster order (12,288 bytes total).
    """
    if len(bitmap_grid) != 24 or any(len(r) != 32 for r in bitmap_grid):
        raise ValueError("bitmap_grid must be 24 rows by 32 columns")
    if len(attr_rows) != 192 or any(len(r) != 32 for r in attr_rows):
        raise ValueError("attr_rows must be 192 rows by 32 columns")

    bitmap_mem = bytearray(6144)
    attr_mem = bytearray(6144)

    for y in range(192):
        by = y // 8
        dy = y % 8
        row_base = y * 32
        for bx in range(32):
            cell = bitmap_grid[by][bx]
            if len(cell) != 8:
                raise ValueError(f"Cell ({bx}, {by}) must have 8 bytes, got {len(cell)}")
            bitmap_mem[row_base + bx] = cell[dy]
            attr_mem[row_base + bx] = attr_rows[y][bx] & 0xFF

    bitmap_bytes = bytes(bitmap_mem)
    attr_bytes = bytes(attr_mem)
    return bitmap_bytes, attr_bytes, bitmap_bytes + attr_bytes