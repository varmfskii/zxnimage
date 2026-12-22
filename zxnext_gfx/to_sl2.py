"""Converter front end for Layer 2 SL2 dumps (256x192, 320x256, 640x256) (.sl2)."""

import argparse
from zxnext_convert import (
    add_common_io_and_dither_args,
    add_next_dump_palette_args,
    add_sl2_args,
    convert_with_options,
)


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Convert images to Layer 2 SL2 (.sl2).")
    add_common_io_and_dither_args(parser, fixed_mode="sl2")
    add_sl2_args(parser)
    add_next_dump_palette_args(parser)
    args = parser.parse_args(argv)
    convert_with_options(args, fixed_mode="sl2")


if __name__ == "__main__":
    try:
        main()
    except (FileNotFoundError, ValueError, OSError) as exc:
        raise SystemExit(f"Error: {exc}") from exc