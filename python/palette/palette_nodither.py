"""Weighted k-means palette selection on the ZX Next 8-bit / 9-bit colour grids.

The valid colour sets are tiny (512 for 9-bit RRRGGGBBB, 256 for 8-bit RRRGGGBB),
so the image is reduced to a weighted histogram over grid colours and clustered
exactly.  Cluster centres are always valid grid colours: the update step picks,
for each cluster, the grid colour with the lowest weighted cost (a restricted
medoid over the whole grid) instead of snapping a real-valued centroid afterwards.

metric: "rgb"    squared distance on sRGB values (matches plain nearest-colour)
        "linear" squared distance in linear light
        "oklab"  squared distance in OKLab (perceptual)
bits:   9 or 8 (8-bit blue LSB follows the MSB, as in color.next_8bit_byte_to_rgb)
weight_power: 1.0 = pixel counts (nearest-colour use); ~0.5 or lower flattens the
        histogram so rare colours keep entries (dithering use).
"""

from __future__ import annotations

import numpy as np
from PIL import Image

RGB = tuple[int, int, int]


def make_grid(bits: int) -> np.ndarray:
    """All valid Next colours as an (N, 3) uint8 array: 512 for 9-bit, 256 for 8-bit."""
    lv = [(v * 255 + 3) // 7 for v in range(8)]
    if bits == 9:
        return np.array(
            [(lv[r], lv[g], lv[b]) for r in range(8) for g in range(8) for b in range(8)],
            dtype=np.uint8,
        )
    if bits == 8:
        blue = [lv[(b2 << 1) | (b2 >> 1)] for b2 in range(4)]
        return np.array(
            [(lv[r], lv[g], blue[b]) for r in range(8) for g in range(8) for b in range(4)],
            dtype=np.uint8,
        )
    raise ValueError(f"bits must be 8 or 9, got {bits}")


def _to_linear(c: np.ndarray) -> np.ndarray:
    c = c / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def to_space(rgb: np.ndarray, metric: str) -> np.ndarray:
    """Convert (..., 3) uint8 sRGB to the coordinates of the chosen metric."""
    x = rgb.astype(np.float64)
    if metric == "rgb":
        return x / 255.0
    lin = _to_linear(x)
    if metric == "linear":
        return lin
    if metric != "oklab":
        raise ValueError(f"unknown metric {metric!r}")
    r, g, b = lin[..., 0], lin[..., 1], lin[..., 2]
    l = np.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b)
    m = np.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b)
    s = np.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b)
    return np.stack(
        [
            0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s,
        ],
        axis=-1,
    )


def grid_histogram(image: Image.Image, grid: np.ndarray) -> np.ndarray:
    """Pixel counts per grid colour (each pixel goes to its nearest grid colour in sRGB)."""
    px = np.asarray(image.convert("RGB")).reshape(-1, 3)
    uniq, cnt = np.unique(px, axis=0, return_counts=True)
    g = grid.astype(np.int32)
    idx = np.empty(len(uniq), dtype=np.int32)
    for i in range(0, len(uniq), 4096):
        chunk = uniq[i : i + 4096].astype(np.int32)
        idx[i : i + 4096] = ((chunk[:, None, :] - g[None, :, :]) ** 2).sum(-1).argmin(1)
    return np.bincount(idx, weights=cnt, minlength=len(grid)).astype(np.float64)


def _kpp_init(dp: np.ndarray, present: np.ndarray, wp: np.ndarray, k: int, rng) -> np.ndarray:
    """Weighted k-means++ seeding; returns grid indices."""
    first = rng.choice(len(present), p=wp / wp.sum())
    centers = [present[first]]
    dmin = dp[:, centers[0]].copy()
    for _ in range(1, k):
        p = wp * dmin
        if p.sum() <= 0:
            break
        nxt = present[rng.choice(len(present), p=p / p.sum())]
        centers.append(nxt)
        dmin = np.minimum(dmin, dp[:, nxt])
    return np.array(centers, dtype=np.int64)


def _fix_degenerate(centers, assign, dp, wp, present, k) -> np.ndarray:
    """Re-seed duplicate or empty clusters at the worst-served present colours."""
    centers = centers.copy()
    used = set()
    bad = []
    for i, c in enumerate(centers):
        if c in used or not np.any(assign == i):
            bad.append(i)
        else:
            used.add(int(c))
    if not bad:
        return centers
    err = wp * dp[:, centers].min(1)
    for i in bad:
        for j in np.argsort(-err):
            cand = int(present[j])
            if cand not in used:
                centers[i] = cand
                used.add(cand)
                err[j] = 0.0
                break
    return centers


def kmeans_palette(
    image: Image.Image,
    n: int,
    bits: int = 9,
    metric: str = "oklab",
    weight_power: float = 1.0,
    restarts: int = 6,
    iters: int = 60,
    seed: int = 0,
) -> list[RGB]:
    """Return up to `n` valid Next colours (sorted dark to light) minimising weighted error."""
    grid = make_grid(bits)
    w = grid_histogram(image, grid)
    present = np.flatnonzero(w > 0)
    wp = w[present] ** weight_power
    space = to_space(grid, metric)
    d = ((space[:, None, :] - space[None, :, :]) ** 2).sum(-1)  # G x G
    dp = d[present]  # P x G

    k = min(n, len(present))
    rng = np.random.default_rng(seed)
    best_cost, best_centers = np.inf, None

    for _ in range(restarts):
        centers = _kpp_init(dp, present, wp, k, rng)
        if len(centers) < k:
            centers = np.concatenate([centers, present[: k - len(centers)]])
        for _ in range(iters):
            assign = dp[:, centers].argmin(1)
            centers = _fix_degenerate(centers, assign, dp, wp, present, k)
            assign = dp[:, centers].argmin(1)
            new = centers.copy()
            for c in range(k):
                mem = assign == c
                if mem.any():
                    new[c] = (wp[mem] @ dp[mem]).argmin()
            if np.array_equal(new, centers):
                break
            centers = new
        cost = float((wp * dp[:, centers].min(1)).sum())
        if cost < best_cost:
            best_cost, best_centers = cost, centers.copy()

    pal = [tuple(int(v) for v in grid[c]) for c in dict.fromkeys(best_centers.tolist())]
    pal.sort(key=lambda c: c[0] * 299 + c[1] * 587 + c[2] * 114)
    return pal


def mean_error(image: Image.Image, palette: list[RGB], metric: str) -> float:
    """Mean per-pixel squared error of plain nearest-colour mapping, in `metric` space."""
    px = np.asarray(image.convert("RGB")).reshape(-1, 3)
    uniq, inv, cnt = np.unique(px, axis=0, return_inverse=True, return_counts=True)
    su = to_space(uniq, metric)
    sp = to_space(np.array(palette, dtype=np.uint8), metric)
    dist = ((su[:, None, :] - sp[None, :, :]) ** 2).sum(-1).min(1)
    return float((dist * cnt).sum() / cnt.sum())
