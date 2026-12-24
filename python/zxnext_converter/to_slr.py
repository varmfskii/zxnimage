"""Converter front end for 128x96 16-color LoRes SLR dumps (.slr)."""

import argparse
from zxnext_convert import (
    add_common_io_and_dither_args,
    add_next_dump_palette_args,
    convert_with_options,
)


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Convert images to 128x96 SLR (.slr).")
    add_common_io_and_dither_args(parser, fixed_mode="slr")
    add_next_dump_palette_args(parser)
    args = parser.parse_args(argv)
    convert_with_options(args, fixed_mode="slr")


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc