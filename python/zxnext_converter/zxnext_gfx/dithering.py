"""Dithering engine for the Spectrum / Next converters.

One engine, two contexts:

  palette   every pixel picks one colour from a palette        (nxi, sl2, slr, rad, ...)
  pairs     every pixel picks ink or paper of its own cell     (scr, shc, mlt, mc, ULANext, ULAplus, shr)

Algorithms (DitherOptions.algorithm):

  none                           nearest colour / nearest of the two
  ordered   bayer2 bayer4 bayer8 bayer16 (bayer = bayer8), halftone4 (clustered dot),
            bluenoise (void-and-cluster, 64x64), noise (white noise)
  diffusion floyd-steinberg (fs), jarvis (jjn), stucki, burkes, sierra, sierra2,
            sierra-lite, atkinson, riemersma (Hilbert-curve error queue)

All maths happens in linear light by default (`linear=True`): the ratio between two colours
is then physically right, instead of making shadows too bright.

Ordered dithers in the palette context are positional: for every distinct source colour the
best pair of nearby palette colours and a mixing ratio t is planned (distance to the segment
plus beta * t(1-t)|a-b|^2 as a noise penalty), and the threshold matrix decides per pixel
between the two.  In the pair context the pair is simply the cell's ink and paper.

Results are returned as arrays: palette indices (H, W) or an ink mask (H, W); `render_*`
helpers produce the preview image.
"""

from __future__ import annotations

from dataclasses import dataclass
from functools import lru_cache

import numpy as np
from PIL import Image

from .dither_names import ALGORITHMS, DIFFUSION, ORDERED, canonical, classify

RGB = tuple[int, int, int]

# --------------------------------------------------------------------------- algorithms ---

KERNELS: dict[str, tuple[float, tuple[tuple[int, int, float], ...]]] = {
    # name: (divisor, ((dx, dy, weight), ...))   dx is "forward" in the scan direction
    "floyd-steinberg": (16, ((1, 0, 7), (-1, 1, 3), (0, 1, 5), (1, 1, 1))),
    "jarvis": (48, ((1, 0, 7), (2, 0, 5), (-2, 1, 3), (-1, 1, 5), (0, 1, 7), (1, 1, 5), (2, 1, 3),
                    (-2, 2, 1), (-1, 2, 3), (0, 2, 5), (1, 2, 3), (2, 2, 1))),
    "stucki": (42, ((1, 0, 8), (2, 0, 4), (-2, 1, 2), (-1, 1, 4), (0, 1, 8), (1, 1, 4), (2, 1, 2),
                    (-2, 2, 1), (-1, 2, 2), (0, 2, 4), (1, 2, 2), (2, 2, 1))),
    "burkes": (32, ((1, 0, 8), (2, 0, 4), (-2, 1, 2), (-1, 1, 4), (0, 1, 8), (1, 1, 4), (2, 1, 2))),
    "sierra": (32, ((1, 0, 5), (2, 0, 3), (-2, 1, 2), (-1, 1, 4), (0, 1, 5), (1, 1, 4), (2, 1, 2),
                    (-1, 2, 2), (0, 2, 3), (1, 2, 2))),
    "sierra2": (16, ((1, 0, 4), (2, 0, 3), (-2, 1, 1), (-1, 1, 2), (0, 1, 3), (1, 1, 2), (2, 1, 1))),
    "sierra-lite": (4, ((1, 0, 2), (-1, 1, 1), (0, 1, 1))),
    "atkinson": (8, ((1, 0, 1), (2, 0, 1), (-1, 1, 1), (0, 1, 1), (1, 1, 1), (0, 2, 1))),
}
@dataclass(frozen=True)
class DitherOptions:
    algorithm: str = "floyd-steinberg"
    linear: bool = True              # mix in linear light (False = gamma-encoded sRGB, as the old code did)
    serpentine: bool = True          # error diffusion: alternate scan direction
    strength: float = 1.0            # diffusion: fraction of error propagated; ordered: threshold amplitude
    error_clamp: float = 0.3         # diffusion: max |accumulated error| per channel, in 0..1 units of the mixing space
    pair_beta: float = 0.25          # palette+ordered: weight of the dither-noise penalty when planning pairs
    pair_candidates: int = 12        # palette+ordered: nearest palette colours considered per source colour
    seed: int = 0                    # noise / blue noise

    def __post_init__(self) -> None:
        algo = canonical(self.algorithm)
        algo = "bayer8" if algo == "bayer" else algo          # plain "bayer" is the 8x8 matrix
        object.__setattr__(self, "algorithm", algo)
        if not 0.0 <= self.strength <= 2.0:
            raise ValueError("strength must be within 0..2")
        if self.error_clamp <= 0 or self.pair_beta < 0 or self.pair_candidates < 2:
            raise ValueError("invalid error_clamp / pair_beta / pair_candidates")

    @property
    def family(self) -> str:
        if self.algorithm == "none":
            return "none"
        return "ordered" if self.algorithm in ORDERED else "diffusion"

    @property
    def kind(self) -> str:
        """'none', 'two-color' (threshold style) or 'multicolor' (error diffusion)."""
        return classify(self.algorithm)


# ------------------------------------------------------------------------ colour spaces ---

_SRGB_LIN = np.array([(v / 255 / 12.92) if v / 255 <= 0.04045 else (((v / 255) + 0.055) / 1.055) ** 2.4 for v in range(256)])


def _to_space(rgb: np.ndarray, linear: bool) -> np.ndarray:
    """uint8 (..., 3) -> float mixing-space values in 0..1."""
    arr = np.asarray(rgb, dtype=np.uint8)
    return _SRGB_LIN[arr] if linear else arr.astype(np.float64) / 255.0


# -------------------------------------------------------------------- threshold matrices ---


def bayer_matrix(n: int) -> np.ndarray:
    """n x n Bayer ranks 0..n*n-1 (n a power of two)."""
    if n < 1 or n & (n - 1):
        raise ValueError("Bayer size must be a power of two")
    m = np.zeros((1, 1), dtype=np.int64)
    while m.shape[0] < n:
        m = np.block([[4 * m, 4 * m + 2], [4 * m + 3, 4 * m + 1]])
    return m


HALFTONE4 = np.array([[12, 5, 6, 13], [4, 0, 1, 7], [11, 3, 2, 8], [15, 10, 9, 14]], dtype=np.int64)


@lru_cache(maxsize=4)
def blue_noise_ranks(n: int = 64, sigma: float = 1.5, seed: int = 0) -> np.ndarray:
    """Void-and-cluster blue noise: an n x n permutation of 0..n*n-1 (tiles seamlessly)."""
    rng = np.random.default_rng(seed)
    idx = np.arange(n)
    dist = np.minimum(idx, n - idx)
    g = np.exp(-(dist ** 2) / (2 * sigma ** 2))
    kernel = np.outer(g, g)

    def shifted(flat: int) -> np.ndarray:
        return np.roll(kernel, (flat // n, flat % n), axis=(0, 1)).ravel()

    total = n * n
    pattern = np.zeros(total, dtype=bool)
    k = max(1, total // 10)
    pattern[rng.choice(total, k, replace=False)] = True
    energy = np.zeros(total)
    for p in np.flatnonzero(pattern):
        energy += shifted(p)
    # relax the initial pattern until the tightest cluster and the largest void coincide
    for _ in range(total):
        tight = int(np.argmax(np.where(pattern, energy, -np.inf)))
        pattern[tight] = False
        energy -= shifted(tight)
        void = int(np.argmin(np.where(pattern, np.inf, energy)))
        pattern[void] = True
        energy += shifted(void)
        if void == tight:
            break
    ranks = np.zeros(total, dtype=np.int64)
    base, base_energy = pattern.copy(), energy.copy()
    # phase 1: peel ones from the tightest cluster, highest rank first
    work, e = base.copy(), base_energy.copy()
    for r in range(k - 1, -1, -1):
        tight = int(np.argmax(np.where(work, e, -np.inf)))
        work[tight] = False
        e -= shifted(tight)
        ranks[tight] = r
    # phases 2 and 3: add ones at the largest void (same rule on both sides of 50% density)
    work, e = base.copy(), base_energy.copy()
    for r in range(k, total):
        void = int(np.argmin(np.where(work, np.inf, e)))
        work[void] = True
        e += shifted(void)
        ranks[void] = r
    return ranks.reshape(n, n)


def threshold_map(algorithm: str, shape: tuple[int, int], seed: int = 0, strength: float = 1.0) -> np.ndarray:
    """Per-pixel thresholds in (0, 1) for an ordered algorithm, tiled over (H, W)."""
    h, w = shape
    if algorithm == "noise":
        thr = np.random.default_rng(seed).random((h, w))
    else:
        if algorithm == "halftone4":
            ranks = HALFTONE4
        elif algorithm == "bluenoise":
            ranks = blue_noise_ranks(64, 1.5, seed)
        else:
            ranks = bayer_matrix(int(algorithm[5:]))
        n = ranks.size
        tile = (ranks + 0.5) / n
        thr = np.tile(tile, (h // tile.shape[0] + 1, w // tile.shape[1] + 1))[:h, :w]
    return 0.5 + strength * (thr - 0.5)


# ------------------------------------------------------------------- palette planning ---


def _dedupe_palette(palette: np.ndarray):
    uniq, first = np.unique(palette, axis=0, return_index=True)
    order = np.argsort(first)
    return uniq[order], first[order]


def _plan_pairs(colors: np.ndarray, pal: np.ndarray, k: int, beta: float):
    """For each colour (M, 3): best pair (ia, ib) of palette rows and ratio t toward ib."""
    m, n = len(colors), len(pal)
    k = min(k, n)
    ia = np.zeros(m, dtype=np.int64); ib = np.zeros(m, dtype=np.int64); tt = np.zeros(m)
    ii, jj = np.triu_indices(k, 1)
    for s in range(0, m, 2048):
        v = colors[s : s + 2048]
        d = ((v[:, None, :] - pal[None]) ** 2).sum(-1)
        nn = np.argpartition(d, k - 1, axis=1)[:, :k] if k < n else np.tile(np.arange(n), (len(v), 1))
        nn = np.take_along_axis(nn, np.argsort(np.take_along_axis(d, nn, 1), axis=1), 1)   # nearest first
        single_idx = nn[:, 0]
        best_cost = np.take_along_axis(d, nn[:, :1], 1)[:, 0]
        best_a, best_b, best_t = single_idx.copy(), single_idx.copy(), np.zeros(len(v))
        if k >= 2:
            c = pal[nn]                                     # (m, k, 3)
            a, b = c[:, ii, :], c[:, jj, :]
            ab = b - a
            ab2 = (ab ** 2).sum(-1)
            va = v[:, None, :] - a
            t = np.clip((va * ab).sum(-1) / np.where(ab2 > 0, ab2, 1.0), 0.0, 1.0)
            resid = ((va - t[..., None] * ab) ** 2).sum(-1)
            cost = resid + beta * t * (1 - t) * ab2
            j = cost.argmin(1)
            rows = np.arange(len(v))
            better = cost[rows, j] < best_cost
            best_a = np.where(better, nn[rows, ii[j]], best_a)
            best_b = np.where(better, nn[rows, jj[j]], best_b)
            best_t = np.where(better, t[rows, j], best_t)
        ia[s : s + 2048], ib[s : s + 2048], tt[s : s + 2048] = best_a, best_b, best_t
    return ia, ib, tt


# ----------------------------------------------------------------------------- results ---


@dataclass
class PaletteDither:
    indices: np.ndarray     # (H, W) uint8/int palette indices (into the palette as given)
    image: Image.Image


@dataclass
class PairDither:
    ink_mask: np.ndarray    # (H, W) bool, True where the pixel takes the cell's ink
    image: Image.Image


# --------------------------------------------------------------------- diffusion engine ---


def _kernel_arrays(name: str, strength: float):
    div, taps = KERNELS[name]
    fwd = np.zeros((3, 5))
    for dx, dy, w in taps:
        fwd[dy, 2 + dx] = w / div * strength
    return fwd, fwd[:, ::-1].copy()


def _hilbert_order(w: int, h: int) -> list[tuple[int, int]]:
    side = 1
    while side < max(w, h):
        side *= 2
    path = []
    for d in range(side * side):
        x = y = 0
        t, s = d, 1
        while s < side:
            rx = 1 & (t // 2)
            ry = 1 & (t ^ rx)
            if ry == 0:
                if rx == 1:
                    x, y = s - 1 - x, s - 1 - y
                x, y = y, x
            x += s * rx
            y += s * ry
            t //= 4
            s *= 2
        if x < w and y < h:
            path.append((x, y))
    return path


def _diffuse(src: np.ndarray, choose, opts: DitherOptions):
    """Run an error-diffusion algorithm; `choose(y, x, v) -> (chosen_vec, token)`."""
    h, w, _ = src.shape
    clamp = opts.error_clamp
    tokens = [[None] * w for _ in range(h)]
    if opts.algorithm == "riemersma":
        q = 16
        weights = np.exp(np.linspace(0.0, np.log(1.0 / 16.0), q))
        weights = weights / weights.sum() * opts.strength
        hist = np.zeros((q, 3))
        for x, y in _hilbert_order(w, h):
            s = src[y, x]
            v = np.clip(s + weights @ hist, s - clamp, s + clamp)
            chosen, tok = choose(y, x, v)
            tokens[y][x] = tok
            hist = np.roll(hist, 1, axis=0)
            hist[0] = v - chosen
        return tokens
    fwd, bwd = _kernel_arrays(opts.algorithm, opts.strength)
    buf = np.zeros((h + 2, w + 4, 3))
    buf[:h, 2 : w + 2] = src
    for y in range(h):
        right = (y % 2 == 0) or not opts.serpentine
        kern = (fwd if right else bwd)[:, :, None]
        xs = range(w) if right else range(w - 1, -1, -1)
        for x in xs:
            s = src[y, x]
            v = np.clip(buf[y, x + 2], s - clamp, s + clamp)
            chosen, tok = choose(y, x, v)
            tokens[y][x] = tok
            buf[y : y + 3, x : x + 5] += kern * (v - chosen)
    return tokens


# ----------------------------------------------------------------------- public: palette ---


def dither_palette(image: Image.Image, palette: list[RGB], options: DitherOptions | None = None) -> PaletteDither:
    """Dither `image` to `palette`; returns indices into `palette` and the preview image."""
    opts = options or DitherOptions()
    if not palette:
        raise ValueError("palette cannot be empty")
    src8 = np.asarray(image.convert("RGB"), dtype=np.uint8)
    h, w, _ = src8.shape
    pal8 = np.array(palette, dtype=np.uint8)
    uniq8, first = _dedupe_palette(pal8)
    pal = _to_space(uniq8, opts.linear)
    src = _to_space(src8, opts.linear)

    if opts.family == "none":
        d = ((src.reshape(-1, 1, 3) - pal[None]) ** 2).sum(-1)
        idx = first[d.argmin(1)].reshape(h, w)
    elif opts.family == "ordered":
        flat8, inv = np.unique(src8.reshape(-1, 3), axis=0, return_inverse=True)
        ia, ib, t = _plan_pairs(_to_space(flat8, opts.linear), pal, opts.pair_candidates, opts.pair_beta)
        thr = threshold_map(opts.algorithm, (h, w), opts.seed, opts.strength).ravel()
        inv = inv.reshape(-1)
        pick_b = t[inv] > thr
        idx = first[np.where(pick_b, ib[inv], ia[inv])].reshape(h, w)
    else:
        p2 = (pal ** 2).sum(1)

        def choose(y, x, v):
            i = int((p2 - 2.0 * (pal @ v)).argmin())
            return pal[i], i

        toks = _diffuse(src, choose, opts)
        idx = first[np.array(toks, dtype=np.int64)]
    out = pal8[idx]
    return PaletteDither(indices=idx.astype(np.uint8 if len(palette) <= 256 else np.int64), image=Image.fromarray(out))


# ------------------------------------------------------------------------- public: pairs ---


def dither_pairs(image: Image.Image, ink: np.ndarray, paper: np.ndarray, options: DitherOptions | None = None) -> PairDither:
    """Dither between per-pixel ink and paper colours ((H, W, 3) uint8 arrays)."""
    opts = options or DitherOptions()
    src8 = np.asarray(image.convert("RGB"), dtype=np.uint8)
    h, w, _ = src8.shape
    ink8, paper8 = np.asarray(ink, dtype=np.uint8), np.asarray(paper, dtype=np.uint8)
    if ink8.shape != src8.shape or paper8.shape != src8.shape:
        raise ValueError("ink and paper must be (H, W, 3) arrays matching the image")
    src, ci, cp = (_to_space(a, opts.linear) for a in (src8, ink8, paper8))
    axis = ci - cp
    denom = (axis ** 2).sum(-1)

    if opts.family in ("none", "ordered"):
        t = np.where(denom > 0, ((src - cp) * axis).sum(-1) / np.where(denom > 0, denom, 1.0), 0.0)
        thr = 0.5 if opts.family == "none" else threshold_map(opts.algorithm, (h, w), opts.seed, opts.strength)
        mask = np.clip(t, 0.0, 1.0) > thr
    else:
        def choose(y, x, v):
            a = ci[y, x]
            b = cp[y, x]
            if ((v - a) ** 2).sum() < ((v - b) ** 2).sum():
                return a, True
            return b, False

        mask = np.array(_diffuse(src, choose, opts), dtype=bool)
    mask &= denom > 0
    out = np.where(mask[..., None], ink8, paper8)
    return PairDither(ink_mask=mask, image=Image.fromarray(out))


# ------------------------------------------------------------- drop-in adapters (legacy shapes) ---
# These return exactly what the original functions in dither.py return, so the converter's
# packing code does not change.


def dither_indexed_8bit(image: Image.Image, palette: list[RGB], options: DitherOptions | None = None):
    """-> (preview image, row-major palette-index bytes)."""
    r = dither_palette(image, palette, options)
    return r.image, r.indices.astype(np.uint8).tobytes()


def dither_nibble_packed(image: Image.Image, palette: list[RGB], options: DitherOptions | None = None):
    """-> (preview image, row-packed nibble bytes, nibble_grid[y][x])."""
    width, _ = image.size
    if width % 2:
        raise ValueError(f"Nibble-packed mode requires even width, got {width}")
    r = dither_palette(image, palette[:16], options)
    idx = r.indices.astype(np.uint8)
    packed = ((idx[:, 0::2] & 0x0F) << 4) | (idx[:, 1::2] & 0x0F)
    return r.image, packed.astype(np.uint8).tobytes(), idx.astype(int).tolist()


def dither_shr_two_color(image: Image.Image, c_paper: RGB, c_ink: RGB, options: DitherOptions | None = None):
    """-> (preview image 512x192, linear bit-packed bitmap, MSB = leftmost pixel)."""
    w, h = 512, 192
    ink = np.broadcast_to(np.array(c_ink, dtype=np.uint8), (h, w, 3))
    paper = np.broadcast_to(np.array(c_paper, dtype=np.uint8), (h, w, 3))
    r = dither_pairs(image, ink, paper, options)
    return r.image, np.packbits(r.ink_mask, axis=1).tobytes()


def dither_attribute_cells(image: Image.Image, attr_scanlines, ulanext_enabled, ulaplus_enabled, mask, palette_16,
                           ulaplus_palette_64, ink_bank, paper_bank, options: DitherOptions | None = None):
    """-> (preview image, bitmaps[cell_row][cell_col] = 8 bytes, one per scanline)."""
    from .dither import decode_attribute_colors

    h, w = 192, 256
    ink = np.zeros((h, w, 3), dtype=np.uint8)
    paper = np.zeros((h, w, 3), dtype=np.uint8)
    for y in range(h):
        row = attr_scanlines[y]
        for bx in range(32):
            ci, cp = decode_attribute_colors(row[bx], ulanext_enabled, ulaplus_enabled, mask, palette_16,
                                             ulaplus_palette_64, ink_bank, paper_bank)
            ink[y, bx * 8 : bx * 8 + 8] = ci
            paper[y, bx * 8 : bx * 8 + 8] = cp
    r = dither_pairs(image, ink, paper, options)
    packed = np.packbits(r.ink_mask, axis=1)                    # (192, 32): one byte per scanline per cell
    grid = [[bytes(packed[by * 8 : by * 8 + 8, bx]) for bx in range(32)] for by in range(24)]
    return r.image, grid
