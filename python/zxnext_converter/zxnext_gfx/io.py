"""Image loading, aspect-ratio cropping, scaling, and file output helpers."""

from pathlib import Path
from PIL import Image, ImageOps

from .color import RGB
from .palettes import encode_palette_bytes


def load_image(image_path: str | Path, mode: str = "RGB") -> Image.Image:
    """Read an image from disk using PIL and normalize orientation and color mode."""
    path = Path(image_path)
    if not path.is_file():
        raise FileNotFoundError(f"Image not found: {path}")

    with Image.open(path) as img:
        oriented = ImageOps.exif_transpose(img)
        return oriented.convert(mode)


def crop_to_aspect_ratio(
    image: Image.Image,
    target_width: int = 4,
    target_height: int = 3,
) -> Image.Image:
    """Center-crop an image to the target aspect ratio (e.g. 4:3 or 5:4)."""
    width, height = image.size
    current_ratio = width / height
    target_ratio = target_width / target_height

    if abs(current_ratio - target_ratio) < 1e-6:
        return image.copy()

    if current_ratio > target_ratio:
        new_width = round(height * target_ratio)
        left = (width - new_width) // 2
        right = left + new_width
        box = (left, 0, right, height)
    else:
        new_height = round(width / target_ratio)
        top = (height - new_height) // 2
        bottom = top + new_height
        box = (0, top, width, bottom)

    return image.crop(box)


def resize_image(
    image: Image.Image,
    width: int = 256,
    height: int = 192,
    resample: Image.Resampling = Image.Resampling.LANCZOS,
) -> Image.Image:
    """Resize an image to exact (width, height) dimensions."""
    return image.resize((width, height), resample=resample)


def scale_image_for_display(image: Image.Image, scale: int) -> Image.Image:
    """Scale a preview image by an integer factor (>= 1) using nearest-neighbor pixels."""
    if scale < 1:
        raise ValueError(f"Display scale factor must be >= 1, got {scale}")
    if scale == 1:
        return image
    w, h = image.size
    return image.resize((w * scale, h * scale), resample=Image.Resampling.NEAREST)


def save_screen_dump(data: bytes, output_path: str | Path, expected_min_size: int) -> Path:
    """Write a raw screen memory dump plus any prefix/extension bytes."""
    if len(data) < expected_min_size:
        raise ValueError(f"Expected at least {expected_min_size} bytes, got {len(data)}")
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    return path


def save_next_pal_file(
    palette: list[RGB],
    output_path: str | Path,
    pal_bits: int = 9,
) -> Path:
    """Save palette (up to 257 colors) as a Next .pal file (1 or 2 bytes/entry)."""
    raw = encode_palette_bytes(palette, pal_bits=pal_bits)
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(raw)
    return path


def save_preview_image(image: Image.Image, output_path: str | Path) -> Path:
    """Save the converted preview image in a PIL-supported format inferred from extension."""
    path = Path(output_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path)
    return path