"""Converter front end for 256x192 cell-interleaved MC dumps (.mc)."""

import argparse
from zxnext_convert import add_common_io_and_dither_args, add_ula_ext_args, convert_with_options


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Convert images to 256x192 MC (.mc).")
    add_common_io_and_dither_args(parser, fixed_mode="mc")
    add_ula_ext_args(parser)
    args = parser.parse_args(argv)
    convert_with_options(args, fixed_mode="mc")


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc