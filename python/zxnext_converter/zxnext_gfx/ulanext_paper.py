"""ULANext $FF (256 inks / 1 shared paper): search the paper colour.

With 256 inks the ink bank covers (nearly) every colour that matters: in the 8-bit
case it is simply the whole 256-colour grid.  The only real decision is the single
paper colour, and it can be searched.

Stage A ranks every paper candidate cheaply in cell-pair space.  With inks free, a
cell with endpoints (a, b) and usage weights (wa, wb) either keeps `a` as an ink
and pays wb*d(b, paper), or keeps `b` and pays wa*d(a, paper).
Stage B evaluates the best `shortlist` candidates exactly at pixel level:

    cost(p) = sum over cells of  min over ink c of  sum_g H[cell, g] * S[g, c, p]

with S the distance from colour g to the ink-paper segment (plus the dither-noise
term).  `exhaustive=True` evaluates all candidates exactly.

For 9-bit grids the paper must still be an 8-bit colour and the 256 inks are chosen
from the (up to 512) image colours by weighted k-means over the best ink per cell.
"""

from __future__ import annotations

import numpy as np
from PIL import Image

from .kmeans_palette import make_grid, to_space
from .ulanext_banks import (
    RGB, _cell_histograms, _fit_size, _grid_index_image, _kmeans_idx, _mix,
)
from .ulanext_pairs import cell_pairs


def select_ff_banks(
    image: Image.Image,
    mode: str,
    bits: int = 9,
    metric: str = "oklab",
    beta: float = 0.25,
    dither: bool = True,
    shortlist: int = 16,
    exhaustive: bool = False,
    chunk: int = 4,
    seed: int = 0,
    return_details: bool = False,
):
    grid = make_grid(bits)
    gidx = _grid_index_image(image, grid)
    full_h = _cell_histograms(gidx, mode, len(grid))
    present = np.flatnonzero(full_h.sum(0) > 0)
    hp = np.ascontiguousarray(full_h[:, present])
    gp, ncell = len(present), hp.shape[0]
    space_p = to_space(grid[present], metric)
    d = ((space_p[:, None] - space_p[None]) ** 2).sum(-1).astype(np.float32)

    # paper candidates: any 8-bit colour; ink candidates: whole grid (8-bit) or image colours (9-bit)
    if bits == 8:
        pap_idx = np.arange(len(grid))
        ink_idx = np.arange(len(grid))
    else:
        ok8 = {tuple(int(v) for v in c) for c in make_grid(8)}
        pap_idx = np.array([i for i, c in enumerate(grid) if tuple(int(v) for v in c) in ok8])
        ink_idx = present
    sp_pap = to_space(grid[pap_idx], metric)
    sp_ink = to_space(grid[ink_idx], metric)
    d_gp = ((space_p[:, None] - sp_pap[None]) ** 2).sum(-1).astype(np.float32)  # Gp x P
    d_gc = ((space_p[:, None] - sp_ink[None]) ** 2).sum(-1).astype(np.float32)  # Gp x C
    d_cp = ((sp_ink[:, None] - sp_pap[None]) ** 2).sum(-1).astype(np.float32)  # C  x P

    # stage A: every paper candidate, cell-pair space
    a, b, wa, wb = cell_pairs(hp, d, beta, dither)
    cost_a = np.minimum(wb[:, None] * d_gp[b], wa[:, None] * d_gp[a]).sum(0)
    order = np.argsort(cost_a)
    todo = order if exhaustive else order[: min(shortlist, len(order))]

    def cell_costs(ps):
        pa = d_gc[:, :, None]
        pb = d_gp[:, ps][:, None, :]
        ab = d_cp[:, ps][None]
        s = _mix(pa, pb, ab, beta, dither).astype(np.float32)
        return (hp @ s.reshape(gp, -1)).reshape(ncell, len(ink_idx), len(ps))

    # stage B: exact pixel-level cost
    cost_b = {}
    for i in range(0, len(todo), chunk):
        ps = todo[i : i + chunk]
        best = cell_costs(ps).min(1).sum(0)
        for j, p in enumerate(ps):
            cost_b[int(p)] = float(best[j])
    p_star = min(cost_b, key=cost_b.get)

    if bits == 8:
        ink_rgb = [tuple(int(v) for v in grid[i]) for i in ink_idx]
    else:
        cc = cell_costs(np.array([p_star]))[:, :, 0]
        w = np.bincount(cc.argmin(1), minlength=len(ink_idx)).astype(np.float64)
        d_cc = ((sp_ink[:, None] - sp_ink[None]) ** 2).sum(-1).astype(np.float32)
        centers = _kmeans_idx(d_cc, w, 256, np.random.default_rng(seed), np.ones(len(ink_idx), bool))
        centers = _fit_size(centers, 256, int(centers[0]))
        ink_rgb = [tuple(int(v) for v in grid[ink_idx[i]]) for i in centers]
    paper_rgb = [tuple(int(v) for v in grid[pap_idx[p_star]])]
    out = (ink_rgb, paper_rgb, cost_b[p_star])
    if return_details:
        return (*out, dict(cost_a=cost_a, cost_b=cost_b, order=order, p_star=p_star, pap_idx=pap_idx, grid=grid))
    return out
