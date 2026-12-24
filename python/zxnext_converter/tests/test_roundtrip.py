"""Run the real CLI, decode the dump with independent decoders, compare with the preview."""

import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest
from PIL import Image, ImageChops

import decoders as D

ROOT = Path(__file__).resolve().parent.parent


@pytest.fixture(scope="module")
def source(tmp_path_factory):
    h, w = 192, 256
    y, x = np.mgrid[0:h, 0:w]
    rng = np.random.default_rng(3)
    im = np.stack([x / w, y / h, (np.sin(x / 20.0 + y / 30.0) + 1) / 2], -1)
    im[30:100, 20:110] = (0.9, 0.2, 0.15)
    im = np.clip(im + rng.normal(0, 0.03, im.shape), 0, 1)
    path = tmp_path_factory.mktemp("rt") / "img.png"
    Image.fromarray((im * 255).astype(np.uint8)).save(path)
    return path


def convert(source, tmp_path, *args):
    preview = tmp_path / "preview.png"
    r = subprocess.run([sys.executable, str(ROOT / "zxnext_convert.py"), *args, "-o", str(tmp_path), "-i", str(preview), str(source)],
                       capture_output=True, text=True, cwd=ROOT)
    assert r.returncode == 0, r.stderr
    return Image.open(preview).convert("RGB")


def same(a, b):
    return a.size == b.size and ImageChops.difference(a, b).getbbox() is None


@pytest.mark.parametrize("mode,ext,decode", [
    ("scr", "scr", D.dec_scr), ("shc", "shc", D.dec_shc), ("mlt", "mlt", D.dec_mlt), ("mc", "mc", D.dec_mc),
])
def test_attribute_modes(source, tmp_path, mode, ext, decode):
    preview = convert(source, tmp_path, "-m", mode, "-d", "b")
    assert same(decode((tmp_path / f"img.{ext}").read_bytes()), preview)


@pytest.mark.parametrize("method", ["legacy", "auto", "kmeans", "cube"])
@pytest.mark.parametrize("n", [16, 256])
def test_nxi_9bit(source, tmp_path, method, n):
    preview = convert(source, tmp_path, "-m", "nxi", "-n", str(n), "-d", "b", "--pal-method", method)
    data = (tmp_path / "img.nxi").read_bytes()
    assert len(data) == 512 + 49152                       # always a full 256-entry palette
    assert same(D.dec_nxi(data, 9), preview)


@pytest.mark.parametrize("method", ["auto", "kmeans", "cube"])
def test_nxi_8bit_matches_preview(source, tmp_path, method):
    # the new methods choose from the 8-bit grid, so the 8-bit file reproduces the preview exactly
    preview = convert(source, tmp_path, "-m", "nxi", "-n", "256", "-8", "-d", "b", "--pal-method", method)
    data = (tmp_path / "img.nxi").read_bytes()
    assert len(data) == 256 + 49152
    assert same(D.dec_nxi(data, 8), preview)


def test_slr_and_rad(source, tmp_path):
    preview = convert(source, tmp_path, "-m", "slr", "-d", "b", "--pal-method", "auto")
    assert same(D.dec_slr((tmp_path / "img.slr").read_bytes()), preview)
    preview = convert(source, tmp_path, "-m", "rad", "-d", "b", "--pal-method", "cube")
    data = (tmp_path / "img.rad").read_bytes()
    assert len(data) == 6144 + 32 and same(D.dec_rad(data), preview)


def test_sl2_layouts(source, tmp_path):
    preview = convert(source, tmp_path, "-m", "sl2", "-3", "-d", "f", "--pal-method", "auto")
    assert same(D.dec_sl2_320((tmp_path / "img.sl2").read_bytes()), preview)
    preview = convert(source, tmp_path, "-m", "sl2", "-6", "-d", "b", "--pal-method", "auto")     # preview is 2x tall
    decoded = D.dec_sl2_640((tmp_path / "img.sl2").read_bytes())
    assert same(decoded.resize(preview.size, Image.NEAREST), preview)


def test_short_palette_is_padded_to_the_format_length(source, tmp_path):
    for ext, mode, px in (("nxi", "nxi", 49152), ("slr", "slr", 12288), ("sl2", "sl2", 49152)):
        convert(source, tmp_path, "-m", mode, "-n", "16", "-d", "b", "--pal-method", "auto")
        assert (tmp_path / f"img.{ext}").stat().st_size - px == 512


def test_size_above_256_is_a_clean_error(source, tmp_path):
    r = subprocess.run([sys.executable, str(ROOT / "zxnext_convert.py"), "-m", "nxi", "-n", "257", "--pal-method", "auto",
                        "-o", str(tmp_path), str(source)], capture_output=True, text=True, cwd=ROOT)
    assert r.returncode != 0 and "256" in (r.stdout + r.stderr)


@pytest.mark.parametrize("mode,ext,decode,algo", [
    ("scr", "scr", D.dec_scr, "bluenoise"), ("scr", "scr", D.dec_scr, "jarvis"),
    ("mlt", "mlt", D.dec_mlt, "stucki"), ("shc", "shc", D.dec_shc, "halftone4"),
    ("mc", "mc", D.dec_mc, "riemersma"),
])
def test_new_dithers_attribute_modes(source, tmp_path, mode, ext, decode, algo):
    preview = convert(source, tmp_path, "-m", mode, "-d", algo)
    assert same(decode((tmp_path / f"img.{ext}").read_bytes()), preview)


@pytest.mark.parametrize("algo", ["bluenoise", "burkes", "sierra2", "noise"])
def test_new_dithers_indexed(source, tmp_path, algo):
    preview = convert(source, tmp_path, "-m", "nxi", "-n", "16", "-d", algo, "--pal-method", "auto")
    assert same(D.dec_nxi((tmp_path / "img.nxi").read_bytes(), 9), preview)


def test_new_dithers_nibble_and_sl2(source, tmp_path):
    preview = convert(source, tmp_path, "-m", "rad", "-d", "bluenoise", "--pal-method", "auto")
    assert same(D.dec_rad((tmp_path / "img.rad").read_bytes()), preview)
    preview = convert(source, tmp_path, "-m", "sl2", "-6", "-d", "sierra", "--pal-method", "auto")
    assert same(D.dec_sl2_640((tmp_path / "img.sl2").read_bytes()).resize(preview.size, Image.NEAREST), preview)


def test_new_engine_for_a_legacy_name_and_gamma_flag(source, tmp_path):
    lin = convert(source, tmp_path, "-m", "scr", "-d", "bayer", "--dither-engine", "new")
    assert same(D.dec_scr((tmp_path / "img.scr").read_bytes()), lin)
    gam = convert(source, tmp_path, "-m", "scr", "-d", "bayer", "--dither-engine", "new", "--dither-gamma")
    assert not same(lin, gam)


def test_legacy_engine_rejects_new_algorithms(source, tmp_path):
    r = subprocess.run([sys.executable, str(ROOT / "zxnext_convert.py"), "-m", "scr", "-d", "bluenoise", "--dither-engine", "legacy",
                        "-o", str(tmp_path), str(source)], capture_output=True, text=True, cwd=ROOT)
    assert r.returncode != 0 and "new engine" in (r.stdout + r.stderr)
