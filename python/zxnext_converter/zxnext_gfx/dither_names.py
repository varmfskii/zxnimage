"""Dither algorithm names, aliases and classification (no numpy needed).

Classification is what palette selection and the converter key off, so a new algorithm
only has to be put in the right class:

  two-color   threshold style (Bayer, halftone, blue noise, white noise): each pixel is a
              choice between two colours at a ratio, so it behaves like Bayer.
  multicolor  error diffusion (Floyd-Steinberg, Atkinson and the rest of the family):
              each pixel snaps to the nearest colour and passes its error on.
  none        no dithering.
"""

from __future__ import annotations

ORDERED = ("bayer2", "bayer4", "bayer8", "bayer16", "halftone4", "bluenoise", "noise")
DIFFUSION = ("floyd-steinberg", "jarvis", "stucki", "burkes", "sierra", "sierra2", "sierra-lite", "atkinson",
             "riemersma")
ALGORITHMS = ("none",) + ORDERED + DIFFUSION

# the four names the original converter implemented; they keep their original meaning
LEGACY = ("none", "bayer", "floyd-steinberg", "atkinson")

ALIASES = {
    "b": "bayer", "bayer": "bayer",          # plain "bayer" is the original engine's 8x8 Bayer
    "f": "floyd-steinberg", "fs": "floyd-steinberg", "floyd": "floyd-steinberg",
    "a": "atkinson", "n": "none",
    "jjn": "jarvis", "jarvis-judice-ninke": "jarvis",
    "sierra3": "sierra", "sierra-2": "sierra2", "sierralite": "sierra-lite",
    "blue": "bluenoise", "blue-noise": "bluenoise", "white": "noise", "random": "noise", "halftone": "halftone4",
}


def canonical(name: str) -> str:
    """Canonical algorithm name; raises ValueError for an unknown one."""
    key = name.strip().lower()
    key = ALIASES.get(key, key)
    if key not in ALGORITHMS and key != "bayer":
        raise ValueError(f"unknown dither algorithm {name!r}; choose from {sorted(set(ALGORITHMS) | {'bayer'})}")
    return key


def classify(name: str) -> str:
    """'none', 'two-color' or 'multicolor'."""
    key = canonical(name)
    if key == "none":
        return "none"
    return "two-color" if key == "bayer" or key in ORDERED else "multicolor"
