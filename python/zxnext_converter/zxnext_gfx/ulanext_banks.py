"""ULANext ink/paper bank selection by alternating optimisation.

Every ULANext tier has 256 attribute values, so the ink bank I (2^k colours) and
paper bank P (2^(8-k) colours) always define a product set of 256 (ink, paper)
pairs.  Colours live on the Next colour grid (512 for 9-bit), and the image is
reduced to a per-cell histogram over the colours actually present, so cell costs
for all 256 pairs are one matrix product:

    cost[cell, pair] = sum_g H[cell, g] * S[g, pair]

with S[g, (i, p)] the distance from colour g to the ink-paper segment (what a
two-colour dither can mix), plus an optional beta * t(1-t)|i-p|^2 term for the
visible dither noise of far-apart pairs.  Optimisation alternates:

  assign:  each cell takes its cheapest of the 256 pairs
  update:  each ink (paper) slot moves to the colour that minimises the cost of
           the cells assigned to it, given the other bank

Both steps never increase the total cost.  8x8 cells ("scr") and 8x1 cells
("shc"/"mlt"/"mc") only differ in how the histogram is built.
"""

from __future__ import annotations

import math

import numpy as np
from PIL import Image

from .kmeans_palette import make_grid, to_space

RGB = tuple[int, int, int]

TIERS = {0x01: (2, 128), 0x03: (4, 64), 0x07: (8, 32), 0x0F: (16, 16),
         0x1F: (32, 8), 0x3F: (64, 4), 0x7F: (128, 2), 0xFF: (256, 1)}


def _mix(pa, pb, ab, beta: float, dither: bool):
    """Cost of colour point vs the pair (a, b) from squared distances only."""
    if not dither:
        return np.minimum(pa, pb)
    dot = (pa + ab - pb) * 0.5
    safe = np.where(ab > 0, ab, 1.0)
    t = np.where(ab > 0, np.clip(dot / safe, 0.0, 1.0), 0.0)
    d2 = pa - 2.0 * t * dot + t * t * ab
    if beta:
        d2 = d2 + beta * t * (1.0 - t) * ab
    return d2


def _grid_index_image(image: Image.Image, grid: np.ndarray) -> np.ndarray:
    px = np.asarray(image.convert("RGB"))
    h, w, _ = px.shape
    uniq, inv = np.unique(px.reshape(-1, 3), axis=0, return_inverse=True)
    g = grid.astype(np.int32)
    idx = np.empty(len(uniq), dtype=np.int32)
    for i in range(0, len(uniq), 4096):
        chunk = uniq[i : i + 4096].astype(np.int32)
        idx[i : i + 4096] = ((chunk[:, None, :] - g[None]) ** 2).sum(-1).argmin(1)
    return idx[inv.reshape(-1)].reshape(h, w)


def _cell_histograms(gidx: np.ndarray, mode: str, n_colors: int) -> np.ndarray:
    h, w = gidx.shape
    y, x = np.mgrid[0:h, 0:w]
    if mode == "scr":
        cell, ncell = (y // 8) * 32 + x // 8, 24 * 32
    else:  # shc / mlt / mc: 8x1 cells
        cell, ncell = y * 32 + x // 8, 192 * 32
    flat = (cell * n_colors + gidx).ravel()
    return np.bincount(flat, minlength=ncell * n_colors).reshape(ncell, n_colors).astype(np.float32)


def _kmeans_idx(d, w, k, rng, allowed, iters=30, init_centers=None) -> np.ndarray:
    """Weighted k-means over colour indices; centres are always colour indices."""
    g = len(w)
    k = min(k, int(allowed.sum()), g)
    pool = np.flatnonzero(allowed)
    wsum = float(w[pool].sum())
    prob = w[pool] / wsum if wsum > 0 else np.full(len(pool), 1.0 / len(pool))
    if init_centers is not None and len(init_centers):
        centers = list(dict.fromkeys(int(c) for c in init_centers[:k]))
        dmin = d[:, centers].min(1)
    else:
        centers = [int(rng.choice(pool, p=prob))]
        dmin = d[:, centers[0]].copy()
    while len(centers) < k:
        p = w * dmin * allowed
        if p.sum() <= 0:
            break
        nxt = int(rng.choice(g, p=p / p.sum()))
        if nxt in centers:
            dmin[nxt] = 0
            continue
        centers.append(nxt)
        dmin = np.minimum(dmin, d[:, nxt])
    centers = np.array(centers)
    for _ in range(iters):
        assign = d[:, centers].argmin(1)
        new = centers.copy()
        for c in range(len(centers)):
            mem = (assign == c) & (w > 0)
            if mem.any():
                cost = (w[mem] @ d[mem]).astype(np.float64)
                cost[~allowed] = np.inf
                new[c] = int(cost.argmin())
        if np.array_equal(new, centers):
            break
        centers = new
    return centers


def _fit_size(bank: np.ndarray, size: int, fill: int) -> np.ndarray:
    bank = list(bank[:size])
    while len(bank) < size:
        bank.append(fill)
    return np.array(bank, dtype=np.int64)


def _assign(hp, d, ink, pap, beta, dither):
    pa = d[:, ink][:, :, None]
    pb = d[:, pap][:, None, :]
    ab = d[np.ix_(ink, pap)][None]
    s = _mix(pa, pb, ab, beta, dither).astype(np.float32)  # Gp x ni x np
    cost = hp @ s.reshape(s.shape[0], -1)
    a = cost.argmin(1)
    return a // len(pap), a % len(pap), float(cost[np.arange(len(a)), a].sum()), s


def _best_color(hagg, pc, cand, d, beta, dither, chunk=48) -> int:
    """Grid colour (from `cand`) minimising the aggregated cost against partners `pc`."""
    costs = np.empty(len(cand), dtype=np.float32)
    for c0 in range(0, len(cand), chunk):
        cc = cand[c0 : c0 + chunk]
        pa = d[:, cc][:, :, None]
        pb = d[:, pc][:, None, :]
        ab = d[np.ix_(cc, pc)][None]
        f = _mix(pa, pb, ab, beta, dither).astype(np.float32)
        costs[c0 : c0 + chunk] = np.einsum("ug,gcu->c", hagg, f)
    return int(cand[int(costs.argmin())])


def _aggregate(hp, mem, oth):
    used = np.unique(oth)
    t = (oth[:, None] == used[None, :]).astype(np.float32)
    return used, t.T @ hp[mem]


def _update(hp, d, this, other, a_this, a_other, cand, beta, dither) -> np.ndarray:
    new = this.copy()
    for s in range(len(this)):
        mem = np.flatnonzero(a_this == s)
        if mem.size == 0:
            continue
        used, hagg = _aggregate(hp, mem, a_other[mem])
        new[s] = _best_color(hagg, other[used], cand, d, beta, dither)
    return new


def _solve_tied(hp, d, weights, n, allowed, cand, beta, dither, iters, rng):
    """One bank used for both roles (equal-size tiers): pairs are B x B."""
    b = _fit_size(_kmeans_idx(d, weights, n, rng, allowed), n, int(cand[0]))
    prev = math.inf
    for _ in range(iters):
        ai, ap, total, _s = _assign(hp, d, b, b, beta, dither)
        if total >= prev * (1 - 1e-4):
            break
        prev = total
        new = b.copy()
        for slot in range(n):
            as_ink, as_pap = np.flatnonzero(ai == slot), np.flatnonzero(ap == slot)
            mem = np.concatenate([as_ink, as_pap])
            if mem.size == 0:
                continue
            oth = np.concatenate([ap[as_ink], ai[as_pap]])
            used, hagg = _aggregate(hp, mem, oth)
            new[slot] = _best_color(hagg, b[used], cand, d, beta, dither)
        b = new
    ai, ap, total, _s = _assign(hp, d, b, b, beta, dither)
    return b, ai, ap, total


def _make_disjoint(ink, pap, d, cand_pap) -> np.ndarray:
    """Replace paper colours that also sit in the ink bank by the nearest unused colour."""
    pap = pap.copy()
    taken = set(int(x) for x in ink)
    for s in range(len(pap)):
        if int(pap[s]) in taken:
            free = [int(c) for c in cand_pap if int(c) not in taken and int(c) not in set(int(x) for x in pap)]
            if free:
                pap[s] = min(free, key=lambda c: d[int(pap[s]), c])
        taken.add(int(pap[s]))
    return pap


def _reseed_empty(bank, a_bank, served, forbid_allowed, used_colors) -> np.ndarray:
    bank = bank.copy()
    counts = np.bincount(a_bank, minlength=len(bank))
    order = np.argsort(-served)
    for s in np.flatnonzero(counts == 0):
        for g in order:
            if forbid_allowed[g] and g not in used_colors:
                bank[s] = g
                used_colors.add(int(g))
                break
    return bank


def select_ulanext_banks(
    image: Image.Image,
    mode: str,
    mask: int,
    bits: int = 9,
    metric: str = "oklab",
    dither: bool = True,
    beta: float = 0.0,
    iters: int = 6,
    seed: int = 0,
    inits: tuple[str, ...] = ("shared", "split"),
    variant: str = "free",
    return_details: bool = False,
):
    """Return (ink_bank, paper_bank, total_cost) for a ULANext mask on a 256x192 image.

    variant: "free" (independent banks), "disjoint" (no colour in both banks) or
             "tied" (one bank used for both roles; equal-size tiers only).
    return_details adds a 4th element with assignments and indices for diagnostics.
    """
    n_ink, n_pap = TIERS[mask]
    grid = make_grid(bits)
    gidx = _grid_index_image(image, grid)
    full_h = _cell_histograms(gidx, mode, len(grid))
    present = np.flatnonzero(full_h.sum(0) > 0)
    hp = np.ascontiguousarray(full_h[:, present])
    weights = hp.sum(0)
    space = to_space(grid[present], metric)
    d = ((space[:, None, :] - space[None, :, :]) ** 2).sum(-1).astype(np.float32)
    gp = len(present)

    allowed_ink = np.ones(gp, dtype=bool)
    allowed_pap = np.ones(gp, dtype=bool)
    if mask == 0xFF and bits == 9:  # shared paper is always an 8-bit colour
        ok8 = {tuple(int(v) for v in c) for c in make_grid(8)}
        allowed_pap = np.array([tuple(int(v) for v in grid[p]) in ok8 for p in present])
        if not allowed_pap.any():
            allowed_pap[:] = True
    cand_ink, cand_pap = np.flatnonzero(allowed_ink), np.flatnonzero(allowed_pap)
    darkest = int(space[:, 0].argmin()) if metric == "oklab" else int(space.sum(1).argmin())

    rng = np.random.default_rng(seed)
    to_rgb = lambda bank: [tuple(int(v) for v in grid[present[i]]) for i in bank]
    if variant == "tied":
        if n_ink != n_pap:
            raise ValueError("tied banks need an equal-size tier")
        b, ai, ap, total = _solve_tied(hp, d, weights, n_ink, allowed_ink, cand_ink, beta, dither, iters, rng)
        out = (to_rgb(b), to_rgb(b), total)
        det = dict(init="tied", ink=b, pap=b, ai=ai, ap=ap, space=space, present=present)
        return (*out, det) if return_details else out
    results = []
    for init in inits:
        if init == "shared":
            ink = _kmeans_idx(d, weights, n_ink, rng, allowed_ink)
            pap = _kmeans_idx(d, weights, n_pap, rng, allowed_pap)
        else:  # split: light half feeds the ink bank, dark half the paper bank
            lum = space[:, 0] if metric == "oklab" else space.sum(1)
            order = np.argsort(lum)
            cum = np.cumsum(weights[order]) / weights.sum()
            dark = np.zeros(gp, bool)
            dark[order[cum <= 0.5]] = True
            if dark.all() or (~dark).all():
                dark[:] = lum <= np.median(lum)
            ink = _kmeans_idx(d, weights, n_ink, rng, allowed_ink & ~dark if (allowed_ink & ~dark).any() else allowed_ink)
            pap = _kmeans_idx(d, weights, n_pap, rng, allowed_pap & dark if (allowed_pap & dark).any() else allowed_pap)
        ink = _fit_size(ink, n_ink, int(cand_ink[0]))
        pap = _fit_size(pap, n_pap, int(cand_pap[0]))
        disjoint = variant == "disjoint"
        if disjoint:
            pap = _make_disjoint(ink, pap, d, cand_pap)

        prev = math.inf
        for _ in range(iters):
            ai, ap, total, s = _assign(hp, d, ink, pap, beta, dither)
            if total >= prev * (1 - 1e-4):
                break
            prev = total
            # colours currently served worst, for reseeding unused slots
            best_pair = s.reshape(gp, -1).min(1)
            served = weights * best_pair
            used0 = (set(int(x) for x in ink) | set(int(x) for x in pap)) if disjoint else None
            ink = _reseed_empty(ink, ai, served, allowed_ink, used0 if disjoint else set(int(x) for x in ink))
            pap = _reseed_empty(pap, ap, served, allowed_pap, used0 if disjoint else set(int(x) for x in pap))
            ci = cand_ink[~np.isin(cand_ink, pap)] if disjoint else cand_ink
            ci = ci if len(ci) else cand_ink  # constraint infeasible: fall back
            ink = _update(hp, d, ink, pap, ai, ap, ci, beta, dither)
            ai, ap, total, s = _assign(hp, d, ink, pap, beta, dither)
            cp = cand_pap[~np.isin(cand_pap, ink)] if disjoint else cand_pap
            cp = cp if len(cp) else cand_pap
            pap = _update(hp, d, pap, ink, ap, ai, cp, beta, dither)
        ai, ap, total, s = _assign(hp, d, ink, pap, beta, dither)
        results.append((total, init, ink.copy(), pap.copy(), ai.copy(), ap.copy()))

    total, init, ink, pap, ai, ap = min(results, key=lambda r: r[0])
    out = (to_rgb(ink), to_rgb(pap), total)
    det = dict(init=init, ink=ink, pap=pap, ai=ai, ap=ap, space=space, present=present)
    return (*out, det) if return_details else out


def assign_attributes(
    image: Image.Image,
    mode: str,
    mask: int,
    ink_bank: list[RGB],
    paper_bank: list[RGB],
    bits: int = 9,
    metric: str = "oklab",
    beta: float = 0.25,
    dither: bool = True,
) -> list[list[int]]:
    """Per-cell attribute bytes chosen with the same cost the bank solvers optimise.

    Returns the grid expected by expand_attributes_to_scanlines (24x32 for 8x8 cells,
    192x32 for 8x1 cells).  attr = ink_index | (paper_index << log2(n_ink)).
    """
    n_ink, n_pap = TIERS[mask]
    grid = make_grid(bits)
    full_h = _cell_histograms(_grid_index_image(image, grid), mode, len(grid))
    present = np.flatnonzero(full_h.sum(0) > 0)
    hp = np.ascontiguousarray(full_h[:, present])
    sp = to_space(grid[present], metric)
    ink = to_space(np.array(ink_bank, dtype=np.uint8), metric)
    pap = to_space(np.array(paper_bank, dtype=np.uint8), metric)
    pa = ((sp[:, None] - ink[None]) ** 2).sum(-1)[:, :, None]
    pb = ((sp[:, None] - pap[None]) ** 2).sum(-1)[:, None, :]
    ab = ((ink[:, None] - pap[None]) ** 2).sum(-1)[None]
    s = _mix(pa, pb, ab, beta, dither).astype(np.float32)
    best = (hp @ s.reshape(len(present), -1)).argmin(1)
    ii, pp = best // len(paper_bank), best % len(paper_bank)
    shift = int(math.log2(n_ink)) if n_ink > 1 else 0
    attrs = (ii | (pp << shift)).astype(int) if mask != 0xFF else ii.astype(int)
    rows = 24 if mode == "scr" else 192
    return attrs.reshape(rows, 32).tolist()
