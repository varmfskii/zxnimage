"""One entry point for choosing a palette (or ULANext ink/paper banks).

    result = choose_palette(image, PaletteOptions(size=16, dither="bayer"))
    result = choose_palette(image, PaletteOptions(ulanext_mask=0x0F, mode="mlt"))
    result = choose_palette(image, PaletteOptions(ulanext_mask=0xFF, bits=8, method="pixel"))

Two kinds of request, selected by `ulanext_mask`:

  simple  ulanext_mask is None: `size` colours for a single palette.
  banks   ulanext_mask is a tier ($01 .. $FF): an ink bank and a paper bank.

method="auto" resolves from what the benchmarks supported (see resolve_method):

  simple   size covers the whole colour grid ......... the grid itself
           dither none or two-colour (Bayer, blue noise, halftone, noise) ... kmeans  (OKLab k-means)
           dither multicolour (error diffusion family) ...................... cube    (corner anchors + k-means)
  banks    tier $FF (256 inks / 1 paper) ............. paper   (exhaustive paper search)
           any other tier ............................ pair    (cell-pair space fit)

Any technique can be forced with `method`:

  simple   legacy, kmeans, cube
  banks    legacy, pair, pixel, independent, paper (paper only for tier $FF)

Bank requests also return per-cell attributes (assign=True, the default), chosen with the
same cost the banks were fitted for.  Use those instead of the repo's own attribute chooser.

Everything except `legacy` needs numpy.  Colours are always valid Next colours for
`bits` (9: RRRGGGBBB, 8: RRRGGGBB with the blue LSB following the MSB).
"""

from __future__ import annotations

from dataclasses import dataclass, field

from PIL import Image

RGB = tuple[int, int, int]

from .dither_names import ALGORITHMS as DITHERS, canonical as _canonical_dither, classify as _classify_dither
SIMPLE_METHODS = ("auto", "legacy", "kmeans", "cube")
BANK_METHODS = ("auto", "legacy", "pair", "pixel", "independent", "paper")
ULANEXT_TIERS = {0x01: (2, 128), 0x03: (4, 64), 0x07: (8, 32), 0x0F: (16, 16),
                 0x1F: (32, 8), 0x3F: (64, 4), 0x7F: (128, 2), 0xFF: (256, 1)}
CELL_MODES = {"scr": "8x8", "shc": "8x1", "mlt": "8x1", "mc": "8x1"}


@dataclass(frozen=True)
class PaletteOptions:
    """Everything a caller can say about the palette it wants."""

    # --- what to build -----------------------------------------------------------------
    size: int = 16                      # simple palette: colours wanted (2..256)
    ulanext_mask: int | None = None     # set to a tier ($01..$FF) to build ink/paper banks
    mode: str = "scr"                   # banks: scr = 8x8 cells; shc/mlt/mc = 8x1 cells
    bits: int = 9                       # colour grid: 9 (RRRGGGBBB) or 8 (RRRGGGBB)
    dither: str = "bayer"               # any name from dither_names.ALGORITHMS (or an alias)

    # --- how to build it ---------------------------------------------------------------
    method: str = "auto"                # "auto" or a specific technique (see module doc)
    metric: str = "oklab"               # distance space: oklab | linear | rgb
    beta: float = 0.25                  # banks: weight of the dither-noise term
    weight_power: float | None = None   # simple: histogram weight exponent (None = rule of thumb)
    seed: int = 0
    pixel_iters: int = 6                # banks/pixel: alternation passes
    exhaustive_paper: bool = True       # banks/paper: try every paper colour (else shortlist)
    paper_shortlist: int = 16           # banks/paper when not exhaustive

    # --- extras ------------------------------------------------------------------------
    # banks: also return per-cell attributes chosen with the same cost the banks were fitted
    # for.  On by default: the repo's own attribute chooser scores by distance to the mixing
    # segment, which is the wrong target (and clearly worse in tests, dithered or not).
    assign: bool = True

    # experimental, pair method only; defaults are neutral.  Measured to be inconsistent
    # (see FINDINGS.md): bank_min_share helped one thin-line case and hurt two others.
    bank_weight_power: float = 1.0      # <1 flattens colour weights when fitting the banks
    bank_min_share: float = 0.0         # minimum weight share of a minority colour in a 2-colour cell

    def __post_init__(self) -> None:
        object.__setattr__(self, "dither", _canonical_dither(self.dither))     # ValueError if unknown
        if self.bits not in (8, 9):
            raise ValueError(f"bits must be 8 or 9, got {self.bits}")
        if self.metric not in ("oklab", "linear", "rgb"):
            raise ValueError(f"metric must be oklab, linear or rgb, got {self.metric!r}")
        if self.ulanext_mask is None:
            if not 2 <= self.size <= 256:
                raise ValueError(f"size must be 2..256, got {self.size}")
            valid = SIMPLE_METHODS
        else:
            if self.ulanext_mask not in ULANEXT_TIERS:
                raise ValueError(f"ulanext_mask must be one of {[hex(m) for m in ULANEXT_TIERS]}, got {self.ulanext_mask!r}")
            if self.mode not in CELL_MODES:
                raise ValueError(f"mode must be one of {tuple(CELL_MODES)}, got {self.mode!r}")
            valid = BANK_METHODS
        if self.method not in valid:
            kind = "simple palettes" if self.ulanext_mask is None else "ULANext banks"
            raise ValueError(f"method {self.method!r} is not available for {kind}; choose from {valid}")
        if self.bank_weight_power <= 0 or not 0.0 <= self.bank_min_share <= 0.5:
            raise ValueError("bank_weight_power must be > 0 and bank_min_share within 0..0.5")
        if self.method == "paper" and self.ulanext_mask != 0xFF:
            raise ValueError("method 'paper' is only defined for tier $FF (256 inks / 1 paper)")

    @property
    def kind(self) -> str:
        return "simple" if self.ulanext_mask is None else "banks"

    def resolve_method(self) -> str:
        """The technique that will run: the explicit choice, or what `auto` picks."""
        if self.method != "auto":
            return self.method
        if self.kind == "simple":
            if self.size >= _grid_size(self.bits):
                return "grid"
            # two-colour (threshold) dithers behave like Bayer, multicolour (diffusion) ones like Floyd-Steinberg
            return "cube" if _classify_dither(self.dither) == "multicolor" else "kmeans"
        return "paper" if self.ulanext_mask == 0xFF else "pair"


@dataclass
class PaletteResult:
    """What came back.  Simple palettes fill `palette`; bank requests fill the banks."""

    method: str                                   # technique that actually ran
    palette: list[RGB] | None = None              # simple: exactly `size` colours
    ink_bank: list[RGB] | None = None             # banks: 2^k inks
    paper_bank: list[RGB] | None = None           # banks: 2^(8-k) papers
    attributes: list[list[int]] | None = None     # banks + assign: 24x32 (scr) or 192x32 grid
    cost: float | None = None                     # solver's internal cost, when it has one
    notes: list[str] = field(default_factory=list)


def _grid_size(bits: int) -> int:
    return 512 if bits == 9 else 256


def _luma(c: RGB) -> int:
    return c[0] * 299 + c[1] * 587 + c[2] * 114


def _numpy_modules():
    try:
        import numpy  # noqa: F401
    except ImportError as exc:
        raise ValueError("this palette method requires numpy") from exc


def _snap(colors: list[RGB], bits: int) -> list[RGB]:
    if bits != 8:
        return list(colors)
    from .color import quantize_to_next_8bit_rgb

    return [quantize_to_next_8bit_rgb(c) for c in colors]


def _pad(colors: list[RGB], n: int) -> list[RGB]:
    colors = list(colors)[:n]
    return colors + [(0, 0, 0)] * (n - len(colors))


# ------------------------------------------------------------------------------ simple ---


def _choose_simple(image: Image.Image, opt: PaletteOptions, method: str) -> PaletteResult:
    notes: list[str] = []
    if method == "grid":
        from .kmeans_palette import make_grid

        pal = sorted((tuple(int(v) for v in c) for c in make_grid(opt.bits)), key=_luma)
        notes.append("requested size covers the whole colour grid; returning the grid")
    elif method == "legacy":
        from . import (build_9bit_helper_image, build_corner_mediancut_palette, build_indexed_palette,
                       build_nodither_palette)

        if opt.dither == "none":
            pal = build_nodither_palette(image, palette_size=opt.size)
        elif opt.size > 8:
            pal = build_corner_mediancut_palette(image, palette_size=opt.size)
        else:
            pal = build_indexed_palette(build_9bit_helper_image(image), palette_size=opt.size)
        pal = _snap(pal, opt.bits)
    else:
        _numpy_modules()
        if method == "kmeans":
            from .kmeans_palette import kmeans_palette

            power = 1.0 if opt.weight_power is None else opt.weight_power
            pal = kmeans_palette(image, opt.size, opt.bits, opt.metric, weight_power=power, seed=opt.seed)
        else:  # cube
            from .dither_palette import cube_palette

            power = opt.weight_power if opt.weight_power is not None else (0.5 if opt.size <= 32 else 1.0)
            pal = cube_palette(image, opt.size, opt.bits, opt.metric, weight_power=power, seed=opt.seed)
    if len(pal) < opt.size:
        notes.append(f"image supports only {len(pal)} distinct colours; padded to {opt.size} with black")
    return PaletteResult(method=method, palette=_pad(pal, opt.size), notes=notes)


# ------------------------------------------------------------------------------- banks ---


def _choose_banks(image: Image.Image, opt: PaletteOptions, method: str) -> PaletteResult:
    if image.size != (256, 192):
        raise ValueError(f"ULANext banks need a 256x192 image, got {image.size[0]}x{image.size[1]}")
    mask, mode = opt.ulanext_mask, opt.mode
    n_ink, n_pap = ULANEXT_TIERS[mask]
    dither = opt.dither != "none"
    cost = None
    if method == "legacy":
        from . import build_9bit_helper_image, build_ulanext_banks_from_pairs, find_unconstrained_best_pairs

        helper = build_9bit_helper_image(image)
        pairs = find_unconstrained_best_pairs(helper, mode=mode)
        ink, pap, _ = build_ulanext_banks_from_pairs(helper_9bit=helper, unconstrained_pairs=pairs,
                                                     mask=mask, palette_size=256)
        ink, pap = _snap(ink, opt.bits), _snap(pap, opt.bits)
    else:
        _numpy_modules()
        if method == "pair":
            from .ulanext_pairs import select_ulanext_banks_pairs

            ink, pap, cost = select_ulanext_banks_pairs(image, mode, mask, bits=opt.bits, metric=opt.metric,
                                                        beta=opt.beta, dither=dither, seed=opt.seed,
                                                        weight_power=opt.bank_weight_power,
                                                        min_share=opt.bank_min_share)
        elif method in ("pixel", "independent"):
            from .ulanext_banks import select_ulanext_banks

            iters = opt.pixel_iters if method == "pixel" else 0
            ink, pap, cost = select_ulanext_banks(image, mode, mask, bits=opt.bits, metric=opt.metric,
                                                  dither=dither, beta=opt.beta, iters=iters, seed=opt.seed)
        else:  # paper
            from .ulanext_paper import select_ff_banks

            ink, pap, cost = select_ff_banks(image, mode, bits=opt.bits, metric=opt.metric, beta=opt.beta,
                                             dither=dither, shortlist=opt.paper_shortlist,
                                             exhaustive=opt.exhaustive_paper, seed=opt.seed)
    ink, pap = _pad(ink, n_ink), _pad(pap, n_pap)
    attrs = None
    if opt.assign:
        _numpy_modules()
        from .ulanext_banks import assign_attributes

        attrs = assign_attributes(image, mode, mask, ink, pap, bits=opt.bits, metric=opt.metric,
                                  beta=opt.beta, dither=dither)
    return PaletteResult(method=method, ink_bank=ink, paper_bank=pap, attributes=attrs, cost=cost)


# ----------------------------------------------------------------------------- entry ---


def choose_palette(image: Image.Image, options: PaletteOptions | None = None) -> PaletteResult:
    """Choose a palette or ink/paper banks for `image` as described by `options`."""
    opt = options if options is not None else PaletteOptions()
    method = opt.resolve_method()
    image = image.convert("RGB")
    if opt.kind == "simple":
        return _choose_simple(image, opt, method)
    return _choose_banks(image, opt, method)
