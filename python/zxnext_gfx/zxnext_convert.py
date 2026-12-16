"""CLI argument parsing and entry point for ZX Spectrum / TS2068 / Next conversion."""

import argparse
from pathlib import Path

from zxnext_gfx import (
    DEFAULT_TS2068_BRIGHT_BLACK,
    MAX_PALETTE_COLORS,
    RGB,
)
from zxnext_gfx.convert import (
    DITHER_ALIASES,
    NEXT_MODES,
    convert_with_options,
    effective_mode,
    finalize_args,
)


def _parse_intensity_rgb(raw: str) -> RGB:
    try:
        val = int(raw)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"Intensity value must be an integer, got '{raw}'") from exc
    if not 0 <= val <= 255:
        raise argparse.ArgumentTypeError(f"Intensity out of range 0..255: {val}")
    return (val, val, val)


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
    key = raw.lower()
    if key not in DITHER_ALIASES:
        raise argparse.ArgumentTypeError(
            f"Invalid dither mode '{raw}' (choose from a/atkinson, b/bayer, f/floyd-steinberg, n/none)"
        )
    return DITHER_ALIASES[key]


class _BrightBlackOverrideAction(argparse.Action):
    """Set bright-black RGB and automatically enable ts2068_bright_black (-b)."""

    def __call__(
        self,
        parser: argparse.ArgumentParser,
        namespace: argparse.Namespace,
        values: object,
        option_string: str | None = None,
    ) -> None:
        setattr(namespace, self.dest, values)
        setattr(namespace, "ts2068_bright_black", True)


def _has_option(parser: argparse.ArgumentParser, *option_strings: str) -> bool:
    known = parser._option_string_actions
    return any(opt in known for opt in option_strings)


def add_common_io_and_dither_args(
    parser: argparse.ArgumentParser,
    fixed_mode: str | None = None,
) -> None:
    """Register shared CLI options across the comprehensive and mode-specific front ends."""
    active_mode = effective_mode(argparse.Namespace(), fixed_mode=fixed_mode)

    if not any(a.dest == "input_files" for a in parser._actions):
        parser.add_argument(
            "input_files",
            type=Path,
            nargs="+",
            metavar="INPUT_FILE",
            help="One or more input image files to convert.",
        )
    if not _has_option(parser, "-o", "--output-dir"):
        parser.add_argument(
            "-o", "--output-dir",
            type=Path,
            default=None,
            metavar="DIR",
            help="Output directory for screen dumps and companion files (default: same directory as input).",
        )
    if fixed_mode is None and not _has_option(parser, "-m", "--mode"):
        parser.add_argument(
            "-m", "--mode",
            choices=("scr", "shc", "shr", "mlt", "mc", "nxi", "sl2", "slr", "rad"),
            default="scr",
            help="Screen mode (default: scr).",
        )

    if not _has_option(parser, "-d", "--dither"):
        parser.add_argument(
            "-d", "--dither",
            type=_parse_dither_mode,
            default="bayer",
            metavar="MODE",
            help="Dither mode: b/bayer (default), f/floyd-steinberg, a/atkinson, or n/none.",
        )
    if not _has_option(parser, "-B"):
        parser.add_argument(
            "-B",
            dest="dither",
            action="store_const",
            const="bayer",
            help="Shortcut for -d bayer (default).",
        )
    if not _has_option(parser, "-F"):
        parser.add_argument(
            "-F",
            dest="dither",
            action="store_const",
            const="floyd-steinberg",
            help="Shortcut for -d floyd-steinberg.",
        )
    if not _has_option(parser, "-A"):
        parser.add_argument(
            "-A",
            dest="dither",
            action="store_const",
            const="atkinson",
            help="Shortcut for -d atkinson.",
        )
    if not _has_option(parser, "-N", "--no-dither"):
        parser.add_argument(
            "-N", "--no-dither",
            dest="dither",
            action="store_const",
            const="none",
            help="Shortcut for -d none (pure median-cut nearest-color matching, no dithering).",
        )
    if not _has_option(parser, "-c", "--error-clamp"):
        parser.add_argument(
            "-c", "--error-clamp",
            type=float,
            default=128.0,
            metavar="VAL",
            help="Maximum per-channel error clamp for error-diffusion dithering (default: 128.0).",
        )

    if active_mode != "shr":
        if not _has_option(parser, "-p", "--palette"):
            parser.add_argument(
                "-p", "--palette",
                type=Path,
                default=None,
                metavar="PAL_FILE",
                help="External palette file, up to 257 colors (default: auto-generated from image).",
            )
        if not _has_option(parser, "-n", "--palette-size"):
            parser.add_argument(
                "-n", "--palette-size",
                type=_parse_palette_size,
                default=None,
                metavar="COUNT",
                help="Auto-palette size, 2..257 (default: 16 for nibble modes, 256 otherwise).",
            )
        if not _has_option(parser, "-8"):
            parser.add_argument(
                "-8",
                dest="pal_bits",
                action="store_const",
                const=8,
                help="Use 8-bit palette entries, 1 byte per color (default is 9-bit).",
            )
        if not _has_option(parser, "-9"):
            parser.add_argument(
                "-9",
                dest="pal_bits",
                action="store_const",
                const=9,
                help="Use 9-bit palette entries, 2 bytes per color (default; $FF shared paper stays 1 byte).",
            )
        if not _has_option(parser, "-P", "--save-pal"):
            parser.add_argument(
                "-P", "--save-pal",
                dest="save_pal",
                action="store_true",
                default=False,
                help="Save <output_stem>.pal alongside the screen dump (default: off).",
            )

    if active_mode not in NEXT_MODES:
        if not _has_option(parser, "-b", "--ts2068-bright-black"):
            parser.add_argument(
                "-b", "--ts2068-bright-black",
                dest="ts2068_bright_black",
                action="store_true",
                default=False,
                help="Use bright-black override instead of (0,0,0) for TS2068 bright black (default: off).",
            )
        if not _has_option(parser, "--bright-black-i"):
            parser.add_argument(
                "--bright-black-i",
                dest="ts_bright_black_rgb",
                type=_parse_intensity_rgb,
                action=_BrightBlackOverrideAction,
                default=DEFAULT_TS2068_BRIGHT_BLACK,
                metavar="INTENSITY",
                help="Uniform greyscale intensity 0..255 for bright black (I,I,I); implicitly enables -b (default: 42).",
            )
        if not _has_option(parser, "--bright-black-rgb"):
            parser.add_argument(
                "--bright-black-rgb",
                dest="ts_bright_black_rgb",
                type=_parse_rgb_tuple,
                action=_BrightBlackOverrideAction,
                default=DEFAULT_TS2068_BRIGHT_BLACK,
                metavar="R,G,B",
                help="RGB triplet for bright black; implicitly enables -b (default: 42,42,42).",
            )

    if not _has_option(parser, "-i", "--save-image"):
        parser.add_argument(
            "-i", "--save-image",
            type=Path,
            default=None,
            metavar="PATH",
            help="Save converted preview image (default: off).",
        )
    if not _has_option(parser, "-s", "--show"):
        parser.add_argument(
            "-s", "--show",
            nargs="?",
            const=1,
            default=None,
            type=_parse_positive_scale,
            metavar="SCALE",
            help="Display preview with nearest-neighbor scaling (default: off; SCALE defaults to 1 when -s is passed).",
        )
    parser.set_defaults(pal_bits=9)


def add_sl2_args(parser: argparse.ArgumentParser) -> None:
    if not _has_option(parser, "-r", "--sl2-res"):
        parser.add_argument(
            "-r", "--sl2-res",
            type=_parse_sl2_res,
            default="256x192",
            metavar="RES",
            help="SL2 resolution: 256x192 (default), 320x256, or 640x256.",
        )
    if not _has_option(parser, "-2"):
        parser.add_argument(
            "-2",
            dest="sl2_res",
            action="store_const",
            const="256x192",
            help="Shortcut for -r 256x192 (default).",
        )
    if not _has_option(parser, "-3"):
        parser.add_argument(
            "-3",
            dest="sl2_res",
            action="store_const",
            const="320x256",
            help="Shortcut for -r 320x256.",
        )
    if not _has_option(parser, "-6"):
        parser.add_argument(
            "-6",
            dest="sl2_res",
            action="store_const",
            const="640x256",
            help="Shortcut for -r 640x256.",
        )


def add_next_dump_palette_args(parser: argparse.ArgumentParser) -> None:
    if not _has_option(parser, "--palette", "--no-palette"):
        pal_group = parser.add_mutually_exclusive_group()
        pal_group.add_argument(
            "--palette",
            dest="embed_palette",
            action="store_true",
            help="Embed palette bytes in Next dumps—prefix for nxi, suffix for sl2/slr/rad (default: enabled).",
        )
        pal_group.add_argument(
            "--no-palette",
            dest="embed_palette",
            action="store_false",
            help="Omit embedded palette bytes from Next dumps (default: off).",
        )
    parser.set_defaults(embed_palette=True)


def add_ula_ext_args(
    parser: argparse.ArgumentParser,
    fixed_mode: str | None = None,
) -> None:
    if fixed_mode in NEXT_MODES:
        return

    if fixed_mode == "shr" and not _has_option(parser, "--hires-attr"):
        parser.add_argument(
            "--hires-attr",
            action="store_true",
            default=False,
            help="Append 1-byte TS2068 port 0xFF hires color pair to .shr dumps (default: off).",
        )

    if not _has_option(parser, "-u", "--ulanext", "-U", "--ulaplus"):
        ext_group = parser.add_mutually_exclusive_group()
        ext_group.add_argument(
            "-u", "--ulanext",
            dest="ulanext",
            action="store_true",
            default=False,
            help="Enable ULANext and append ULANext extension block (default: off; auto-enabled by -k/-K).",
        )
        ext_group.add_argument(
            "-U", "--ulaplus",
            dest="ulaplus",
            action="store_true",
            default=False,
            help="Enable ULAplus and append 64-byte ULAplus palette block (default: off).",
        )

    if not _has_option(parser, "-k", "--ink-colors"):
        parser.add_argument(
            "-k", "--ink-colors",
            dest="ink_colors",
            type=int,
            default=None,
            metavar="N",
            help="Desired ULANext ink colors (1..256), rounded up to power of two; enables -u (default: auto).",
        )
    if not _has_option(parser, "-K", "--paper-colors"):
        parser.add_argument(
            "-K", "--paper-colors",
            dest="paper_colors",
            type=int,
            default=None,
            metavar="M",
            help="Desired ULANext paper colors (1..128), rounded up to power of two; enables -u (default: auto).",
        )


def parse_args(
    argv: list[str] | None = None,
    fixed_mode: str | None = None,
) -> argparse.Namespace:
    active_mode = effective_mode(argparse.Namespace(), fixed_mode=fixed_mode)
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
    add_common_io_and_dither_args(parser, fixed_mode=fixed_mode)
    if fixed_mode is None or fixed_mode == "sl2":
        add_sl2_args(parser)
    if active_mode in NEXT_MODES or fixed_mode is None:
        add_next_dump_palette_args(parser)
    if active_mode not in NEXT_MODES:
        add_ula_ext_args(parser, fixed_mode=fixed_mode)
    return finalize_args(parser.parse_args(argv), fixed_mode=fixed_mode)


def main(argv: list[str] | None = None) -> None:
    args = parse_args(argv, fixed_mode=None)
    convert_with_options(args, fixed_mode=None)


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc