# Palette selection: findings, caveats and open items

Everything below comes from experiments on **synthetic test images** (gradients, flat shapes, noise; three or four
images per experiment), a blurred-error stand-in for perceptual quality, and the converter's own dither code at the time.
Treat the tables as provisional and rerun them on real images before relying on them. Error ratios are geometric means
relative to the original ("legacy") method; lower is better.

## Simple palettes (indexed / nibble modes), through the converter's own dithers

| dither | N=16 k-means | N=16 cube | N=256 |
|---|---|---|---|
| none | 0.70 | 1.02 | within about +/-10% of legacy (noise level) |
| bayer | 0.67 | 0.93 | same |
| floyd-steinberg | 1.12 | 0.91 | same |
| atkinson | 0.87 | 0.90 | same |

* The converter's Bayer adds a fixed bias to all three channels and snaps to the nearest colour, so it cannot mix widely
  spaced colours: dense k-means palettes win there. A linear-light error diffusion in an experiment favoured gamut-anchored
  palettes much more strongly. Palette choice and dither algorithm must be matched; retest if the dithers change.
* 8-bit grid with 256 colours is the whole grid (`method="grid"`).
* Plain frequency ranking was clearly the worst choice for small palettes.

## ULANext ink/paper banks

* Every tier has 256 attribute values, so the banks always define a product set of 256 (ink, paper) pairs.
* Three bank-selection methods were close: pixel-level alternating solver 0.57, independent k-means banks 0.62,
  cell-pair-space fit 0.60 (vs legacy, Bayer pair dither, over 36 cases). Per-case winners flip constantly; best of the
  three by rendered error was 0.53. Differences under about 20% per case are inside optimiser noise.
* The banks are nearly independent: at balanced tiers about 94% of bank slots hold distinct colours, forcing them
  disjoint costs nothing (1.01x), and one tied bank at 16/16 was 1.18-1.67x worse.
* **Matched assignment matters as much as the banks.** The repo's attribute chooser scores by distance to the ink-paper
  segment and ignores dither noise (and is the wrong target with no dither). Assigning attributes with the cost the banks
  were fitted for (`assign_attributes`) lowered error in 23 of 24 dithered cases (S-CIEL-like 0.72, 0.50 at a tighter blur)
  and gave 0.48x with legacy banks and no dither. New banks + matched assignment vs the original pipeline: 0.40x dithered,
  0.32x undithered. Bank-vs-bank rankings above were measured with the repo chooser and may shift under matched
  assignment; only tier $FF was re-compared that way.
* **Tier $FF (256 inks / 1 paper):** the paper colour matters a lot (rendered error varied 1.2-6x across paper candidates).
  Trying all 256 papers costs 1-11 s; a cheap ranking is not a reliable shortlist (best paper ranked 86th once). The cost-optimal
  paper was not always render-optimal, and reranking a shortlist by rendered error looked better but mostly did not survive
  held-out blur widths (selection overfit).
* `dither="none"`: solvers work; banks solved for dithering vs for no dither render the same (0.992x).

## Dithering engine (`zxnext_gfx/dithering.py`)

Added, verified, **not benchmarked for quality**: no systematic comparison against the original dithers was run.

* Verified: every algorithm runs in both contexts (palette / ink-paper pair), uses only candidate colours, is deterministic,
  and tracks tone (a flat 50% grey comes out about half white, in linear and in gamma space); the Bayer, halftone and
  blue-noise matrices are permutations (blue noise has far less low-frequency power than white noise); the adapters
  reproduce the original engine's bytes with no dithering (differences are exact ties only: 3 of 49,152 pixels,
  7 of 768 cells); CLI output for new algorithms decodes exactly to its preview in scr, shc, mlt, mc, nxi, rad and sl2.
* A one-off visual check at 16 colours looked sensible; the legacy engine and the new one look different, not obviously
  better or worse.
* **Open:** the classification rule "two-color -> k-means palette" was derived with the original Bayer, which can only mix
  nearby colours. The new positional Bayer can bridge distant colours, so cube-anchored palettes may suit it better, like the
  diffusion algorithms. In the visual check the k-means palettes lost the white outline. Untested.
* Open: error-diffusion speckle in flat areas (clamp default 0.3 in linear light was chosen without tuning); real images.

## Open items and known limits

* **Thin bright features** (e.g. a 1-px white outline) can lose their colour because banks are area-weighted. Flattening
  the weights was erratic; a minimum share for the minority colour in two-colour cells (`bank_min_share`) helped one case and
  hurt two. Seed-to-seed variation was as large as either effect. No robust fix found; multi-start with a worst-case-aware
  selection is an untested idea. Both knobs are experimental and off by default.
* Not tested: ULAplus palettes (same machinery, four small product sets), 4/64 and 64/4 tiers, real photographs, 8-bit
  grids for banks outside $FF, human viewing.
* ULANext bank selection is available from `choose_palette` but not wired into the CLI.

## Issues found in the original converter during review and NOT fixed here

* SHR preview is doubled horizontally (1024x192); a 512x192 image meant for 4:3 should be 512x384.
* SHR colour solver searches free paper/ink/bright combinations; the hardware selects from a fixed set of pairs by a 3-bit
  value, and `-u` appends a ULANext block FORMAT.md does not define for SHR.
* 8-bit `.pal` detection: a 256-byte file is read as 128 nine-bit entries (9-bit files have only 0/1 in the second byte).
* `-P` and `-s` use `nargs="?"` and swallow the input file when placed before it.
* `--help` calls `mc` "cell-interleaved"; the code and FORMAT.md say linear raster.
* With the `legacy` method, `-8` encodes a palette that was dithered against its 9-bit version (about 160 of 256 entries
  stay distinct), so the file differs from the preview. The new methods avoid this.
* The original dither engine still runs in gamma space: ratios between two colours come out too bright in shadows (grey 40
  rendered as about 98 in an experiment; computing the mix in linear light fixed it). The new engine mixes in linear light and is
  used automatically for the new algorithm names, or for everything with `--dither-engine new`. The original engine is unchanged.
* `io.py` shadows the stdlib module name.
* Pure-Python solvers/loops are slow in the heaviest paths (`shr -u` about 26 s on a simple image).
