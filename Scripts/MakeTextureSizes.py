"""Make the sizes of a texture, 64 to 4096 pixels, in a hidden folder ".sizes" next to it: python MakeTextureSizes.py FILE...

FILE is a square picture, or a .glb with pictures inside: those keep their names from the .glb. The engine finds
.sizes/NAME.SIZE.png or .jpg by itself, see Docs/Textures.md. Needs Pillow and numpy.
"""
import io
import json
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

SIZES = 64, 128, 256, 512, 1024, 2048, 4096


def pictures(file):
    if file.suffix.lower() != ".glb":
        yield file.stem, Image.open(file)
        return
    data = file.read_bytes()
    length = struct.unpack_from("<I", data, 12)[0]
    gltf = json.loads(data[20:20 + length])
    for image in gltf.get("images", []):
        view = gltf["bufferViews"][image["bufferView"]]
        start = 28 + length + view.get("byteOffset", 0)
        yield image["name"], Image.open(io.BytesIO(data[start:start + view["byteLength"]]))


def half(a):
    """The next mipmap, with the same rounding as the engine."""
    a = a.astype(np.uint16)
    return ((a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2] + 2) // 4).astype(np.uint8)


def blur(a, radius):
    """Gaussian that goes on at the other side, so that a repeated texture has no seam."""
    f = [np.exp(-2 * (np.pi * radius * np.fft.fftfreq(n)) ** 2) for n in a.shape[:2]]
    f[1] = f[1][:a.shape[1] // 2 + 1]
    return np.fft.irfft2(np.fft.rfft2(a, axes=(0, 1)) * (f[0][:, None] * f[1])[..., None], s=a.shape[:2], axes=(0, 1)).astype(np.float32)


def enlarge(a):
    wide = np.pad(a, ((8, 8), (8, 8), (0, 0)), mode="wrap")
    size = wide.shape[1] * 2, wide.shape[0] * 2
    return np.dstack([Image.fromarray(wide[..., c]).resize(size, Image.BICUBIC) for c in range(3)])[16:-16, 16:-16]


def double(a):
    """Twice the size. The new fine grain is the grain that the picture already has, at half its size."""
    n = a.shape[0]
    own = a.astype(np.float32)
    out = enlarge(own)
    grain = (own - blur(own, 1)).mean(axis=2, keepdims=True)  # Only brightness: no spots of color.
    grain = np.clip(grain, *(np.array([-2.5, 2.5]) * grain.std()))  # Without the outlines of large shapes.
    # The picture fits two times in each direction here, and its edges do not always match. So four shifted layers, each
    # clear at its edges.
    wave = np.sin(np.pi * (np.arange(n) + .5) / n) ** 2
    window = (wave[:, None] * wave)[..., None].astype(np.float32)
    shifts = [(y, x) for y in (0, n // 2) for x in (0, n // 2)]
    strength = np.sqrt(sum(np.roll(window, s, (0, 1)) ** 2 for s in shifts))
    for k, (y, x) in enumerate(shifts):
        layer = (grain, grain[::-1], grain[:, ::-1], grain[::-1, ::-1])[k]
        out += .6 * np.tile(np.roll(layer * window, (y, x), (0, 1)) / strength, (2, 2, 1))
    # Its mipmap must be the smaller size again.
    for _ in range(2):
        out = np.clip(out + enlarge(own - (out[::2, ::2] + out[1::2, ::2] + out[::2, 1::2] + out[1::2, 1::2]) / 4), 0, 255)
    return np.rint(out).astype(np.uint8)


for path in map(Path, sys.argv[1:]):
    for name, image in pictures(path):
        if image.convert("RGBA").getextrema()[3][0] < 255:
            sys.exit(f"{name}: pictures with transparent parts are not supported")
        original = np.asarray(image.convert("RGB"))
        width = original.shape[0]
        if original.shape[1] != width or width not in SIZES:
            sys.exit(f"{name}: a square picture of {SIZES[0]} to {SIZES[-1]} pixels is needed")
        folder = path.parent / ".sizes"
        folder.mkdir(exist_ok=True)
        made = {width: original}
        for size in reversed([s for s in SIZES if s < width]):
            made[size] = half(made[size * 2])
        for size in (s for s in SIZES if s > width):
            made[size] = double(made[size // 2])
        for size, pixels in made.items():
            if size != width:  # The original is that size.
                big = size > 512
                Image.fromarray(pixels).save(folder / f"{name}.{size}.{'jpg' if big else 'png'}", **({"quality": 88, "subsampling": 0} if big else {"optimize": True}))
        print(name, width, "->", sorted(made))
