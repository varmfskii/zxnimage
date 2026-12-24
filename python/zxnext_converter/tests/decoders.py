"""Independent decoders for the dump formats (written from FORMAT.md, not from the packers)."""

from PIL import Image

from zxnext_gfx.color import next_8bit_byte_to_rgb, next_9bit_bytes_to_rgb

PAL16 = [(0, 0, 0), (0, 0, 215), (215, 0, 0), (215, 0, 215), (0, 215, 0), (0, 215, 215), (215, 215, 0), (215, 215, 215),
         (0, 0, 0), (0, 0, 255), (255, 0, 0), (255, 0, 255), (0, 255, 0), (0, 255, 255), (255, 255, 0), (255, 255, 255)]


def spectrum_offset(y, bx):
    return ((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2) | bx


def _attr_screen(d, bitmap_at, attr_at):
    im = Image.new("RGB", (256, 192)); p = im.load()
    for y in range(192):
        for bx in range(32):
            b, a = d[bitmap_at(y, bx)], d[attr_at(y, bx)]
            br = 8 if a & 64 else 0
            ink, pap = PAL16[br + (a & 7)], PAL16[br + ((a >> 3) & 7)]
            for i in range(8):
                p[bx * 8 + i, y] = ink if b & (0x80 >> i) else pap
    return im


def dec_scr(d): return _attr_screen(d, spectrum_offset, lambda y, bx: 6144 + (y // 8) * 32 + bx)
def dec_shc(d): return _attr_screen(d, spectrum_offset, lambda y, bx: 6144 + spectrum_offset(y, bx))
def dec_mlt(d): return _attr_screen(d, spectrum_offset, lambda y, bx: 6144 + y * 32 + bx)
def dec_mc(d): return _attr_screen(d, lambda y, bx: y * 32 + bx, lambda y, bx: 6144 + y * 32 + bx)


def palette(raw, bits):
    if bits == 9:
        return [next_9bit_bytes_to_rgb(raw[i], raw[i + 1]) for i in range(0, len(raw), 2)]
    return [next_8bit_byte_to_rgb(b) for b in raw]


def dec_nxi(d, bits=9):
    pb = 512 if bits == 9 else 256
    pal, pix = palette(d[:pb], bits), d[pb:pb + 49152]
    im = Image.new("RGB", (256, 192)); p = im.load()
    for y in range(192):
        for x in range(256):
            p[x, y] = pal[pix[y * 256 + x]]
    return im


def dec_slr(d, bits=9):
    pal, pix = palette(d[12288:], bits), d[:12288]
    im = Image.new("RGB", (128, 96)); p = im.load()
    for y in range(96):
        for x in range(128):
            p[x, y] = pal[pix[y * 128 + x]]
    return im


def dec_rad(d, bits=9):
    pal, pix = palette(d[6144:], bits), d[:6144]
    im = Image.new("RGB", (128, 96)); p = im.load()
    for y in range(96):
        for x in range(128):
            b = pix[y * 64 + x // 2]
            p[x, y] = pal[(b >> 4) if x % 2 == 0 else (b & 15)]
    return im


def dec_sl2_320(d, bits=9):
    pal, pix = palette(d[81920:], bits), d[:81920]
    im = Image.new("RGB", (320, 256)); p = im.load()
    for x in range(320):
        for y in range(256):
            p[x, y] = pal[pix[x * 256 + y]]
    return im


def dec_sl2_640(d, bits=9):
    pal, pix = palette(d[81920:], bits), d[:81920]
    im = Image.new("RGB", (640, 256)); p = im.load()
    for x in range(0, 640, 2):
        for y in range(256):
            b = pix[(x // 2) * 256 + y]
            p[x, y], p[x + 1, y] = pal[b >> 4], pal[b & 15]
    return im
