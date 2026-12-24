# ZX Spectrum / TS2068 / ZX Spectrum Next Screen Converter

Convert images into classic Spectrum, TS2068, and ZX Spectrum Next raw screen dumps using a shared `zxnext_gfx` library, a comprehensive CLI (`zxnext_convert.py`), and mode-specific front ends.

## Project Structure

* `zxnext_gfx/`: Reusable conversion library (`color.py`, `palettes.py`, `attrs.py`, `dither.py`, `pack.py`, `io.py`) plus the palette-selection modules described below (`palette_chooser.py` and the modules it dispatches to).
* `tests/`: pytest suite (chooser behaviour, plus CLI round trips decoded by independent decoders).
* `FINDINGS.md`: what was measured while building the palette selection, with caveats and open items.
* `zxnext_convert.py`: Full-featured CLI supporting all screen modes and flags.
* `to_scr.py`, `to_shc.py`, `to_shr.py`, `to_mlt.py`, `to_mc.py`: Spectrum / TS2068 / ULANext / ULAplus front ends.
* `to_nxi.py`, `to_sl2.py`, `to_slr.py`, `to_rad.py`: ZX Spectrum Next front ends.

## Supported Formats and Layout

* `scr` (`to_scr.py`): `256x192`, `8x8` attrs, `6,912` B (`6,144` bitmap + `768` attrs), `4:3` crop; interleaved bitmap + linear `24x32` attrs; optional ULANext or ULAplus extension.
* `shc` (`to_shc.py`): `256x192`, `8x1` attrs, `12,288` B (`6,144` bitmap + `6,144` attrs), `4:3` crop; interleaved bitmap + interleaved `192x32` attrs; optional ULANext or ULAplus extension.
* `shr` (`to_shr.py`): `512x192`, 2-color hi-res, `12,288` B (+ optional 1 B attr), `4:3` crop; two `6,144`-B Spectrum-interleaved pages (even 8-px columns first, odd 8-px columns second).
* `mlt` (`to_mlt.py`): `256x192`, `8x1` attrs, `12,288` B (`6,144` bitmap + `6,144` attrs), `4:3` crop; Spectrum-interleaved bitmap + linear raster attrs.
* `mc` (`to_mc.py`): `256x192`, `8x1` attrs, `12,288` B (`6,144` bitmap + `6,144` attrs), `4:3` crop; linear raster bitmap + linear raster attrs.
* `nxi` (`to_nxi.py`): `256x192`, 8-bit indexed (`256` color), `49,152` B pixels, `4:3` crop; palette prefix enabled by default (`--no-nxi-pal-prefix` to omit).
* `sl2` (`to_sl2.py`, `-2`): `256x192`, 8-bit indexed (`256` color), `49,152` B pixels, `4:3` crop; linear raster pixels; palette appended by default (`--no-pal-append` to omit).
* `sl2` (`to_sl2.py`, `-3`): `320x256`, 8-bit indexed (`256` color), `81,920` B pixels, `5:4` crop; column-major `x * 256 + y`; palette appended by default (`--no-pal-append` to omit).
* `sl2` (`to_sl2.py`, `-6`): `640x256`, 4-bit nibble (`16` color), `81,920` B pixels, `5:4` crop; `(x // 2) * 256 + y` with `(nibble(x, y) << 4) | nibble(x + 1, y)`; palette appended by default (`--no-pal-append` to omit); preview scaled `2x` vertically (`640x512`).
* `slr` (`to_slr.py`): `128x96`, 8-bit indexed (`256` color), `12,288` B pixels, `4:3` crop; linear row-major pixels; palette appended by default (`--no-pal-append` to omit).
* `rad` (`to_rad.py`): `128x96`, 4-bit nibble (`16` color), `6,144` B pixels, `4:3` crop; linear row-packed nibbles; palette appended by default (`--no-pal-append` to omit).
## Palette selection

Auto palettes for the indexed and nibble modes (`nxi`, `sl2`, `slr`, `rad`) can be chosen with `--pal-method`:

* `legacy` (default): the original median-cut / frequency builders.
* `kmeans`: weighted k-means in OKLab on the Next colour grid (closest-colour fidelity).
* `cube`: robust RGB-box corners as fixed anchors plus k-means for the remaining colours (suited to error diffusion).
* `auto`: `kmeans` for `none`/`bayer`, `cube` for `floyd-steinberg`/`atkinson`.

The new methods draw colours from the 9-bit grid, or the 8-bit grid with `-8`, so an 8-bit file reproduces the preview exactly. `-n` is limited to 2-256 for these modes. Palettes shorter than 256 entries are padded to the full 256-entry palette the 8-bit-index formats require.

The same logic is available programmatically through one entry point, including ULANext ink/paper banks:

```python
from zxnext_gfx.palette_chooser import PaletteOptions, choose_palette

r = choose_palette(img, PaletteOptions(size=16, dither="floyd-steinberg"))          # r.palette
r = choose_palette(img, PaletteOptions(ulanext_mask=0x0F, mode="mlt"))              # r.ink_bank, r.paper_bank, r.attributes
r = choose_palette(img, PaletteOptions(ulanext_mask=0xFF, bits=8, method="pixel"))  # force a technique
```

`method="auto"` resolves from `PaletteOptions.resolve_method()`; any technique can be forced. Bank requests also return per-cell attributes (`assign=True`, the default) chosen with the same cost the banks were fitted for; use them instead of the repo's own attribute chooser. The ULANext bank selection is **not** wired into `zxnext_convert.py`; only the simple-palette `--pal-method` is.

The new methods need `numpy` (`pip install -r requirements.txt`); `legacy` does not. Run the tests with `pip install -r requirements-dev.txt && python -m pytest`.

The `auto` rules are provisional, based on benchmarks with synthetic images; see `FINDINGS.md`.

## Dithering

`-d` accepts the original four algorithms (`bayer`, `floyd-steinberg`, `atkinson`, `none`) plus a newer set, implemented in `zxnext_gfx/dithering.py`:

* two-color (threshold style): `bayer2`, `bayer4`, `bayer8`, `bayer16`, `halftone4` (clustered dot), `bluenoise` (void-and-cluster), `noise` (white noise)
* multicolor (error diffusion): `jarvis`, `stucki`, `burkes`, `sierra`, `sierra2`, `sierra-lite`, `riemersma` (Hilbert curve), and `floyd-steinberg` / `atkinson`

Aliases such as `fs`, `jjn`, `blue` also work. `--dither-engine auto` (default) keeps the original four on the original engine and sends every other name to the new one; `--dither-engine new` forces the new engine for everything (so `-d bayer` becomes the new 8x8 Bayer). The new engine mixes colours in linear light (`--dither-gamma` switches to gamma-encoded sRGB, as the original engine does) and has `--dither-strength`. `-c` is in 0-255 units; the new engine uses its own default clamp unless `-c` is changed.

Every algorithm is classed as *two-color* or *multicolor* (`zxnext_gfx/dither_names.py`). The class drives palette selection (`--pal-method auto`: k-means for two-color and no dither, cube anchors for multicolor), so a new algorithm only needs to be put in the right class. In attribute modes (scr, shc, mlt, mc, ULANext, ULAplus, SHR) every algorithm chooses between a cell's ink and paper; in palette modes the two-color algorithms plan the best pair of nearby palette colours and a mixing ratio per pixel and let the threshold pick, while the multicolor ones snap to the nearest colour and diffuse the error.
