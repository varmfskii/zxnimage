"""Dithering-aware palette selection on the ZX Next 8-bit / 9-bit colour grids.

With dithering, a palette is judged by the colours it can *mix*, not by how close
the nearest entry is to each pixel.  Three stages:

1. Anchors: farthest-point selection of gamut extremes (ignoring negligible
   colours), so highlights, shadows and saturated colours stay reachable.
2. Flattened k-means (weight_power < 1) fills the remaining slots, with anchors
   held fixed.
3. Optional swap refinement (small palettes) minimising the distance from each
   pixel colour to the closest point on any segment between two palette colours
   (the 2-colour mix a dither can produce).  All geometry comes from a
   precomputed squared-distance matrix over the grid (law of cosines), so any
   Euclidean metric from kmeans_palette.to_space works; "linear" is the physical
   mixing space.
"""

from __future__ import annotations

import numpy as np
from PIL import Image

from .kmeans_palette import (
    RGB,
    _fix_degenerate,
    grid_histogram,
    make_grid,
    to_space,
)


def _segment_d2(pa, pb, ab):
    """Squared distance from points to segment a-b, from squared distances only.

    pa = |p-a|^2, pb = |p-b|^2, ab = |a-b|^2 (broadcastable arrays).
    """
    dot = (pa + ab - pb) * 0.5  # (p-a).(b-a)
    safe = np.where(ab > 0, ab, 1.0)
    t = np.where(ab > 0, np.clip(dot / safe, 0.0, 1.0), 0.0)
    return pa - 2.0 * t * dot + t * t * ab


def _mix_cost(dp, d, centers) -> np.ndarray:
    """Per-point squared distance to the nearest 1- or 2-colour mix of `centers`."""
    k = len(centers)
    if k == 1:
        return dp[:, centers[0]].copy()
    best = np.full(dp.shape[0], np.inf)
    for i in range(k):
        for j in range(i + 1, k):
            a, b = centers[i], centers[j]
            best = np.minimum(best, _segment_d2(dp[:, a], dp[:, b], d[a, b]))
    return best


def _pick_anchors(dp, wp, present, count, min_weight_frac) -> list[int]:
    """Farthest-point gamut extremes among non-negligible present colours."""
    keep = np.flatnonzero(wp >= wp.sum() * min_weight_frac)
    if len(keep) == 0:
        keep = np.arange(len(present))
    dpp = dp[:, present]  # P x P distances between present colours
    mean_d = (wp[:, None] * dpp).sum(0) / wp.sum()  # distance to the weighted spread
    first = keep[np.argmax(mean_d[keep])]
    chosen = [first]
    dmin = dpp[:, first].copy()
    while len(chosen) < count:
        nxt = keep[np.argmax(dmin[keep])]
        if dmin[nxt] <= 0:
            break
        chosen.append(nxt)
        dmin = np.minimum(dmin, dpp[:, nxt])
    return [int(present[i]) for i in chosen]


def _lloyd_with_anchors(dp, wp, present, anchors, k, rng, iters=60) -> np.ndarray:
    centers = list(anchors)
    dmin = dp[:, centers].min(1)
    while len(centers) < k:
        p = wp * dmin
        if p.sum() <= 0:
            break
        nxt = int(present[rng.choice(len(present), p=p / p.sum())])
        centers.append(nxt)
        dmin = np.minimum(dmin, dp[:, nxt])
    centers = np.array(centers, dtype=np.int64)
    n_fixed = len(anchors)
    for _ in range(iters):
        assign = dp[:, centers].argmin(1)
        new = centers.copy()
        for c in range(n_fixed, len(centers)):
            mem = assign == c
            if mem.any():
                new[c] = (wp[mem] @ dp[mem]).argmin()
        if np.array_equal(new, centers):
            break
        centers = new
    return centers


def _refine_swaps(dp, d, wp, centers, rounds=4, chunk=128) -> np.ndarray:
    """Best-improvement slot swaps against the 2-colour-mix objective."""
    centers = centers.copy()
    g = d.shape[0]
    cur = float(wp @ _mix_cost(dp, d, centers))
    for _ in range(rounds):
        improved = False
        for s in range(len(centers)):
            others = [int(c) for i, c in enumerate(centers) if i != s]
            base = _mix_cost(dp, d, others) if len(others) >= 2 else dp[:, others[0]]
            totals = np.empty(g)
            pj = dp[:, others][:, None, :]
            for g0 in range(0, g, chunk):
                gs = slice(g0, min(g, g0 + chunk))
                pc = dp[:, gs][:, :, None]
                cj = d[gs][:, others][None, :, :]
                seg = _segment_d2(pc, pj, cj).min(2)
                totals[gs] = wp @ np.minimum(base[:, None], seg)
            best = int(totals.argmin())
            if totals[best] < cur * (1 - 1e-9) and best not in centers:
                centers[s] = best
                cur = float(totals[best])
                improved = True
        if not improved:
            break
    return centers


def dither_palette(
    image: Image.Image,
    n: int,
    bits: int = 9,
    metric: str = "linear",
    weight_power: float = 0.5,
    anchors: int | None = None,
    refine: bool = True,
    max_refine_n: int = 16,
    min_weight_frac: float = 5e-4,
    seed: int = 0,
) -> list[RGB]:
    """Return up to `n` valid Next colours chosen for dithering (sorted dark to light)."""
    grid = make_grid(bits)
    w = grid_histogram(image, grid)
    present = np.flatnonzero(w > 0)
    space = to_space(grid, metric)
    d = ((space[:, None, :] - space[None, :, :]) ** 2).sum(-1)
    dp = d[present]
    k = min(n, len(present))
    rng = np.random.default_rng(seed)

    wp = w[present] ** weight_power
    a_count = anchors if anchors is not None else min(8, max(1, k // 2))
    a_count = min(a_count, k)
    anc = _pick_anchors(dp, wp, present, a_count, min_weight_frac)
    centers = _lloyd_with_anchors(dp, wp, present, anc, k, rng)

    if refine and k <= max_refine_n and k >= 2:
        centers = _refine_swaps(dp, d, w[present], centers)

    uniq = list(dict.fromkeys(int(c) for c in centers))
    pal = [tuple(int(v) for v in grid[c]) for c in uniq]
    pal.sort(key=lambda c: c[0] * 299 + c[1] * 587 + c[2] * 114)
    return pal


def _robust_box(w: np.ndarray, grid: np.ndarray, trim: float):
    """Per-channel weighted trim quantiles of the image's grid colours: (lo, hi)."""
    tot = w.sum()
    lo, hi = [], []
    for ch in range(3):
        vals = grid[:, ch].astype(int)
        order = np.argsort(vals, kind="stable")
        cum = np.cumsum(w[order]) / tot
        lo.append(int(vals[order][min(len(order) - 1, np.searchsorted(cum, trim))]))
        hi.append(int(vals[order][min(len(order) - 1, np.searchsorted(cum, 1 - trim))]))
    return lo, hi


def cube_palette(
    image: Image.Image,
    n: int,
    bits: int = 9,
    metric: str = "oklab",
    weight_power: float = 1.0,
    trim: float = 0.005,
    snap: str = "present",
    min_weight_frac: float = 5e-4,
    seed: int = 0,
    iters: int = 60,
) -> list[RGB]:
    """Robust RGB-box corners (up to 8) as fixed anchors, k-means for the other n-8.

    trim:  fraction of pixels ignored at each end of each channel when sizing the box.
    snap:  "present" moves each corner to the nearest non-negligible image colour;
           "grid" uses the nearest valid Next colour to the corner itself (may be
           outside the image's gamut).
    """
    grid = make_grid(bits)
    w = grid_histogram(image, grid)
    present = np.flatnonzero(w > 0)
    if len(present) <= n:
        pal = [tuple(int(v) for v in grid[c]) for c in present]
        pal.sort(key=lambda c: c[0] * 299 + c[1] * 587 + c[2] * 114)
        return pal

    space = to_space(grid, metric)
    d = ((space[:, None, :] - space[None, :, :]) ** 2).sum(-1)
    dp = d[present]
    wp = w[present] ** weight_power

    lo, hi = _robust_box(w, grid, trim)
    solid = present[w[present] >= w.sum() * min_weight_frac]
    if len(solid) == 0:
        solid = present
    pool = solid if snap == "present" else np.arange(len(grid))
    g32 = grid.astype(np.int32)
    corners: list[int] = []
    for r in (lo[0], hi[0]):
        for g in (lo[1], hi[1]):
            for b in (lo[2], hi[2]):
                dist = ((g32[pool] - np.array([r, g, b])) ** 2).sum(1)
                c = int(pool[dist.argmin()])
                if c not in corners:
                    corners.append(c)

    if n <= len(corners):  # tiny palettes: farthest-first among the corners
        chosen = [corners[0]]
        while len(chosen) < n:
            dm = np.min([d[c, corners] for c in chosen], axis=0)
            chosen.append(corners[int(dm.argmax())])
        centers = np.array(chosen)
    else:
        rng = np.random.default_rng(seed)
        centers = list(corners)
        dmin = dp[:, centers].min(1)
        while len(centers) < n:
            p = wp * dmin
            if p.sum() <= 0:
                break
            nxt = int(present[rng.choice(len(present), p=p / p.sum())])
            if nxt in centers:
                dmin[np.flatnonzero(present == nxt)] = 0
                continue
            centers.append(nxt)
            dmin = np.minimum(dmin, dp[:, nxt])
        centers = np.array(centers, dtype=np.int64)
        n_fixed = len(corners)
        for _ in range(iters):
            assign = dp[:, centers].argmin(1)
            new = centers.copy()
            for c in range(n_fixed, len(centers)):
                mem = assign == c
                if not mem.any():
                    continue
                cost = wp[mem] @ dp[mem]
                cost[[int(x) for i, x in enumerate(new) if i != c]] = np.inf
                new[c] = cost.argmin()
            if np.array_equal(new, centers):
                break
            centers = new

    pal = [tuple(int(v) for v in grid[c]) for c in dict.fromkeys(int(c) for c in centers)]
    pal.sort(key=lambda c: c[0] * 299 + c[1] * 587 + c[2] * 114)
    return pal
