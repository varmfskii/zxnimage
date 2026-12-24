"""Compatibility wrapper: simple-palette selection now lives in palette_chooser.

Kept so existing callers (the --pal-method CLI patch) keep working.  New code should
use palette_chooser.choose_palette / PaletteOptions directly.
"""

from __future__ import annotations

from PIL import Image

from .palette_chooser import PaletteOptions, choose_palette

RGB = tuple[int, int, int]
METHODS = ("legacy", "auto", "cube", "kmeans")


def select_palette(
    image: Image.Image,
    palette_size: int,
    dither_mode: str,
    method: str = "auto",
    bits: int = 9,
) -> list[RGB]:
    """Return exactly `palette_size` colours (short results are padded with black)."""
    options = PaletteOptions(size=palette_size, dither=dither_mode, method=method, bits=bits)
    return choose_palette(image, options).palette
