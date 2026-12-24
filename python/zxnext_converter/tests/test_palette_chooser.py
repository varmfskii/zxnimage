"""Tests for the single palette chooser (zxnext_gfx.palette_chooser)."""

import numpy as np
import pytest
from PIL import Image

from zxnext_gfx.kmeans_palette import make_grid
from zxnext_gfx.palette_chooser import (
    BANK_METHODS, SIMPLE_METHODS, ULANEXT_TIERS, PaletteOptions, choose_palette,
)
from zxnext_gfx.palette_select import select_palette


@pytest.fixture(scope="module")
def image():
    """256x192: gradients, flat shapes and a little noise, so many colours are present."""
    h, w = 192, 256
    y, x = np.mgrid[0:h, 0:w]
    rng = np.random.default_rng(7)
    im = np.stack([x / w, y / h, (np.sin(x / 25.0 + y / 40.0) + 1) / 2], -1)
    im[40:110, 30:120] = (0.85, 0.15, 0.15)
    im[60:150, 150:230] = (0.1, 0.45, 0.85)
    im = np.clip(im + rng.normal(0, 0.03, im.shape), 0, 1)
    return Image.fromarray((im * 255).astype(np.uint8))


def _valid(colors, bits):
    ok = {tuple(int(v) for v in c) for c in make_grid(bits)}
    return all(tuple(c) in ok for c in colors)


# ----------------------------------------------------------------------- options ---


@pytest.mark.parametrize("kwargs", [
    dict(dither="ordered"), dict(bits=7), dict(metric="lab"), dict(size=1), dict(size=257),
    dict(method="pair"),                                   # bank method on a simple palette
    dict(ulanext_mask=0x0F, method="kmeans"),              # simple method on banks
    dict(ulanext_mask=0x0F, method="paper"),               # paper only for $FF
    dict(ulanext_mask=0x02), dict(ulanext_mask=0x0F, mode="shr"),
])
def test_invalid_options_rejected(kwargs):
    with pytest.raises(ValueError):
        PaletteOptions(**kwargs)


def test_dither_aliases_normalised():
    assert PaletteOptions(dither="FS").dither == "floyd-steinberg"
    assert PaletteOptions(dither="b").dither == "bayer"


@pytest.mark.parametrize("opts,expected", [
    (dict(size=16, dither="none"), "kmeans"),
    (dict(size=16, dither="bayer"), "kmeans"),
    (dict(size=16, dither="floyd-steinberg"), "cube"),
    (dict(size=16, dither="atkinson"), "cube"),
    (dict(size=256, bits=8), "grid"),
    (dict(size=256, bits=9), "kmeans"),
    (dict(size=256, bits=9, dither="atkinson"), "cube"),
    (dict(ulanext_mask=0x0F), "pair"),
    (dict(ulanext_mask=0x01, mode="mlt"), "pair"),
    (dict(ulanext_mask=0xFF), "paper"),
    (dict(ulanext_mask=0xFF, bits=8, method="pixel"), "pixel"),     # explicit choice wins
    (dict(size=16, method="legacy"), "legacy"),
])
def test_auto_resolution(opts, expected):
    assert PaletteOptions(**opts).resolve_method() == expected


# ------------------------------------------------------------------ simple palettes ---


@pytest.mark.parametrize("size", [2, 16, 64])
@pytest.mark.parametrize("bits", [9, 8])
@pytest.mark.parametrize("method", ["auto", "kmeans", "cube", "legacy"])
def test_simple_size_and_validity(image, size, bits, method):
    r = choose_palette(image, PaletteOptions(size=size, bits=bits, method=method))
    assert len(r.palette) == size and r.ink_bank is None and r.attributes is None
    if method != "legacy" or bits == 8:
        assert _valid(r.palette, bits)


def test_8bit_256_is_the_whole_grid(image):
    r = choose_palette(image, PaletteOptions(size=256, bits=8))
    assert r.method == "grid" and len(set(r.palette)) == 256 and _valid(r.palette, 8)


def test_256_on_9bit_grid(image):
    r = choose_palette(image, PaletteOptions(size=256, bits=9))
    assert len(r.palette) == 256 and _valid(r.palette, 9)


def test_short_palette_is_padded_with_note():
    flat = Image.new("RGB", (64, 64), (200, 30, 30))
    r = choose_palette(flat, PaletteOptions(size=16, method="kmeans"))
    assert len(r.palette) == 16 and r.notes


def test_deterministic(image):
    o = PaletteOptions(size=16, dither="floyd-steinberg")
    assert choose_palette(image, o).palette == choose_palette(image, o).palette


def test_wrapper_matches_chooser(image):
    for dither, method in (("bayer", "auto"), ("atkinson", "auto"), ("none", "kmeans"), ("bayer", "cube")):
        a = select_palette(image, 16, dither, method=method)
        b = choose_palette(image, PaletteOptions(size=16, dither=dither, method=method)).palette
        assert a == b


# ------------------------------------------------------------------------- banks ---


@pytest.mark.parametrize("mask", list(ULANEXT_TIERS))
def test_every_tier_auto(image, mask):
    n_ink, n_pap = ULANEXT_TIERS[mask]
    r = choose_palette(image, PaletteOptions(ulanext_mask=mask, assign=False))
    assert len(r.ink_bank) == n_ink and len(r.paper_bank) == n_pap and r.palette is None
    assert _valid(r.ink_bank, 9) and _valid(r.paper_bank, 9)
    if mask == 0xFF:
        assert r.method == "paper" and _valid(r.paper_bank, 8)       # shared paper is 8-bit


@pytest.mark.parametrize("method", [m for m in BANK_METHODS if m not in ("auto", "paper")])
def test_bank_methods_on_16_16(image, method):
    r = choose_palette(image, PaletteOptions(ulanext_mask=0x0F, method=method, assign=False))
    assert r.method == method and len(r.ink_bank) == 16 and len(r.paper_bank) == 16


@pytest.mark.parametrize("bits", [8, 9])
@pytest.mark.parametrize("method", ["auto", "pixel", "independent", "legacy"])
def test_ff_variants(image, bits, method):
    r = choose_palette(image, PaletteOptions(ulanext_mask=0xFF, bits=bits, method=method, assign=False))
    assert len(r.ink_bank) == 256 and len(r.paper_bank) == 1
    assert _valid(r.ink_bank, bits if (bits == 8 or method != "legacy") else 9)
    assert _valid(r.paper_bank, 8)


def test_ff_8bit_inks_cover_the_grid(image):
    r = choose_palette(image, PaletteOptions(ulanext_mask=0xFF, bits=8, assign=False))
    assert len(set(r.ink_bank)) == 256


def test_paper_shortlist_mode(image):
    r = choose_palette(image, PaletteOptions(ulanext_mask=0xFF, bits=8, exhaustive_paper=False, paper_shortlist=8, assign=False))
    assert len(r.paper_bank) == 1 and _valid(r.paper_bank, 8)


@pytest.mark.parametrize("mode,rows", [("scr", 24), ("mlt", 192)])
@pytest.mark.parametrize("mask", [0x0F, 0x01, 0xFF])
def test_assigned_attributes_shape_and_range(image, mode, rows, mask):
    n_ink, n_pap = ULANEXT_TIERS[mask]
    r = choose_palette(image, PaletteOptions(ulanext_mask=mask, mode=mode, assign=True))
    assert len(r.attributes) == rows and all(len(row) == 32 for row in r.attributes)
    shift = n_ink.bit_length() - 1
    for row in r.attributes:
        for a in row:
            assert 0 <= a <= 255 and (a & (n_ink - 1)) < n_ink and (a >> shift if mask != 0xFF else 0) < n_pap


def test_attributes_render_with_bank_colours_only(image):
    from zxnext_gfx import build_classic_16_palette, expand_attributes_to_scanlines
    from zxnext_gfx.dither import dither_ordered_bayer

    mask, mode = 0x0F, "scr"
    r = choose_palette(image, PaletteOptions(ulanext_mask=mask, mode=mode, assign=True))
    out, _ = dither_ordered_bayer(image, expand_attributes_to_scanlines(r.attributes, mode), True, False, mask,
                                  build_classic_16_palette(), [], r.ink_bank, r.paper_bank, dither_mode="bayer")
    assert out.size == (256, 192)
    used = {tuple(int(v) for v in px) for px in np.unique(np.asarray(out).reshape(-1, 3), axis=0)}
    assert used <= set(r.ink_bank) | set(r.paper_bank)


def test_dither_none_banks(image):
    r = choose_palette(image, PaletteOptions(ulanext_mask=0x0F, dither="none", assign=False))
    assert len(r.ink_bank) == 16 and len(r.paper_bank) == 16
    r = choose_palette(image, PaletteOptions(ulanext_mask=0xFF, bits=8, dither="none", assign=False))
    assert len(r.paper_bank) == 1


def test_banks_need_full_size_image(image):
    with pytest.raises(ValueError):
        choose_palette(image.resize((128, 96)), PaletteOptions(ulanext_mask=0x0F))


def test_banks_deterministic(image):
    o = PaletteOptions(ulanext_mask=0x07, mode="mlt", assign=False)
    a, b = choose_palette(image, o), choose_palette(image, o)
    assert a.ink_bank == b.ink_bank and a.paper_bank == b.paper_bank


def test_attributes_are_on_by_default_for_banks(image):
    r = choose_palette(image, PaletteOptions(ulanext_mask=0x0F))
    assert r.attributes is not None
    assert choose_palette(image, PaletteOptions(ulanext_mask=0x0F, assign=False)).attributes is None
    assert choose_palette(image, PaletteOptions(size=16)).attributes is None   # simple palettes never have them


def test_experimental_bank_knobs_validated_and_neutral_by_default(image):
    with pytest.raises(ValueError):
        PaletteOptions(ulanext_mask=0x0F, bank_min_share=0.9)
    with pytest.raises(ValueError):
        PaletteOptions(ulanext_mask=0x0F, bank_weight_power=0)
    base = choose_palette(image, PaletteOptions(ulanext_mask=0x0F, assign=False))
    same = choose_palette(image, PaletteOptions(ulanext_mask=0x0F, assign=False, bank_weight_power=1.0, bank_min_share=0.0))
    assert base.ink_bank == same.ink_bank and base.paper_bank == same.paper_bank
    tweaked = choose_palette(image, PaletteOptions(ulanext_mask=0x0F, assign=False, bank_min_share=0.3))
    assert len(tweaked.ink_bank) == 16 and len(tweaked.paper_bank) == 16


@pytest.mark.parametrize("dither,expected", [
    ("bluenoise", "kmeans"), ("halftone4", "kmeans"), ("noise", "kmeans"), ("bayer16", "kmeans"),
    ("jarvis", "cube"), ("stucki", "cube"), ("riemersma", "cube"), ("sierra-lite", "cube"),
])
def test_new_dithers_resolve_by_classification(dither, expected):
    assert PaletteOptions(size=16, dither=dither).resolve_method() == expected
