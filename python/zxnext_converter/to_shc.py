"""Converter front end for 256x192 8x1-attribute SHC dumps (.shc)."""

import argparse
from zxnext_convert import add_common_io_and_dither_args, add_ula_ext_args, convert_with_options


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Convert images to 256x192 SHC (.shc).")
    add_common_io_and_dither_args(parser, fixed_mode="shc")
    add_ula_ext_args(parser)
    args = parser.parse_args(argv)
    convert_with_options(args, fixed_mode="shc")


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc