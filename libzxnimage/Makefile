CC ?= gcc
PYTHON ?= python3
CFLAGS ?= -O2 -Wall -Wextra -std=c99
CPPFLAGS += -I. -Isrc -I../include
LDLIBS = -lm

SRC = src/add_shifted.c src/alias_name.c src/apply_external_or_palette.c \
       src/assign_attributes_impl.c src/assign_pairs_cost.c src/attrs.c \
       src/bank_hist_build.c src/banks.c src/best_color_for_aggregate.c \
       src/bucket_centroid_9bit.c src/build_items_9bit.c \
       src/build_ranked_items.c src/choose_indexed_palette.c src/col_dist.c \
       src/col_distg.c src/color.c src/compute_cell_pairs.c src/conv_cli.c \
       src/conv_decode.c src/conv_decode_palette.c src/conv_encode.c \
       src/conv_format_name.c src/conv_palette_io.c src/conv_palette_load.c \
       src/conv_parse_args.c src/conv_run.c src/decode_attr_format.c \
       src/decode_indexed_payload.c src/decode_next.c src/decode_shr.c \
       src/decimate.c src/dither_engine.c src/dither_legacy.c \
       src/dither_pairs_impl.c src/dither_palette_impl.c \
       src/encode_attributes.c src/encode_indexed.c src/encode_shr.c \
       src/free_bm.c src/free_ixed.c src/free_pal.c src/free_rgb.c \
       src/get_legacy_kernel.c src/hilbert_order.c src/image.c \
       src/init_defaults.c src/kmeans_idx.c src/legacy_banks.c \
       src/legacy_extend_unique.c src/legacy_indexed_or_nibble.c \
       src/legacy_misc.c \
       src/load_binary_palette.c src/median_cut_buckets.c src/method_name.c \
       src/metric.c src/mix_cost.c src/nearest_in_space.c src/nearest_pal.c \
       src/new_bm.c src/new_ixed.c src/new_pal.c src/new_rgb.c \
       src/next_pow2_clamped.c src/nextpal.c src/pack.c src/palette.c \
       src/palix.c src/palixg.c src/pam_base_format.c src/pam_plain_bit.c \
       src/pam_plain_sample.c src/pam_read_bits_row.c src/pam_read_row.c \
       src/pam_read_samples_row.c src/parse_int_token.c \
       src/parse_simple_method.c src/parse_text_palette.c \
       src/parse_ulanext_method.c src/pick_pair.c src/pick_palette.c \
       src/plus3dos.c src/ppm_token.c src/prepare_attr_palette.c \
       src/print_help.c src/read_all.c src/readbm.c src/readixed.c \
       src/readpal.c src/readrgb.c src/region_argmin.c src/reseed_empty.c \
       src/rgb2index.c src/rgb_to_mix.c src/run_diffusion.c \
       src/run_riemersma.c src/save_preview.c src/select_ff_banks.c \
       src/select_ulanext_banks_full.c src/select_ulanext_banks_pairs.c \
       src/setup_dither.c src/showpal.c src/sort_items_channel.c \
       src/stable_argsort_int.c src/update_bank.c src/validate_options.c \
       src/write_all.c src/write_ppm.c src/writebm.c src/writeixed.c \
       src/writepal.c src/writergb.c src/writezxn.c \
       src/zxn_8bit_byte_to_rgb.c src/zxn_9bit_bytes_to_rgb.c \
       src/zxn_bayer_matrix.c src/zxn_blue_noise_ranks.c \
       src/zxn_build_corner_mediancut_palette.c src/zxn_build_cube_palette.c \
       src/zxn_build_indexed_palette.c src/zxn_build_kmeans_palette.c \
       src/zxn_build_nodither_palette.c src/zxn_build_ulanext_extension.c \
       src/zxn_cell_histograms.c src/zxn_choose_attributes.c \
       src/zxn_choose_banks_impl.c src/zxn_choose_palette.c \
       src/zxn_choose_shr_two_colors.c src/zxn_classic_16_palette.c \
       src/zxn_decode_attribute_colors.c src/zxn_distance_matrix.c \
       src/zxn_dither_attribute_cells.c src/zxn_dither_canonical.c \
       src/zxn_dither_nibble_packed.c src/zxn_dither_options_default.c \
       src/zxn_dither_options_init.c src/zxn_dither_shr_two_color.c \
       src/zxn_encode_palette_bytes.c src/zxn_expand_attributes_to_scanlines.c \
       src/zxn_find_unconstrained_best_pairs.c src/zxn_grid_histogram.c \
       src/zxn_grid_index.c src/zxn_image_alloc.c \
       src/zxn_image_crop_aspect.c src/zxn_image_load_ppm.c \
       src/zxn_image_resize.c src/zxn_image_save_ppm.c \
       src/zxn_legacy_dither_error_diffusion.c \
       src/zxn_legacy_dither_nibble.c src/zxn_legacy_dither_ordered_bayer.c \
       src/zxn_legacy_dither_shr.c src/zxn_make_grid.c \
       src/zxn_nearest_palette_rgb.c src/zxn_pack_mc_screen.c \
       src/zxn_pack_mlt_screen.c src/zxn_pack_nibbles.c \
       src/zxn_pack_shc_screen.c src/zxn_pack_shr_screen.c \
       src/zxn_pack_sl2_640x256_linear.c src/zxn_pack_zx_screen.c \
       src/zxn_palette_options_default.c src/zxn_palette_resolve_method.c \
       src/zxn_point_segment_sq_dist.c src/zxn_resolve_ulanext_mask.c \
       src/zxn_rng_weighted.c src/zxn_threshold_map.c src/zxn_to_space.c \
       src/zxn_ulanext_tier.c
OBJ = $(SRC:src/%.c=build/%.o)
PIC_OBJ = $(SRC:src/%.c=build/pic/%.o)

all: libzxnimage.a libzxnimage.so

build/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h src/legacy_pam.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

build/pic/%.o: src/%.c zxnimage.h conv.h src/zxn_internal.h src/legacy_pam.h
	@mkdir -p build/pic
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

libzxnimage.a: $(OBJ)
	$(AR) cr $@ $^

libzxnimage.so: $(PIC_OBJ)
	$(CC) -shared -o $@ $^ $(LDLIBS)

test: libzxnimage.a tests/test_zxnimage.c tests/test_palette_io.c tests/test_legacy_api.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_zxnimage tests/test_zxnimage.c libzxnimage.a $(LDLIBS)
	./build/test_zxnimage
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_palette_io tests/test_palette_io.c libzxnimage.a $(LDLIBS)
	./build/test_palette_io
	$(CC) $(CPPFLAGS) $(CFLAGS) -o build/test_legacy_api tests/test_legacy_api.c libzxnimage.a $(LDLIBS)
	./build/test_legacy_api

parity: libzxnimage.a
	$(PYTHON) tests/compare_python.py

clean:
	rm -rf build libzxnimage.a libzxnimage.so

.PHONY: all test parity clean
