"""
Makes the gamepad of the desktop app's Controls page from the pictures in this folder: python3 scripts/gamepad/make.py
Needs Pillow and numpy. The places of its buttons are in desktop/src/gamepadpicture.cpp.
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)) + '/'
OUT = os.path.normpath(HERE + '../../desktop/resources/gamepad') + '/'
os.makedirs(OUT, exist_ok=True)

body = np.array(Image.open(HERE + 'body.webp').convert('RGBA')).astype(float)
y, x = np.mgrid[0:body.shape[0], 0:body.shape[1]]
# The sockets have a stick of their own: emptied, for ours to move in them.
for cx in (507.7, 835.3):
    d = np.hypot(x - cx, y - 465)
    inside = np.clip(68.5 - d, 0, 1)[..., None]
    dark = (8 + 16 * np.clip(d / 68, 0, 1) ** 3 * np.clip((y - 400) / 130, 0, 1))[..., None] * [.92, .97, 1.08]
    body[..., :3] = body[..., :3] * (1 - inside) + dark * inside
# A bit lighter: it's also seen on a nearly black page.
light = lambda a: np.dstack([np.clip(255 * (a[..., :3] / 255) ** .86 * 1.06, 0, 255), a[..., 3]])
save = lambda a, box, size, name: Image.fromarray(light(a).round().astype('uint8'), 'RGBA').crop(box).resize(size, Image.LANCZOS).save(OUT + name, optimize=True)
save(body, (110, 30, 1234, 730), (899, 560), 'body.png')
save(np.array(Image.open(HERE + 'stick.webp').convert('RGBA')).astype(float), (50, 50, 974, 974), (120, 120), 'stick.png')
