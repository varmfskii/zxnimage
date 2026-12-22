"""Converter front end for 128x96 16-color Radastan RAD dumps (.rad)."""

import argparse
from zxnext_convert import (
    add_common_io_and_dither_args,
    add_next_dump_palette_args,
    convert_with_options,
)


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Convert images to 128x96 RAD (.rad).")
    add_common_io_and_dither_args(parser, fixed_mode="rad")
    add_next_dump_palette_args(parser)
    args = parser.parse_args(argv)
    convert_with_options(args, fixed_mode="rad")


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc