"""Match supplied skeleton albedo to reviewed native bone palette statistics."""
import json
import sys
from pathlib import Path
import numpy as np
from hd_textures import read_png_rgba, write_png


def match_palette(directory):
    directory = Path(directory)
    profile = json.loads((directory / "palette.json").read_text(encoding="utf-8"))
    source = directory / "diffuse-source.png"
    try:
        from PIL import Image
    except ImportError:
        Image = None
        width, height, pixels = read_png_rgba(source)
        rgba = np.frombuffer(pixels, dtype=np.uint8).reshape(height, width, 4).copy()
    else:
        rgba = np.asarray(Image.open(source).convert("RGBA")).copy()
        height, width = rgba.shape[:2]
    # Exclude the unused black atlas background; keep actual cavity blacks at zero.
    occupied = (rgba[:, :, 3] > 127) & (rgba[:, :, :3].max(axis=2) > 12)
    samples = rgba[occupied, :3]
    if not len(samples):
        raise ValueError("Skeleton atlas contains no opaque bone samples")
    quantiles = np.percentile(samples, profile["percentiles"], axis=0)
    target = np.asarray(profile["targetRGB"])
    for channel in range(3):
        knots = np.r_[0, quantiles[:, channel], 255]
        values = np.r_[0, target[:, channel], 255]
        if np.any(np.diff(knots) <= 0) or np.any(np.diff(values) < 0):
            raise ValueError("Non-monotonic skeleton palette profile")
        rgba[:, :, channel] = np.rint(np.interp(rgba[:, :, channel], knots, values)).astype(np.uint8)
    if Image is None:
        # Blender's bundled Python need not have Pillow installed.
        write_png(directory / "diffuse.png", width, height, rgba.tobytes())
    else:
        Image.fromarray(rgba).save(directory / "diffuse.png")
    print("Skeleton native palette applied; source atlas and alpha preserved")


if __name__ == "__main__":
    match_palette(sys.argv[1])
