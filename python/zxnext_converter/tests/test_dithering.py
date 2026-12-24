"""Dithering engine: classification, matrices, contexts, tone tracking, legacy equivalence."""

import numpy as np
import pytest
from PIL import Image

from zxnext_gfx import dither as legacy
from zxnext_gfx import dithering as D
from zxnext_gfx.dither_names import ALGORITHMS, DIFFUSION, LEGACY, ORDERED, canonical, classify


def _flat(value, size=(64, 64)):
    return Image.new("RGB", size, (value, value, value))


# ----------------------------------------------------------------------- classification ---


def test_every_algorithm_is_classified():
    for name in ALGORITHMS:
        assert classify(name) in ("none", "two-color", "multicolor")
    assert {n for n in ALGORITHMS if classify(n) == "two-color"} == set(ORDERED)
    assert {n for n in ALGORITHMS if classify(n) == "multicolor"} == set(DIFFUSION)
    assert classify("bayer") == "two-color" and classify("none") == "none"


@pytest.mark.parametrize("alias,expected", [("fs", "floyd-steinberg"), ("JJN", "jarvis"), ("blue", "bluenoise"),
                                            ("b", "bayer"), ("a", "atkinson"), ("halftone", "halftone4")])
def test_aliases(alias, expected):
    assert canonical(alias) == expected


def test_unknown_names_rejected():
    with pytest.raises(ValueError):
        canonical("ordered")
    with pytest.raises(ValueError):
        D.DitherOptions(algorithm="nope")
    with pytest.raises(ValueError):
        D.DitherOptions(strength=3)


def test_legacy_names_are_all_known():
    assert all(canonical(n) == n for n in LEGACY)


# ----------------------------------------------------------------------------- matrices ---


@pytest.mark.parametrize("n", [2, 4, 8, 16])
def test_bayer_is_a_permutation(n):
    assert sorted(D.bayer_matrix(n).ravel().tolist()) == list(range(n * n))


def test_halftone_is_a_permutation():
    assert sorted(D.HALFTONE4.ravel().tolist()) == list(range(16))


def test_blue_noise_is_a_permutation_with_little_low_frequency_power():
    bn = D.blue_noise_ranks().astype(float)
    assert sorted(bn.ravel().astype(int).tolist()) == list(range(64 * 64))

    def ratio(m):
        f = np.abs(np.fft.fft2(m - m.mean())) ** 2
        r = np.hypot(np.fft.fftfreq(64)[:, None], np.fft.fftfreq(64)[None, :])
        return f[(r > 0) & (r < 0.08)].mean() / f[r > 0.3].mean()

    assert ratio(bn) < 0.1 * ratio(np.random.default_rng(0).random((64, 64)))


@pytest.mark.parametrize("name", list(D.KERNELS))
def test_kernel_weights(name):
    div, taps = D.KERNELS[name]
    total = sum(w for _, _, w in taps) / div
    assert total == pytest.approx(0.75 if name == "atkinson" else 1.0)
    assert all(dy > 0 or dx > 0 for dx, dy, _ in taps)          # only forward / later pixels


# -------------------------------------------------------------- contexts and tone tracking ---


@pytest.mark.parametrize("algo", [a for a in ALGORITHMS if a != "none"])
@pytest.mark.parametrize("linear,value", [(True, 188), (False, 128)])
def test_flat_mid_grey_between_black_and_white_tracks_tone(algo, linear, value):
    """A flat 50% grey (in the mixing space) must come out about half white, in both contexts."""
    img = _flat(value)
    opts = D.DitherOptions(algorithm=algo, linear=linear)
    black, white = (0, 0, 0), (255, 255, 255)
    pal = D.dither_palette(img, [black, white], opts).indices.mean()
    ink = np.broadcast_to(np.array(white, np.uint8), (64, 64, 3))
    paper = np.broadcast_to(np.array(black, np.uint8), (64, 64, 3))
    pair = D.dither_pairs(img, ink, paper, opts).ink_mask.mean()
    assert abs(pal - 0.5) < 0.04 and abs(pair - 0.5) < 0.04


def test_gamma_vs_linear_differ_on_midtones():
    img = _flat(128)
    a = D.dither_palette(img, [(0, 0, 0), (255, 255, 255)], D.DitherOptions(algorithm="bayer8", linear=True)).indices.mean()
    b = D.dither_palette(img, [(0, 0, 0), (255, 255, 255)], D.DitherOptions(algorithm="bayer8", linear=False)).indices.mean()
    assert a < 0.3 < 0.45 < b            # sRGB 128 is about 22% linear light, but 50% when mixed in gamma space


@pytest.fixture(scope="module")
def picture():
    h, w = 48, 64
    y, x = np.mgrid[0:h, 0:w]
    rng = np.random.default_rng(5)
    arr = np.stack([x / w, y / h, (np.sin(x / 9.0 + y / 7.0) + 1) / 2], -1)
    return Image.fromarray((np.clip(arr + rng.normal(0, 0.02, arr.shape), 0, 1) * 255).astype(np.uint8))


PAL = [(0, 0, 0), (255, 255, 255), (200, 30, 30), (30, 200, 30), (30, 30, 200), (230, 230, 40), (40, 220, 220),
       (220, 40, 220), (120, 120, 120), (90, 60, 30)]


@pytest.mark.parametrize("algo", ALGORITHMS)
def test_palette_context(picture, algo):
    r = D.dither_palette(picture, PAL, D.DitherOptions(algorithm=algo))
    assert r.indices.shape == (48, 64) and r.indices.max() < len(PAL)
    used = {tuple(c) for c in np.unique(np.asarray(r.image).reshape(-1, 3), axis=0)}
    assert used <= set(PAL)
    assert np.array_equal(np.asarray(r.image), np.array(PAL, np.uint8)[r.indices])
    again = D.dither_palette(picture, PAL, D.DitherOptions(algorithm=algo))
    assert np.array_equal(r.indices, again.indices)                    # deterministic


@pytest.mark.parametrize("algo", ALGORITHMS)
def test_pair_context(picture, algo):
    ink = np.broadcast_to(np.array((240, 200, 40), np.uint8), (48, 64, 3))
    paper = np.broadcast_to(np.array((20, 30, 140), np.uint8), (48, 64, 3))
    r = D.dither_pairs(picture, ink, paper, D.DitherOptions(algorithm=algo))
    assert r.ink_mask.shape == (48, 64)
    used = {tuple(c) for c in np.unique(np.asarray(r.image).reshape(-1, 3), axis=0)}
    assert used <= {(240, 200, 40), (20, 30, 140)}


def test_equal_ink_and_paper_is_flat(picture):
    c = np.broadcast_to(np.array((10, 200, 90), np.uint8), (48, 64, 3))
    r = D.dither_pairs(picture, c, c, D.DitherOptions(algorithm="floyd-steinberg"))
    assert not r.ink_mask.any() and (np.asarray(r.image) == (10, 200, 90)).all()


def test_duplicate_palette_entries_map_to_first(picture):
    pal = [(0, 0, 0), (255, 255, 255), (0, 0, 0), (255, 255, 255)]
    r = D.dither_palette(picture, pal, D.DitherOptions(algorithm="bayer8"))
    assert set(np.unique(r.indices)) <= {0, 1}


# ----------------------------------------------------------- adapters match the legacy engine ---


def test_adapters_reproduce_legacy_layout_with_no_dither():
    """No dithering, gamma-space maths: output must equal the legacy bytes (up to exact ties)."""
    h, w = 192, 256
    y, x = np.mgrid[0:h, 0:w]
    arr = np.stack([x / w, y / h, (np.sin(x / 20.0 + y / 30.0) + 1) / 2], -1)
    img = Image.fromarray((arr * 255).astype(np.uint8))
    opt = D.DitherOptions(algorithm="none", linear=False)
    pal = [tuple(int(v) for v in c) for c in np.random.default_rng(1).integers(0, 256, (40, 3))]

    a, b = legacy.dither_indexed_8bit(img, pal, "none", 128.0)[1], D.dither_indexed_8bit(img, pal, opt)[1]
    assert len(a) == len(b) == w * h
    assert np.mean(np.frombuffer(a, np.uint8) != np.frombuffer(b, np.uint8)) < 0.001

    la, lb = legacy.dither_nibble_packed(img, pal[:16], "none", 128.0), D.dither_nibble_packed(img, pal[:16], opt)
    assert len(la[1]) == len(lb[1]) == w // 2 * h and np.mean(np.frombuffer(la[1], np.uint8) != np.frombuffer(lb[1], np.uint8)) < 0.002
    assert len(lb[2]) == h and len(lb[2][0]) == w

    wide = img.resize((512, 192))
    assert legacy.dither_shr_two_color(wide, (10, 10, 60), (240, 230, 200), "none", 128.0)[1] == \
        D.dither_shr_two_color(wide, (10, 10, 60), (240, 230, 200), opt)[1]


@pytest.mark.parametrize("mode", ["scr", "mlt"])
def test_attribute_adapter_layout(mode):
    from zxnext_gfx import build_classic_16_palette, choose_attributes, expand_attributes_to_scanlines

    h, w = 192, 256
    y, x = np.mgrid[0:h, 0:w]
    img = Image.fromarray((np.stack([x / w, y / h, (x + y) % 64 / 64], -1) * 255).astype(np.uint8))
    p16 = build_classic_16_palette()
    sc = expand_attributes_to_scanlines(choose_attributes(img, mode, False, False, 0x0F, p16, [], [], []), mode)
    opt = D.DitherOptions(algorithm="none", linear=False)
    a = legacy.dither_ordered_bayer(img, sc, False, False, 0x0F, p16, [], [], [], dither_mode="none")[1]
    b = D.dither_attribute_cells(img, sc, False, False, 0x0F, p16, [], [], [], opt)[1]
    assert len(b) == 24 and all(len(row) == 32 and all(len(c) == 8 for c in row) for row in b)
    differing = sum(a[r][c] != b[r][c] for r in range(24) for c in range(32))
    assert differing <= 0.02 * 768                                  # only exact ties may differ
