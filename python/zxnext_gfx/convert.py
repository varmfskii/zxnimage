"""Core conversion workflow and supporting helpers for ZX Spectrum / TS2068 / Next modes."""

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
    build_next_standard_slot_palette,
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
    quantize_for_pal_bits,
    quantize_to_next_8bit_rgb,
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

NEXT_MODES: tuple[str, ...] = ("nxi", "sl2", "slr", "rad")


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


def format_preview_image(
    image: Image.Image,
    mode: str,
    sl2_res: str,
    scale: int = 1,
) -> Image.Image:
    """
    Apply display aspect ratio correction (2x vertical stretch for 640x256 SL2
    and 2x vertical stretch for 512x192 SHR) and integer scale.
    """
    aspect_y_mult = 2 if ((mode == "sl2" and sl2_res == "640x256") or mode == "shr") else 1
    w, h = image.size
    out_w = w * scale
    out_h = h * aspect_y_mult * scale
    if (out_w, out_h) == (w, h):
        return image
    return image.resize((out_w, out_h), resample=Image.Resampling.NEAREST)


def resolve_dump_output_path(input_file: Path, mode: str, output_dir: Path | None) -> Path:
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


def resolve_image_output_path(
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


def effective_mode(args: argparse.Namespace, fixed_mode: str | None = None) -> str:
    if fixed_mode is not None:
        return fixed_mode
    return getattr(args, "mode", "scr")


def finalize_args(args: argparse.Namespace, fixed_mode: str | None = None) -> argparse.Namespace:
    mode = fixed_mode if fixed_mode is not None else getattr(args, "mode", "scr")
    if mode in NEXT_MODES:
        args.ulanext = False
        args.ulaplus = False
        args.ink_colors = None
        args.paper_colors = None
        args.hires_attr = False
        args.ts2068_bright_black = False
        args.ts_bright_black_rgb = DEFAULT_TS2068_BRIGHT_BLACK
    else:
        if getattr(args, "ink_colors", None) is not None or getattr(args, "paper_colors", None) is not None:
            args.ulanext = True
            args.ulaplus = False
        if not getattr(args, "ts2068_bright_black", False):
            args.ts_bright_black_rgb = (0, 0, 0)
    return args


def convert_with_options(args: argparse.Namespace, fixed_mode: str | None = None) -> None:
    """Execute conversion across all input files for a parsed namespace."""
    args = finalize_args(args, fixed_mode=fixed_mode)
    mode = fixed_mode if fixed_mode is not None else args.mode
    sl2_res = getattr(args, "sl2_res", "256x192")
    ulanext = bool(getattr(args, "ulanext", False))
    ulaplus = bool(getattr(args, "ulaplus", False))
    ink_colors = getattr(args, "ink_colors", None)
    paper_colors = getattr(args, "paper_colors", None)
    hires_attr_opt = bool(getattr(args, "hires_attr", False))
    embed_palette = bool(getattr(args, "embed_palette", True))
    save_pal = bool(getattr(args, "save_pal", False))
    pal_bits = getattr(args, "pal_bits", 9)

    ulanext_mask = resolve_ulanext_mask(
        ink_colors=ink_colors,
        paper_colors=paper_colors,
    )
    bright_black_rgb = (
        args.ts_bright_black_rgb
        if getattr(args, "ts2068_bright_black", False)
        else (0, 0, 0)
    )
    external_pal = (
        load_external_palette(args.palette, pal_bits=pal_bits)
        if getattr(args, "palette", None) is not None
        else None
    )
    multiple_inputs = len(args.input_files) > 1
    palette_16 = build_classic_16_palette(bright_black=bright_black_rgb)
    nibble_mode = uses_nibble_packing(mode, sl2_res)
    default_pal_size = 16 if nibble_mode else MAX_ULA_PALETTE_ENTRIES
    raw_pal_size = getattr(args, "palette_size", None)
    effective_pal_size = raw_pal_size if raw_pal_size is not None else default_pal_size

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
                nibble_pal = [
                    quantize_for_pal_bits(c, pal_bits=pal_bits)
                    for c in external_pal[:16]
                ]
                while len(nibble_pal) < 16:
                    nibble_pal.append((0, 0, 0))
            else:
                nibble_pal = build_next_standard_slot_palette(
                    scaled_image=scaled,
                    palette_size=min(16, effective_pal_size),
                    dither_mode=args.dither,
                    pal_bits=pal_bits,
                    bright_black=bright_black_rgb,
                    preserve_standard_16=(raw_pal_size is None),
                )
            full_palette = nibble_pal
            ext_bytes = b""
            ext_label = ""
        elif mode in ("nxi", "sl2", "slr"):
            if external_pal is not None:
                idx_pal = [
                    quantize_for_pal_bits(c, pal_bits=pal_bits)
                    for c in external_pal[:MAX_ULA_PALETTE_ENTRIES]
                ]
            else:
                idx_pal = build_next_standard_slot_palette(
                    scaled_image=scaled,
                    palette_size=effective_pal_size,
                    dither_mode=args.dither,
                    pal_bits=pal_bits,
                    bright_black=bright_black_rgb,
                    preserve_standard_16=(raw_pal_size is None),
                )
            full_palette = idx_pal
            ext_bytes = b""
            ext_label = ""
        elif ulanext:
            if external_pal is not None:
                n_ink, n_paper = ULANEXT_TIERS[ulanext_mask]
                quant_ext = [
                    quantize_for_pal_bits(c, pal_bits=pal_bits)
                    for c in external_pal[:MAX_PALETTE_COLORS]
                ]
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
                    pal_bits=pal_bits,
                )
            ext_bytes = build_ulanext_extension(
                mask=ulanext_mask,
                ink_bank=ink_bank,
                paper_bank=paper_bank,
                pal_bits=pal_bits,
            )
            ext_label = f" + {len(ext_bytes)} ULANext (${ulanext_mask:02X}, {pal_bits}-bit)"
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
                [
                    quantize_for_pal_bits(c, pal_bits=pal_bits)
                    for c in external_pal[:MAX_PALETTE_COLORS]
                ]
                if external_pal is not None
                else [quantize_for_pal_bits(c, pal_bits=pal_bits) for c in palette_16]
            )
            ext_bytes = b""
            ext_label = ""

        if mode in ("nxi", "sl2", "slr") and not nibble_mode:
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

            if mode == "nxi" and embed_palette:
                prefix_bytes = encode_palette_bytes(full_palette, pal_bits=pal_bits)
                base_dump = prefix_bytes + idx_payload
                summary_detail = (
                    f"{len(prefix_bytes)} pal prefix ({pal_bits}-bit) + {len(idx_payload)} pixels{res_tag}"
                )
            elif mode in ("sl2", "slr") and embed_palette:
                suffix_bytes = encode_palette_bytes(full_palette, pal_bits=pal_bits)
                base_dump = idx_payload + suffix_bytes
                summary_detail = (
                    f"{len(idx_payload)} pixels{res_tag} + {len(suffix_bytes)} pal suffix ({pal_bits}-bit)"
                )
            else:
                base_dump = idx_payload
                summary_detail = f"{len(idx_payload)} pixels{res_tag}"
        elif nibble_mode:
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

            if embed_palette:
                suffix_bytes = encode_palette_bytes(full_palette, pal_bits=pal_bits)
                base_dump = nibble_payload + suffix_bytes
                summary_detail = (
                    f"{len(nibble_payload)} nibble bytes ({target_w}x{target_h}) "
                    f"+ {len(suffix_bytes)} pal suffix ({pal_bits}-bit)"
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
                summary_detail += f" + {len(hires_tail)} hires attr (0x{hires_attr & 0xFF:02X})"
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

            if args.dither in ("bayer", "none"):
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

        out_dump = resolve_dump_output_path(
            input_file=input_path,
            mode=mode,
            output_dir=args.output_dir,
        )
        saved_dump = save_screen_dump(dump_data, out_dump, expected_min_size=expected_min_size)
        print(
            f"[{input_path}] -> {saved_dump} ({len(dump_data)} bytes: "
            f"{summary_detail}{ext_label})"
        )

        if save_pal:
            pal_out_path = out_dump.with_suffix(".pal")
            saved_pal = save_next_pal_file(full_palette, pal_out_path, pal_bits=pal_bits)
            print(
                f"  Saved Next palette: {saved_pal} "
                f"({len(full_palette)} colors, {pal_bits}-bit, {saved_pal.stat().st_size} bytes)"
            )

        preview_img = format_preview_image(dithered_img, mode=mode, sl2_res=sl2_res, scale=1)

        if args.save_image is not None:
            out_img = resolve_image_output_path(
                input_file=input_path,
                save_image_arg=args.save_image,
                multiple_inputs=multiple_inputs,
            )
            saved_img = save_preview_image(preview_img, out_img)
            print(f"  Saved preview image: {saved_img}")

        if args.show is not None:
            display_img = format_preview_image(
                dithered_img, mode=mode, sl2_res=sl2_res, scale=args.show
            )
            display_img.show()