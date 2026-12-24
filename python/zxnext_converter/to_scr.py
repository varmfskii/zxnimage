"""Converter front end for 256x192 classic/ULANext/ULAplus SCR dumps (.scr)."""

import argparse
from zxnext_gfx import io as _io  # noqa: F401
from zxnext_convert import add_common_io_and_dither_args, add_ula_ext_args, convert_with_options


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Convert images to 256x192 SCR (.scr).")
    add_common_io_and_dither_args(parser, fixed_mode="scr")
    add_ula_ext_args(parser)
    args = parser.parse_args(argv)
    convert_with_options(args, fixed_mode="scr")


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc