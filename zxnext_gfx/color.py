"""Color quantization, bit-packing, and ULANext tier helpers."""

import math

DEFAULT_TS2068_BRIGHT_BLACK: tuple[int, int, int] = (42, 42, 42)
MAX_PALETTE_COLORS: int = 257
MAX_ULA_PALETTE_ENTRIES: int = 256

# ULANext mask -> (ink_count, paper_count) per FORMAT.md
ULANEXT_TIERS: dict[int, tuple[int, int]] = {
    0x01: (2, 128),
    0x03: (4, 64),
    0x07: (8, 32),
    0x0F: (16, 16),
    0x1F: (32, 8),
    0x3F: (64, 4),
    0x7F: (128, 2),
    0xFF: (256, 1),
}

RGB = tuple[int, int, int]


def _next_pow2_clamped(value: int, min_val: int, max_val: int) -> int:
    """Round value up to the next power of two, clamped to [min_val, max_val]."""
    if value <= min_val:
        return min_val
    p = 1 << math.ceil(math.log2(value))
    return min(max_val, max(min_val, p))


def resolve_ulanext_mask(
    ink_colors: int | None = None,
    paper_colors: int | None = None,
) -> int:
    """
    Resolve ULANext mask ($01..$FF) from requested ink or paper color count,
    rounding up to the next valid power-of-two tier.
    """
    if ink_colors is not None and paper_colors is not None:
        raise ValueError("Specify either --ink-colors or --paper-colors, not both.")

    if ink_colors is not None:
        if ink_colors < 1 or ink_colors > 256:
            raise ValueError(f"Ink color count must be in 1..256, got {ink_colors}")
        inks = _next_pow2_clamped(ink_colors, 2, 256)
        for mask, (n_ink, _) in ULANEXT_TIERS.items():
            if n_ink == inks:
                return mask
        return 0xFF

    if paper_colors is not None:
        if paper_colors < 1 or paper_colors > 128:
            raise ValueError(f"Paper color count must be in 1..128, got {paper_colors}")
        papers = _next_pow2_clamped(paper_colors, 1, 128)
        for mask, (_, n_paper) in ULANEXT_TIERS.items():
            if n_paper == papers:
                return mask
        return 0xFF

    return 0x0F


def quantize_to_next_9bit(rgb: RGB) -> RGB:
    """Quantize RGB to Next 9-bit color (3 bits/channel) and expand to 8-bit RGB."""
    r3 = min(7, max(0, (rgb[0] * 7 + 127) // 255))
    g3 = min(7, max(0, (rgb[1] * 7 + 127) // 255))
    b3 = min(7, max(0, (rgb[2] * 7 + 127) // 255))
    return (
        (r3 * 255 + 3) // 7,
        (g3 * 255 + 3) // 7,
        (b3 * 255 + 3) // 7,
    )


def quantize_to_next_8bit_rgb(rgb: RGB) -> RGB:
    """Quantize RGB to Next 8-bit RRRGGGBB / ULAplus GGGRRRBB and expand to 8-bit RGB."""
    r3 = min(7, max(0, (rgb[0] * 7 + 127) // 255))
    g3 = min(7, max(0, (rgb[1] * 7 + 127) // 255))
    b2 = min(3, max(0, (rgb[2] * 3 + 127) // 255))
    b3 = (b2 << 1) | (b2 >> 1)
    return (
        (r3 * 255 + 3) // 7,
        (g3 * 255 + 3) // 7,
        (b3 * 255 + 3) // 7,
    )


def rgb_to_next_8bit_byte(rgb: RGB) -> int:
    """Encode an RGB triplet into a Next 8-bit RRRGGGBB byte."""
    r3 = min(7, max(0, (rgb[0] * 7 + 127) // 255))
    g3 = min(7, max(0, (rgb[1] * 7 + 127) // 255))
    b2 = min(3, max(0, (rgb[2] * 3 + 127) // 255))
    return ((r3 & 0x07) << 5) | ((g3 & 0x07) << 2) | (b2 & 0x03)


def rgb_to_ulaplus_byte(rgb: RGB) -> int:
    """Encode an RGB triplet into a ULAplus 8-bit GGGRRRBB byte."""
    r3 = min(7, max(0, (rgb[0] * 7 + 127) // 255))
    g3 = min(7, max(0, (rgb[1] * 7 + 127) // 255))
    b2 = min(3, max(0, (rgb[2] * 3 + 127) // 255))
    return ((g3 & 0x07) << 5) | ((r3 & 0x07) << 2) | (b2 & 0x03)


def rgb_to_next_9bit_bytes(rgb: RGB) -> tuple[int, int]:
    """
    Encode an RGB triplet into two Next 9-bit palette bytes in palette-port write order:
      byte 0: RRRGGGBB (top 2 bits of blue)
      byte 1: 0000000B (LSB of blue in bit 0)
    """
    r3 = min(7, max(0, (rgb[0] * 7 + 127) // 255))
    g3 = min(7, max(0, (rgb[1] * 7 + 127) // 255))
    b3 = min(7, max(0, (rgb[2] * 7 + 127) // 255))
    byte0 = ((r3 & 0x07) << 5) | ((g3 & 0x07) << 2) | ((b3 >> 1) & 0x03)
    byte1 = b3 & 0x01
    return byte0, byte1


def next_9bit_bytes_to_rgb(byte0: int, byte1: int = 0) -> RGB:
    """Decode Next 9-bit palette bytes (byte0=RRRGGGBB, byte1 bit0=B0) to 8-bit RGB."""
    r3 = (byte0 >> 5) & 0x07
    g3 = (byte0 >> 2) & 0x07
    b3 = ((byte0 & 0x03) << 1) | (byte1 & 0x01)
    return (
        (r3 * 255 + 3) // 7,
        (g3 * 255 + 3) // 7,
        (b3 * 255 + 3) // 7,
    )


def next_8bit_byte_to_rgb(val: int) -> RGB:
    """Decode a Next 8-bit RRRGGGBB value to 8-bit RGB."""
    r3 = (val >> 5) & 0x07
    g3 = (val >> 2) & 0x07
    b2 = val & 0x03
    b3 = (b2 << 1) | (b2 >> 1)
    return (
        (r3 * 255 + 3) // 7,
        (g3 * 255 + 3) // 7,
        (b3 * 255 + 3) // 7,
    )