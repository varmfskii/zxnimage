# ZX Spectrum / TS2068 / ZX Spectrum Next Screen Converter

Convert images into classic Spectrum, TS2068, and ZX Spectrum Next raw screen dumps using a shared `zxnext_gfx` library, a comprehensive CLI (`zxnext_convert.py`), and mode-specific front ends.

Note: This code has been created with the aid of AI

## Project Structure

* `zxnext_gfx/`: Reusable conversion library (`color.py`, `palettes.py`, `attrs.py`, `dither.py`, `pack.py`, `io.py`).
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