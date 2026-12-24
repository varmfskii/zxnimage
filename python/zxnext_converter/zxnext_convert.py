"""Comprehensive CLI converter for ZX Spectrum / TS2068 / ZX Spectrum Next screen modes."""

import argparse
from pathlib import Path
from PIL import Image

from zxnext_gfx import (
    DEFAULT_TS2068_BRIGHT_BLACK,
    MAX_PALETTE_COLORS,
    MAX_ULA_PALETTE_ENTRIES,
    RGB,
    ULANEXT_TIERS,
    build_9bit_helper_image,
    build_classic_16_palette,
    build_corner_mediancut_palette,
    build_indexed_palette,
    build_nodither_palette,
    build_ulanext_banks_from_pairs,
    build_ulanext_extension,
    build_ulaplus_extension,
    build_ulaplus_palette_from_pairs,
    choose_attributes,
    choose_shr_two_colors,
    crop_to_aspect_ratio,
    dither_error_diffusion,
    dither_indexed_8bit,
    dither_nibble_packed,
    dither_ordered_bayer,
    dither_shr_two_color,
    encode_palette_bytes,
    expand_attributes_to_scanlines,
    find_unconstrained_best_pairs,
    load_external_palette,
    load_image,
    pack_mc_screen,
    pack_mlt_screen,
    pack_shr_screen,
    pack_sl2_320x256_linear,
    pack_sl2_640x256_linear,
    pack_ts2068_shc_screen,
    pack_zx_screen,
    quantize_to_next_8bit_rgb,
    quantize_to_next_9bit,
    resize_image,
    resolve_ulanext_mask,
    save_next_pal_file,
    save_preview_image,
    save_screen_dump,
)

SL2_RESOLUTIONS: dict[str, tuple[int, int]] = {
    "256x192": (256, 192),
    "320x256": (320, 256),
    "640x256": (640, 256),
}

DITHER_ALIASES: dict[str, str] = {
    "a": "atkinson",
    "atkinson": "atkinson",
    "b": "bayer",
    "bayer": "bayer",
    "f": "floyd-steinberg",
    "floyd-steinberg": "floyd-steinberg",
    "n": "none",
    "none": "none",
}


def target_dimensions_for_mode(mode: str, sl2_res: str) -> tuple[int, int]:
    """Return (width, height) for a given screen mode."""
    if mode == "shr":
        return 512, 192
    if mode == "sl2":
        return SL2_RESOLUTIONS[sl2_res]
    if mode in ("slr", "rad"):
        return 128, 96
    return 256, 192


def crop_aspect_for_target(mode: str, sl2_res: str, width: int, height: int) -> tuple[int, int]:
    """Return (crop_w, crop_h) matching screen aspect ratio (5:4 for 320x256 / 640x256, else 4:3)."""
    if mode == "sl2" and sl2_res in ("320x256", "640x256"):
        return 5, 4
    if width * 4 == height * 5:
        return 5, 4
    return 4, 3


def uses_nibble_packing(mode: str, sl2_res: str) -> bool:
    """Return True if the mode/resolution packs two 4-bit palette indices per byte."""
    if mode == "rad":
        return True
    if mode == "sl2" and sl2_res == "640x256":
        return True
    return False


def _format_preview_image(
    image: Image.Image,
    mode: str,
    sl2_res: str,
    scale: int = 1,
) -> Image.Image:
    """Apply display aspect ratio correction (2x vertical for 640x256 SL2, 2x horizontal for SHR) and integer scale."""
    aspect_x_mult = 2 if mode == "shr" else 1
    aspect_y_mult = 2 if (mode == "sl2" and sl2_res == "640x256") else 1
    w, h = image.size
    out_w = w * aspect_x_mult * scale
    out_h = h * aspect_y_mult * scale
    if (out_w, out_h) == (w, h):
        return image
    return image.resize((out_w, out_h), resample=Image.Resampling.NEAREST)


def _parse_rgb_tuple(raw: str) -> RGB:
    parts = [p.strip() for p in raw.split(",")]
    if len(parts) != 3:
        raise argparse.ArgumentTypeError(f"Expected R,G,B triplet, got '{raw}'")
    values: list[int] = []
    for p in parts:
        try:
            v = int(p)
        except ValueError as exc:
            raise argparse.ArgumentTypeError(f"Invalid channel integer '{p}' in '{raw}'") from exc
        if not 0 <= v <= 255:
            raise argparse.ArgumentTypeError(f"Channel out of range 0..255: {v}")
        values.append(v)
    return (values[0], values[1], values[2])


def _parse_positive_scale(raw: str) -> int:
    try:
        val = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"Scale factor must be an integer, got '{raw}'") from exc
    if val < 1:
        raise argparse.ArgumentTypeError(f"Scale factor must be >= 1, got {val}")
    return val


def _parse_palette_size(raw: str) -> int:
    try:
        val = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"Palette size must be an integer, got '{raw}'") from exc
    if not (2 <= val <= MAX_PALETTE_COLORS):
        raise argparse.ArgumentTypeError(
            f"Palette size must be between 2 and {MAX_PALETTE_COLORS}, got {val}"
        )
    return val


def _parse_sl2_res(raw: str) -> str:
    key = raw.strip().lower()
    mapping = {
        "2": "256x192",
        "256x192": "256x192",
        "3": "320x256",
        "320x256": "320x256",
        "6": "640x256",
        "640x256": "640x256",
    }
    if key not in mapping:
        raise argparse.ArgumentTypeError(
            f"Invalid SL2 resolution '{raw}' (choose from 2/256x192, 3/320x256, 6/640x256)"
        )
    return mapping[key]


def _parse_dither_mode(raw: str) -> str:
    from zxnext_gfx.dither_names import canonical

    try:
        return canonical(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(str(exc)) from exc


def _resolve_dump_output_path(input_file: Path, mode: str, output_dir: Path | None) -> Path:
    ext_map = {
        "shc": ".shc",
        "shr": ".shr",
        "mlt": ".mlt",
        "mc": ".mc",
        "nxi": ".nxi",
        "sl2": ".sl2",
        "slr": ".slr",
        "rad": ".rad",
        "scr": ".scr",
    }
    ext = ext_map[mode]
    if output_dir is not None:
        return output_dir / f"{input_file.stem}{ext}"
    return input_file.with_suffix(ext)


def _resolve_pal_output_path(
    input_file: Path,
    out_dump: Path,
    save_pal_arg: Path | None,
    auto_pal: bool,
    multiple_inputs: bool,
) -> Path | None:
    if save_pal_arg is not None:
        if multiple_inputs:
            if save_pal_arg.suffix:
                return save_pal_arg.parent / f"{input_file.stem}{save_pal_arg.suffix}"
            return save_pal_arg / f"{input_file.stem}.pal"
        return save_pal_arg
    if auto_pal:
        return out_dump.with_suffix(".pal")
    return None


def _resolve_image_output_path(
    input_file: Path,
    save_image_arg: Path,
    multiple_inputs: bool,
) -> Path:
    if multiple_inputs:
        if save_image_arg.suffix:
            target_dir = save_image_arg.parent
            img_ext = save_image_arg.suffix
        else:
            target_dir = save_image_arg
            img_ext = ".png"
        return target_dir / f"{input_file.stem}{img_ext}"
    return save_image_arg


def add_common_io_and_dither_args(
    parser: argparse.ArgumentParser,
    fixed_mode: str | None = None,
) -> None:
    """Register shared CLI options across the comprehensive and mode-specific front ends."""
    parser.add_argument(
        "input_files",
        type=Path,
        nargs="+",
        metavar="INPUT_FILE",
        help="One or more input image files to convert.",
    )
    parser.add_argument(
        "-o", "--output-dir",
        type=Path,
        default=None,
        metavar="DIR",
        help="Directory where output files are written.",
    )
    if fixed_mode is None:
        parser.add_argument(
            "-m", "--mode",
            choices=("scr", "shc", "shr", "mlt", "mc", "nxi", "sl2", "slr", "rad"),
            default="scr",
            help="Screen mode: scr, shc, shr, mlt, mc, nxi, sl2, slr, or rad.",
        )

    parser.add_argument(
        "-d", "--dither",
        type=_parse_dither_mode,
        default="bayer",
        metavar="MODE",
        help=(
            "Dither algorithm (default: bayer). Original engine: b/bayer, f/floyd-steinberg, a/atkinson, "
            "n/none. Newer engine (selected automatically for these): bayer2/4/8/16, halftone4, bluenoise, "
            "noise, jarvis, stucki, burkes, sierra, sierra2, sierra-lite, riemersma (and bayer8, atkinson, "
            "floyd-steinberg with --dither-engine new)."
        ),
    )
    parser.add_argument(
        "--dither-engine",
        choices=("auto", "legacy", "new"),
        default="auto",
        help=(
            "auto (default): the original four algorithms use the original engine, all others the new one. "
            "new: use the new engine (linear-light mixing) for everything."
        ),
    )
    parser.add_argument(
        "--dither-gamma",
        action="store_true",
        help="New engine: mix colours in gamma-encoded sRGB instead of linear light.",
    )
    parser.add_argument(
        "--dither-strength",
        type=float,
        default=1.0,
        metavar="X",
        help="New engine: error-diffusion strength / ordered threshold amplitude (default 1.0).",
    )
    parser.add_argument(
        "-B",
        dest="dither",
        action="store_const",
        const="bayer",
        help="Shortcut for -d bayer.",
    )
    parser.add_argument(
        "-F",
        dest="dither",
        action="store_const",
        const="floyd-steinberg",
        help="Shortcut for -d floyd-steinberg.",
    )
    parser.add_argument(
        "-A",
        dest="dither",
        action="store_const",
        const="atkinson",
        help="Shortcut for -d atkinson.",
    )
    parser.add_argument(
        "-N", "--no-dither",
        dest="dither",
        action="store_const",
        const="none",
        help="Disable dithering and use direct nearest-color matching with a median-cut palette.",
    )
    parser.add_argument(
        "-c", "--error-clamp",
        type=float,
        default=128.0,
        metavar="VAL",
        help="Maximum per-channel error clamp during error diffusion, 0-255 units (default: 128.0; the new engine uses its own default unless this is changed).",
    )
    parser.add_argument(
        "-p", "--palette",
        type=Path,
        default=None,
        metavar="PAL_FILE",
        help="External palette file (up to 257 colors).",
    )
    parser.add_argument(
        "-n", "--palette-size",
        type=_parse_palette_size,
        default=None,
        metavar="COUNT",
        help="Number of colors (2..257) when generating an auto palette.",
    )
    parser.add_argument(
        "--pal-method",
        choices=("legacy", "auto", "cube", "kmeans"),
        default="legacy",
        metavar="METHOD",
        help=(
            "Auto-palette method for indexed/nibble modes: legacy (median cut), "
            "kmeans (closest colour), cube (corner anchors + k-means, for dithering), "
            "or auto (kmeans without dithering, cube with). Needs numpy except legacy."
        ),
    )
    parser.add_argument(
        "-8",
        dest="pal_bits",
        action="store_const",
        const=8,
        help="Use 8-bit palette entries (1 byte per color).",
    )
    parser.add_argument(
        "-9",
        dest="pal_bits",
        action="store_const",
        const=9,
        help="Use 9-bit palette entries (2 bytes per color; $FF paper stays 8-bit / 1 byte).",
    )
    parser.add_argument(
        "-P", "--save-pal",
        type=Path,
        nargs="?",
        const=Path(""),
        default=None,
        metavar="PAL_OUT",
        help="Save Next .pal file (optional path; defaults to <output_stem>.pal).",
    )
    parser.add_argument(
        "--auto-pal",
        action="store_true",
        help="Automatically save an accompanying <output_stem>.pal file.",
    )
    parser.add_argument(
        "-b", "--ts2068-bright-black",
        action="store_true",
        help="Use dark grey instead of pure black for BRIGHT=1, color 0.",
    )
    parser.add_argument(
        "--ts-bright-black-rgb",
        type=_parse_rgb_tuple,
        default=DEFAULT_TS2068_BRIGHT_BLACK,
        metavar="R,G,B",
        help="RGB triplet for bright black when -b is set (default: 42,42,42).",
    )
    parser.add_argument(
        "-i", "--save-image",
        type=Path,
        default=None,
        metavar="PATH",
        help="Save converted preview image.",
    )
    parser.add_argument(
        "-s", "--show",
        nargs="?",
        const=1,
        default=None,
        type=_parse_positive_scale,
        metavar="SCALE",
        help="Display preview scaled by integer SCALE >= 1 using nearest-neighbor.",
    )
    parser.set_defaults(pal_bits=9)


def add_sl2_args(parser: argparse.ArgumentParser) -> None:
    parser.add_argument(
        "-r", "--sl2-res",
        type=_parse_sl2_res,
        default="256x192",
        metavar="RES",
        help="SL2 resolution: 256x192 (default, 8-bit), 320x256 (8-bit), or 640x256 (16-color nibble).",
    )
    parser.add_argument(
        "-2",
        dest="sl2_res",
        action="store_const",
        const="256x192",
        help="Shortcut for SL2 256x192 resolution.",
    )
    parser.add_argument(
        "-3",
        dest="sl2_res",
        action="store_const",
        const="320x256",
        help="Shortcut for SL2 320x256 resolution.",
    )
    parser.add_argument(
        "-6",
        dest="sl2_res",
        action="store_const",
        const="640x256",
        help="Shortcut for SL2 640x256 resolution.",
    )


def add_next_dump_palette_args(parser: argparse.ArgumentParser) -> None:
    parser.add_argument(
        "--nxi-pal-prefix",
        dest="nxi_pal_prefix",
        action="store_true",
        default=True,
        help="Prepend palette bytes first before the 49,152-byte pixel payload in .nxi output (default: enabled).",
    )
    parser.add_argument(
        "--no-nxi-pal-prefix",
        dest="nxi_pal_prefix",
        action="store_false",
        help="Do not prepend palette bytes in .nxi output.",
    )
    parser.add_argument(
        "--pal-append",
        "--sl2-pal-append",
        dest="pal_append",
        action="store_true",
        default=True,
        help="Append palette bytes at the end of Next dumps (sl2, slr, rad; default: enabled).",
    )
    parser.add_argument(
        "--no-pal-append",
        "--no-sl2-pal-append",
        dest="pal_append",
        action="store_false",
        help="Do not append palette bytes at the end of Next dumps (sl2, slr, rad).",
    )


def add_ula_ext_args(parser: argparse.ArgumentParser) -> None:
    parser.add_argument(
        "--hires-attr",
        action="store_true",
        help="Append optional 1-byte hires colour pair to .shr dumps.",
    )
    ext_group = parser.add_mutually_exclusive_group()
    ext_group.add_argument(
        "-u", "--ulanext",
        action="store_true",
        help="Enable ULANext mode and append ULANext extension block per FORMAT.md.",
    )
    ext_group.add_argument(
        "-U", "--ulaplus",
        action="store_true",
        help="Enable ULAplus mode and append 64-byte ULAplus palette block per FORMAT.md.",
    )
    parser.add_argument(
        "-k", "--ink-colors",
        type=int,
        default=None,
        metavar="N",
        help="Desired number of ULANext ink colors (1..256), rounded up to next power of two.",
    )
    parser.add_argument(
        "-K", "--paper-colors",
        type=int,
        default=None,
        metavar="M",
        help="Desired number of ULANext paper colors (1..128), rounded up to next power of two.",
    )


def _select_indexed_or_nibble_palette(
    scaled_image: Image.Image,
    palette_size: int,
    dither_mode: str,
    method: str = "legacy",
    bits: int = 9,
) -> list[RGB]:
    """
    Select an auto palette for indexed/nibble modes.

    method == "legacy":
      - No-dither ('none'): pure weighted median-cut for closest-color fidelity.
      - Dithered (>8 colors): bounding-box corner anchors + weighted median-cut.
      - Dithered (<=8 colors): frequency ranking in Next 9-bit space.
    method in ("auto", "cube", "kmeans"): see zxnext_gfx.palette_select (needs numpy);
      colours are drawn from the 8-bit or 9-bit Next grid according to `bits`.
    """
    if method != "legacy":
        from zxnext_gfx.palette_select import select_palette

        return select_palette(scaled_image, palette_size, dither_mode, method=method, bits=bits)
    if dither_mode == "none":
        return build_nodither_palette(scaled_image, palette_size=palette_size)
    if palette_size > 8:
        return build_corner_mediancut_palette(scaled_image, palette_size=palette_size)
    helper_9bit = build_9bit_helper_image(scaled_image)
    return build_indexed_palette(helper_9bit, palette_size=palette_size)


def convert_with_options(args: argparse.Namespace, fixed_mode: str | None = None) -> None:
    """Execute conversion across all input files for a parsed namespace."""
    mode = fixed_mode if fixed_mode is not None else args.mode
    sl2_res = getattr(args, "sl2_res", "256x192")
    ulanext = getattr(args, "ulanext", False)
    ulaplus = getattr(args, "ulaplus", False)
    ink_colors = getattr(args, "ink_colors", None)
    paper_colors = getattr(args, "paper_colors", None)
    hires_attr_opt = getattr(args, "hires_attr", False)
    nxi_pal_prefix = getattr(args, "nxi_pal_prefix", True)
    pal_append = getattr(args, "pal_append", True)
    pal_method = getattr(args, "pal_method", "legacy")
    from zxnext_gfx.dither_names import LEGACY as _LEGACY_DITHERS

    engine = getattr(args, "dither_engine", "auto")
    if engine == "legacy" and args.dither not in _LEGACY_DITHERS:
        raise ValueError(f"dither '{args.dither}' needs the new engine (use --dither-engine auto or new)")
    use_new_dither = engine == "new" or (engine == "auto" and args.dither not in _LEGACY_DITHERS)
    dither_opts = None
    if use_new_dither:
        from zxnext_gfx import dithering as _dn

        extra = {} if abs(args.error_clamp - 128.0) < 1e-9 else {"error_clamp": args.error_clamp / 255.0}
        dither_opts = _dn.DitherOptions(algorithm=args.dither, linear=not getattr(args, "dither_gamma", False),
                                        strength=getattr(args, "dither_strength", 1.0), **extra)

    ulanext_mask = resolve_ulanext_mask(
        ink_colors=ink_colors,
        paper_colors=paper_colors,
    )
    bright_black_rgb = args.ts_bright_black_rgb if args.ts2068_bright_black else (0, 0, 0)
    external_pal = load_external_palette(args.palette) if args.palette is not None else None
    multiple_inputs = len(args.input_files) > 1
    palette_16 = build_classic_16_palette(bright_black=bright_black_rgb)
    nibble_mode = uses_nibble_packing(mode, sl2_res)
    default_pal_size = 16 if nibble_mode else MAX_ULA_PALETTE_ENTRIES
    effective_pal_size = args.palette_size if args.palette_size is not None else default_pal_size

    for input_path in args.input_files:
        image = load_image(input_path)
        target_w, target_h = target_dimensions_for_mode(mode, sl2_res)
        crop_w, crop_h = crop_aspect_for_target(mode, sl2_res, target_w, target_h)
        cropped = crop_to_aspect_ratio(image, target_width=crop_w, target_height=crop_h)
        scaled = resize_image(cropped, width=target_w, height=target_h)

        ink_bank: list[RGB] = []
        paper_bank: list[RGB] = []
        ulaplus_palette_64: list[RGB] = []

        if nibble_mode:
            if external_pal is not None:
                nibble_pal = [quantize_to_next_9bit(c) for c in external_pal[:16]]
                while len(nibble_pal) < 16:
                    nibble_pal.append((0, 0, 0))
            else:
                nibble_pal = _select_indexed_or_nibble_palette(
                    scaled_image=scaled,
                    palette_size=min(16, effective_pal_size),
                    dither_mode=args.dither,
                    method=pal_method,
                    bits=args.pal_bits,
                )
                while len(nibble_pal) < 16:
                    nibble_pal.append((0, 0, 0))
            full_palette = nibble_pal
            ext_bytes = b""
            ext_label = ""
        elif mode in ("nxi", "sl2", "slr"):
            if external_pal is not None:
                idx_pal = [
                    quantize_to_next_9bit(c)
                    for c in external_pal[:MAX_ULA_PALETTE_ENTRIES]
                ]
            else:
                idx_pal = _select_indexed_or_nibble_palette(
                    scaled_image=scaled,
                    palette_size=effective_pal_size,
                    dither_mode=args.dither,
                    method=pal_method,
                    bits=args.pal_bits,
                )
            full_palette = idx_pal
            ext_bytes = b""
            ext_label = ""
        elif ulanext:
            if external_pal is not None:
                n_ink, n_paper = ULANEXT_TIERS[ulanext_mask]
                quant_ext = [quantize_to_next_9bit(c) for c in external_pal[:MAX_PALETTE_COLORS]]
                if ulanext_mask == 0xFF:
                    ink_bank = quant_ext[:256]
                    paper_bank = [
                        quantize_to_next_8bit_rgb(
                            external_pal[256] if len(external_pal) > 256 else quant_ext[0]
                        )
                    ]
                    full_palette = ink_bank + paper_bank
                else:
                    ink_bank = quant_ext[:n_ink]
                    paper_bank = (
                        quant_ext[n_ink : n_ink + n_paper]
                        if len(quant_ext) > n_ink
                        else quant_ext[:n_paper]
                    )
                    full_palette = quant_ext[:effective_pal_size]
            else:
                helper_9bit = build_9bit_helper_image(scaled)
                pair_mode = "shc" if mode == "shr" else mode
                pairs = find_unconstrained_best_pairs(helper_9bit, mode=pair_mode)
                ink_bank, paper_bank, full_palette = build_ulanext_banks_from_pairs(
                    helper_9bit=helper_9bit,
                    unconstrained_pairs=pairs,
                    mask=ulanext_mask,
                    palette_size=effective_pal_size,
                    bright_black=bright_black_rgb,
                )
            ext_bytes = build_ulanext_extension(
                mask=ulanext_mask,
                ink_bank=ink_bank,
                paper_bank=paper_bank,
                pal_bits=args.pal_bits,
            )
            ext_label = f" + {len(ext_bytes)} ULANext (${ulanext_mask:02X}, {args.pal_bits}-bit)"
        elif ulaplus:
            if external_pal is not None:
                ulaplus_palette_64 = build_ulaplus_palette_from_pairs(
                    helper_9bit=scaled,
                    unconstrained_pairs=[],
                    external_palette=external_pal,
                )
            else:
                helper_9bit = build_9bit_helper_image(scaled)
                pair_mode = "shc" if mode == "shr" else mode
                pairs = find_unconstrained_best_pairs(helper_9bit, mode=pair_mode)
                ulaplus_palette_64 = build_ulaplus_palette_from_pairs(
                    helper_9bit=helper_9bit,
                    unconstrained_pairs=pairs,
                )
            full_palette = ulaplus_palette_64
            ext_bytes = build_ulaplus_extension(ulaplus_palette_64)
            ext_label = f" + {len(ext_bytes)} ULAplus"
        else:
            full_palette = (
                [quantize_to_next_9bit(c) for c in external_pal[:MAX_PALETTE_COLORS]]
                if external_pal is not None
                else palette_16
            )
            ext_bytes = b""
            ext_label = ""

        if mode in ("nxi", "sl2", "slr") and not nibble_mode:
            if use_new_dither:
                dithered_img, pixel_indices = _dn.dither_indexed_8bit(scaled, full_palette, dither_opts)
            else:
                dithered_img, pixel_indices = dither_indexed_8bit(
                    image=scaled,
                    palette=full_palette,
                    dither_mode=args.dither,
                    error_clamp=args.error_clamp,
                )
            expected_min_size = target_w * target_h
            res_tag = f" {target_w}x{target_h}" if mode == "sl2" else ""

            if mode == "sl2" and sl2_res == "320x256":
                idx_payload = pack_sl2_320x256_linear(pixel_indices)
            else:
                idx_payload = pixel_indices

            enc_palette = list(full_palette) + [(0, 0, 0)] * (256 - len(full_palette))
            if mode == "nxi" and nxi_pal_prefix:
                prefix_bytes = encode_palette_bytes(enc_palette, pal_bits=args.pal_bits)
                base_dump = prefix_bytes + idx_payload
                summary_detail = (
                    f"{len(prefix_bytes)} pal prefix + {len(idx_payload)} pixels{res_tag}"
                )
            elif mode in ("sl2", "slr") and pal_append:
                suffix_bytes = encode_palette_bytes(enc_palette, pal_bits=args.pal_bits)
                base_dump = idx_payload + suffix_bytes
                summary_detail = (
                    f"{len(idx_payload)} pixels{res_tag} + {len(suffix_bytes)} pal suffix"
                )
            else:
                base_dump = idx_payload
                summary_detail = f"{len(idx_payload)} pixels{res_tag}"
        elif nibble_mode:
            if use_new_dither:
                dithered_img, packed_nibbles, nibble_grid = _dn.dither_nibble_packed(scaled, full_palette, dither_opts)
            else:
                dithered_img, packed_nibbles, nibble_grid = dither_nibble_packed(
                    image=scaled,
                    palette=full_palette,
                    dither_mode=args.dither,
                    error_clamp=args.error_clamp,
                )
            expected_min_size = (target_w // 2) * target_h
            if mode == "sl2" and sl2_res == "640x256":
                nibble_payload = pack_sl2_640x256_linear(nibble_grid)
            else:
                nibble_payload = packed_nibbles

            if pal_append:
                suffix_bytes = encode_palette_bytes(full_palette, pal_bits=args.pal_bits)
                base_dump = nibble_payload + suffix_bytes
                summary_detail = (
                    f"{len(nibble_payload)} nibble bytes ({target_w}x{target_h}) "
                    f"+ {len(suffix_bytes)} pal suffix"
                )
            else:
                base_dump = nibble_payload
                summary_detail = f"{len(nibble_payload)} nibble bytes ({target_w}x{target_h})"
        elif mode == "shr":
            c_paper, c_ink, hires_attr = choose_shr_two_colors(
                image=scaled,
                ulanext_enabled=ulanext,
                ulaplus_enabled=ulaplus,
                palette_16=palette_16,
                ulaplus_palette_64=ulaplus_palette_64,
                ink_bank=ink_bank if ulanext else [full_palette[0]],
                paper_bank=paper_bank if ulanext else [full_palette[-1]],
            )
            if use_new_dither:
                dithered_img, linear_bitmap = _dn.dither_shr_two_color(scaled, c_paper, c_ink, dither_opts)
            else:
                dithered_img, linear_bitmap = dither_shr_two_color(
                    image=scaled,
                    c_paper=c_paper,
                    c_ink=c_ink,
                    dither_mode=args.dither,
                    error_clamp=args.error_clamp,
                )
            bitmap_mem = pack_shr_screen(linear_bitmap)
            need_hires_attr = hires_attr_opt or ulanext or ulaplus
            hires_tail = bytes([hires_attr & 0xFF]) if need_hires_attr else b""
            base_dump = bitmap_mem + hires_tail
            expected_min_size = 12288
            summary_detail = f"{len(bitmap_mem)} bitmap"
            if hires_tail:
                summary_detail += f" + {len(hires_tail)} hires attr"
        else:
            attrs = choose_attributes(
                image=scaled,
                mode=mode,
                ulanext_enabled=ulanext,
                ulaplus_enabled=ulaplus,
                mask=ulanext_mask,
                palette_16=palette_16,
                ulaplus_palette_64=ulaplus_palette_64,
                ink_bank=ink_bank,
                paper_bank=paper_bank,
            )
            attr_scanlines = expand_attributes_to_scanlines(attrs, mode)

            if use_new_dither:
                dithered_img, bitmaps = _dn.dither_attribute_cells(
                    scaled, attr_scanlines, ulanext, ulaplus, ulanext_mask, palette_16, ulaplus_palette_64,
                    ink_bank, paper_bank, dither_opts,
                )
            elif args.dither in ("bayer", "none"):
                dithered_img, bitmaps = dither_ordered_bayer(
                    scaled,
                    attr_scanlines,
                    ulanext_enabled=ulanext,
                    ulaplus_enabled=ulaplus,
                    mask=ulanext_mask,
                    palette_16=palette_16,
                    ulaplus_palette_64=ulaplus_palette_64,
                    ink_bank=ink_bank,
                    paper_bank=paper_bank,
                    dither_mode=args.dither,
                )
            else:
                dithered_img, bitmaps = dither_error_diffusion(
                    scaled,
                    attr_scanlines,
                    ulanext_enabled=ulanext,
                    ulaplus_enabled=ulaplus,
                    mask=ulanext_mask,
                    palette_16=palette_16,
                    ulaplus_palette_64=ulaplus_palette_64,
                    ink_bank=ink_bank,
                    paper_bank=paper_bank,
                    kernel_name=args.dither,
                    error_clamp=args.error_clamp,
                )

            if mode == "shc":
                bitmap_mem, attr_mem, base_dump = pack_ts2068_shc_screen(bitmaps, attrs)
                expected_min_size = 12288
            elif mode == "mlt":
                bitmap_mem, attr_mem, base_dump = pack_mlt_screen(bitmaps, attrs)
                expected_min_size = 12288
            elif mode == "mc":
                bitmap_mem, attr_mem, base_dump = pack_mc_screen(bitmaps, attrs)
                expected_min_size = 12288
            else:
                bitmap_mem, attr_mem, base_dump = pack_zx_screen(bitmaps, attrs)
                expected_min_size = 6912
            summary_detail = f"{len(bitmap_mem)} bitmap + {len(attr_mem)} attributes"

        dump_data = base_dump + ext_bytes

        out_dump = _resolve_dump_output_path(
            input_file=input_path,
            mode=mode,
            output_dir=args.output_dir,
        )
        saved_dump = save_screen_dump(dump_data, out_dump, expected_min_size=expected_min_size)
        print(
            f"[{input_path}] -> {saved_dump} ({len(dump_data)} bytes: "
            f"{summary_detail}{ext_label})"
        )

        save_pal_arg = args.save_pal
        if save_pal_arg == Path(""):
            save_pal_arg = out_dump.with_suffix(".pal")

        pal_out_path = _resolve_pal_output_path(
            input_file=input_path,
            out_dump=out_dump,
            save_pal_arg=save_pal_arg,
            auto_pal=args.auto_pal,
            multiple_inputs=multiple_inputs,
        )
        if pal_out_path is not None:
            saved_pal = save_next_pal_file(full_palette, pal_out_path, pal_bits=args.pal_bits)
            print(
                f"  Saved Next palette: {saved_pal} "
                f"({len(full_palette)} colors, {args.pal_bits}-bit, {saved_pal.stat().st_size} bytes)"
            )

        preview_img = _format_preview_image(dithered_img, mode=mode, sl2_res=sl2_res, scale=1)

        if args.save_image is not None:
            out_img = _resolve_image_output_path(
                input_file=input_path,
                save_image_arg=args.save_image,
                multiple_inputs=multiple_inputs,
            )
            saved_img = save_preview_image(preview_img, out_img)
            print(f"  Saved preview image: {saved_img}")

        if args.show is not None:
            display_img = _format_preview_image(
                dithered_img, mode=mode, sl2_res=sl2_res, scale=args.show
            )
            display_img.show()


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        formatter_class=argparse.RawDescriptionHelpFormatter,
        description=(
            "Convert one or more images into ZX Spectrum / TS2068 / Next screen formats:\n"
            "  scr = 256x192, 8x8 attributes, 6,912 bytes (.scr)\n"
            "  shc = 256x192, 8x1 attributes, 12,288 bytes (.shc)\n"
            "  shr = 512x192, 2-color hi-res, 12,288 bytes (.shr)\n"
            "  mlt = 256x192, 8x1 attributes, scanline-interleaved, 12,288 bytes (.mlt)\n"
            "  mc  = 256x192, 8x1 attributes, cell-interleaved, 12,288 bytes (.mc)\n"
            "  nxi = 256x192, 8-bit indexed Layer 2, 49,152 bytes (.nxi)\n"
            "  sl2 = Layer 2 (256x192 8-bit / 320x256 8-bit / 640x256 4-bit nibble) (.sl2)\n"
            "  slr = 128x96 LoRes, 8-bit indexed (256-color), 12,288 bytes (.slr)\n"
            "  rad = 128x96 Radastan, 4-bit nibble-packed (16-color), 6,144 bytes (.rad)"
        ),
    )
    add_common_io_and_dither_args(parser, fixed_mode=None)
    add_sl2_args(parser)
    add_next_dump_palette_args(parser)
    add_ula_ext_args(parser)
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> None:
    args = parse_args(argv)
    convert_with_options(args, fixed_mode=None)


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc