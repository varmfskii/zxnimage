"""ULANext bank selection in cell-pair space.

Each 8x8 / 8x1 cell is first reduced, without any bank constraint, to its best
two-colour dither pair (a, b) plus usage weights (wa, wb): how much of the cell
each endpoint covers in the dithered result.  Banks are then fitted to those
endpoints.  With squared-distance costs the banks are coupled only through the
per-cell orientation (which endpoint is ink, which is paper), so the solver
alternates

  fit:     weighted k-means of the ink-role endpoints and of the paper-role endpoints
  orient:  each cell sends its endpoints to whichever banks give the lower cost

A nearly flat cell has wb ~ 0, so it only asks for one colour to be nearby.
"""

from __future__ import annotations

import math

import numpy as np
from PIL import Image

from .kmeans_palette import make_grid, to_space
from .ulanext_banks import (
    TIERS, RGB, _cell_histograms, _fit_size, _grid_index_image, _kmeans_idx, _mix,
)


def cell_pairs(hp, d, beta=0.25, dither=True, max_cand=16):
    """Best unconstrained pair per cell: arrays (a, b, wa, wb) over present-colour indices."""
    n = hp.shape[0]
    a_out = np.zeros(n, np.int64); b_out = np.zeros(n, np.int64)
    wa_out = np.zeros(n, np.float32); wb_out = np.zeros(n, np.float32)
    for c in range(n):
        nz = np.flatnonzero(hp[c]); cnt = hp[c, nz]
        if len(nz) == 1:
            a_out[c] = b_out[c] = nz[0]; wa_out[c] = cnt[0]
            continue
        cand = nz[np.argsort(-cnt)[:max_cand]]
        ii, jj = np.triu_indices(len(cand), 1)
        pa = d[np.ix_(nz, cand[ii])]; pb = d[np.ix_(nz, cand[jj])]
        ab = d[cand[ii], cand[jj]][None]
        k = int((cnt @ _mix(pa, pb, ab, beta, dither)).argmin())
        if dither:
            t = np.clip((pa[:, k] + ab[0, k] - pb[:, k]) * 0.5 / ab[0, k], 0.0, 1.0)
        else:
            t = (pb[:, k] < pa[:, k]).astype(np.float32)
        a_out[c], b_out[c] = cand[ii[k]], cand[jj[k]]
        wa_out[c], wb_out[c] = cnt @ (1 - t), cnt @ t
    return a_out, b_out, wa_out, wb_out


def select_ulanext_banks_pairs(
    image: Image.Image,
    mode: str,
    mask: int,
    bits: int = 9,
    metric: str = "oklab",
    beta: float = 0.25,
    dither: bool = True,
    iters: int = 15,
    seed: int = 0,
    inits: tuple[str, ...] = ("light", "dark", "random"),
    pairs=None,
    weight_power: float = 1.0,
    min_share: float = 0.0,
):
    """Return (ink_bank, paper_bank, cost[, pairs-cache]) fitted in cell-pair space."""
    n_ink, n_pap = TIERS[mask]
    grid = make_grid(bits)
    gidx = _grid_index_image(image, grid)
    full_h = _cell_histograms(gidx, mode, len(grid))
    present = np.flatnonzero(full_h.sum(0) > 0)
    hp = np.ascontiguousarray(full_h[:, present])
    space = to_space(grid[present], metric)
    d = ((space[:, None, :] - space[None, :, :]) ** 2).sum(-1).astype(np.float32)
    gp = len(present)
    allowed_ink = np.ones(gp, bool); allowed_pap = np.ones(gp, bool)
    if mask == 0xFF and bits == 9:
        ok8 = {tuple(int(v) for v in c) for c in make_grid(8)}
        allowed_pap = np.array([tuple(int(v) for v in grid[p]) in ok8 for p in present])
        if not allowed_pap.any():
            allowed_pap[:] = True
    fill_i, fill_p = int(np.flatnonzero(allowed_ink)[0]), int(np.flatnonzero(allowed_pap)[0])

    a, b, wa, wb = pairs if pairs is not None else cell_pairs(hp, d, beta, dither)
    if min_share > 0:  # a minority colour in a genuinely two-coloured cell (a thin line) keeps a minimum weight
        tot, two = wa + wb, a != b
        wa = np.where(two, np.maximum(wa, min_share * tot), wa)
        wb = np.where(two, np.maximum(wb, min_share * tot), wb)
    lum = space[:, 0] if metric == "oklab" else space.sum(1)
    rng = np.random.default_rng(seed)
    best = None
    for init in inits:
        if init == "light":
            flip = lum[a] < lum[b]
        elif init == "dark":
            flip = lum[a] >= lum[b]
        else:
            flip = rng.random(len(a)) < 0.5
        ink = pap = None
        for _ in range(iters):
            ei, wi = np.where(flip, b, a), np.where(flip, wb, wa)
            ep, wq = np.where(flip, a, b), np.where(flip, wa, wb)
            w_ink = np.bincount(ei, weights=wi, minlength=gp) ** weight_power
            w_pap = np.bincount(ep, weights=wq, minlength=gp) ** weight_power
            ink = _fit_size(_kmeans_idx(d, w_ink, n_ink, rng, allowed_ink, init_centers=ink), n_ink, fill_i)
            pap = _fit_size(_kmeans_idx(d, w_pap, n_pap, rng, allowed_pap, init_centers=pap), n_pap, fill_p)
            mi, mp = d[:, ink].min(1), d[:, pap].min(1)
            c0 = wa * mi[a] + wb * mp[b]; c1 = wa * mp[a] + wb * mi[b]
            new_flip = c1 < c0
            total = float(np.minimum(c0, c1).sum())
            if np.array_equal(new_flip, flip):
                break
            flip = new_flip
        if best is None or total < best[0]:
            best = (total, init, ink.copy(), pap.copy())
    total, init, ink, pap = best
    to_rgb = lambda bank: [tuple(int(v) for v in grid[present[i]]) for i in bank]
    return to_rgb(ink), to_rgb(pap), total
