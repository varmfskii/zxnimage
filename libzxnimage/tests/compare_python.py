#!/usr/bin/env python3
"""Compare deterministic C library outputs with the Python zxnext_converter.

Requires numpy and Pillow. Builds libzxnimage and tests/dump_outputs.c, generates
the same synthetic fixture used by the Python test suite, then compares outputs
byte for byte for all deterministic algorithms.
"""
from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
REPO = ROOT.parent
PYDIR = REPO / "python" / "zxnext_converter"
sys.path.insert(0, str(PYDIR))

from zxnext_gfx import (  # noqa: E402
    build_9bit_helper_image,
    build_corner_mediancut_palette,
    build_indexed_palette,
    build_nodither_palette,
    build_ulanext_banks_from_pairs,
    build_classic_16_palette,
    choose_attributes,
    dither_error_diffusion,
    dither_indexed_8bit,
    dither_nibble_packed,
    dither_ordered_bayer,
    expand_attributes_to_scanlines,
    find_unconstrained_best_pairs,
    pack_zx_screen,
)
from zxnext_gfx import dithering as D  # noqa: E402


def make_fixture() -> Image.Image:
    h, w = 192, 256
    y, x = np.mgrid[0:h, 0:w]
    rng = np.random.default_rng(3)
    im = np.stack([x / w, y / h, (np.sin(x / 20.0 + y / 30.0) + 1) / 2], -1)
    im[30:100, 20:110] = (0.9, 0.2, 0.15)
    im = np.clip(im + rng.normal(0, 0.03, im.shape), 0, 1)
    return Image.fromarray((im * 255).astype(np.uint8))


def rgb_bytes(colors) -> bytes:
    return b"".join(bytes(int(v) for v in c) for c in colors)


def main() -> int:
    subprocess.run(["make", "-C", str(ROOT), "-s"], check=True)
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        dump = td / "dump_outputs"
        subprocess.run([
            "gcc", "-O2", "-std=c99", f"-I{ROOT}",
            f"-I{ROOT.parent / 'libretroimage'}", str(HERE / "dump_outputs.c"),
            str(ROOT / "libzxnimage.a"),
            str(ROOT.parent / "libretroimage" / "libretroimage.a"),
            "-lm", "-o", str(dump)
        ], check=True)
        img = make_fixture()
        ppm = td / "img.ppm"
        img.save(ppm)
        out = td / "out"
        out.mkdir()
        subprocess.run([str(dump), str(ppm), str(out)], check=True)

        failures = []

        def cmp(name, actual: bytes, expected: bytes):
            if actual != expected:
                n = min(len(actual), len(expected))
                first = next((i for i in range(n) if actual[i] != expected[i]), n)
                failures.append(f"{name}: differ at byte {first} (len {len(actual)} vs {len(expected)})")
            else:
                print(f"OK   {name}")

        def read(name: str) -> bytes:
            return (out / name).read_bytes()

        pal_bytes = read("pal_indexed16.rgb")
        pal = [tuple(pal_bytes[i:i + 3]) for i in range(0, len(pal_bytes), 3)]
        pal = [tuple(int(v) for v in c) for c in pal]
        helper = build_9bit_helper_image(img)

        cmp("pal_indexed16", pal_bytes, rgb_bytes(build_indexed_palette(helper, 16)))
        cmp("pal_nodither16", read("pal_nodither16.rgb"), rgb_bytes(build_nodither_palette(img, 16)))
        cmp("pal_corner16", read("pal_corner16.rgb"), rgb_bytes(build_corner_mediancut_palette(img, 16)))

        for mode, fname in (("bayer", "legacy_indexed_bayer.bin"), ("floyd-steinberg", "legacy_indexed_fs.bin"),
                            ("atkinson", "legacy_indexed_atkinson.bin"), ("none", "legacy_indexed_none.bin")):
            _, idx = dither_indexed_8bit(img, pal, mode, 128.0)
            cmp(fname, read(fname), idx)

        _, nib_packed, _ = dither_nibble_packed(img, pal, "bayer", 128.0)
        cmp("legacy_nibble_bayer.bin", read("legacy_nibble_bayer.bin"), nib_packed)

        p16 = build_classic_16_palette()
        attrs = choose_attributes(img, "scr", False, False, 0x0F, p16, [], [], [])
        scan = expand_attributes_to_scanlines(attrs, "scr")
        flat_attrs = bytes(a & 0xFF for row in attrs for a in row)
        cmp("attrs_classic_scr.bin", read("attrs_classic_scr.bin"), flat_attrs)
        _, bgrid = dither_ordered_bayer(img, scan, False, False, 0x0F, p16, [], [], [], dither_mode="bayer")
        cmp("legacy_ordered_bayer.bin", read("legacy_ordered_bayer.bin"),
            b"".join(bytes(c) for row in bgrid for c in row))
        _, egrid = dither_error_diffusion(img, scan, False, False, 0x0F, p16, [], [], [],
                                          kernel_name="floyd-steinberg", error_clamp=128.0)
        cmp("legacy_error_fs.bin", read("legacy_error_fs.bin"),
            b"".join(bytes(c) for row in egrid for c in row))
        _, _, packed_scr = pack_zx_screen(bgrid, attrs)
        cmp("packed_scr.bin", read("packed_scr.bin"), packed_scr)

        algos = ["none", "bayer2", "bayer4", "bayer8", "bayer16", "halftone4",
                 "floyd-steinberg", "jarvis", "stucki", "burkes", "sierra", "sierra2",
                 "sierra-lite", "atkinson", "riemersma"]
        for algo in algos:
            r = D.dither_palette(img, pal, D.DitherOptions(algorithm=algo))
            fname = f"new_pal_{algo}.bin"
            cmp(fname, read(fname), r.indices.astype(np.uint8).tobytes())

        ink = np.broadcast_to(np.array(pal[15], np.uint8), (192, 256, 3))
        paper = np.broadcast_to(np.array(pal[0], np.uint8), (192, 256, 3))
        for algo, fname in (("floyd-steinberg", "new_pairs_fs.bin"), ("bayer8", "new_pairs_bayer8.bin")):
            r = D.dither_pairs(img, ink, paper, D.DitherOptions(algorithm=algo))
            cmp(fname, read(fname), r.ink_mask.astype(np.uint8).tobytes())

        pairs = find_unconstrained_best_pairs(helper, mode="scr")
        ink_b, pap_b, _ = build_ulanext_banks_from_pairs(helper, pairs, mask=0x07, palette_size=256,
                                                         bright_black=(0, 0, 0))
        cmp("legacy_bank_ink07.rgb", read("legacy_bank_ink07.rgb"), rgb_bytes(ink_b))
        cmp("legacy_bank_paper07.rgb", read("legacy_bank_paper07.rgb"), rgb_bytes(pap_b))

        if failures:
            print("\nFAILURES:")
            for f in failures:
                print("  " + f)
            return 1
        print("\nAll deterministic comparisons match the Python reference.")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
