"""
Makes every icon and banner of the app from the pictures in this folder: python3 scripts/icon/make.py
  head.webp   the head alone, with its glow on a transparent background
  icon.jpg    the same head on its background
  banner.jpg  the head and the name
  mono.webp   the head in one colour, white on black, for themed icons
  debug.webp  the icon of debug and test builds
Needs Pillow, numpy and scipy.
"""
import io, os, struct
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd

HERE = os.path.dirname(os.path.abspath(__file__)) + '/'
ROOT = os.path.normpath(HERE + '../..') + '/'
APP = ROOT + 'android/modules/lemuroid-app/src/main/'
rng = np.random.default_rng(1)


def save(image, path, **options):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.save(path, **options)


def picture(pixels, mode='RGB'):  # dithered: no bands in the dark gradients
    return Image.fromarray(np.clip(pixels + rng.uniform(-.5, .5, pixels.shape), 0, 255).round().astype('uint8'), mode)


# The head. Its glow is cut by the picture's edges, so it fades out before them; faint specks go too.
head = np.array(Image.open(HERE + 'head.webp')).astype(float)
size = head.shape[0]
solid = nd.binary_fill_holes(head[..., 3] >= 128)
top, left = [np.where(solid.any(1 - axis))[0][0] for axis in (0, 1)]
bottom, right = [np.where(solid.any(1 - axis))[0][-1] + 1 for axis in (0, 1)]
away = nd.distance_transform_edt(~solid)
border = np.minimum.reduce(np.meshgrid(*[np.minimum(np.arange(size), size - 1 - np.arange(size))] * 2))
glow = head[..., 3] * np.clip(border / 12, 0, 1) * np.clip((110 - away) / 40, 0, 1)
glow[(away > 0) & (glow < 5)] = 0
head[..., 3] = np.where(solid, head[..., 3], glow)
flat = head.copy()  # without the glow: small sizes, where it only blurs
flat[..., 3] = np.where(away <= 1, head[..., 3], 0)
HEAD, FLAT = [Image.fromarray(x.round().astype('uint8'), 'RGBA') for x in (head, flat)]


def fitted(image, margin):  # a square with the head as wide as it fits
    side = right - left + 2 * margin
    x, y = (left + right - side) // 2, (top + bottom - side) // 2
    out = Image.new('RGBA', (side, side))
    out.paste(image, (-x, -y))
    return out


# The background without the head: where the head and its glow were, the colours around them, blended.
SCALE, X, Y = .7266, 140.3, 139.5  # where head.webp is in icon.jpg
whole = np.array(Image.open(HERE + 'icon.jpg').convert('RGB')).astype(float)
N = whole.shape[0]
at = np.linspace(0, N - 1, N)
place = lambda c, o: (c - o) / SCALE
there = nd.map_coordinates(solid.astype(float), np.meshgrid(place(at, Y), place(at, X), indexing='ij'), order=1) > .5
off = nd.distance_transform_edt(~there)
known = off > 60
blur = lambda x: nd.gaussian_filter(x, 70, truncate=8)
sums = blur(known.astype(float))
smooth = np.stack([blur(whole[..., i] * known) / np.maximum(sums, 1e-6) for i in range(3)], -1)
keep = np.clip((off - 25) / 45, 0, 1)[..., None]
# The picture is 80 of the 108 units, so that its lines show; the rest, only seen when the icon moves, mirrors it.
BACK = picture(np.pad(whole * keep + smooth * (1 - keep), [(round(N * 14 / 80),) * 2] * 2 + [(0, 0)], 'reflect'))

# Android's icon is 108 units wide and shows the 72 in the middle, cut to any shape. The head fills the
# circle, the smallest of those shapes, without touching its edge.
def circle(shape):  # the smallest one around it
    edge = np.argwhere(shape & ~nd.binary_erosion(shape)).astype(float)
    centre = edge.mean(0)
    for i in range(1, 20000):
        far = edge[np.argmax(((edge - centre)**2).sum(1))]
        centre += (far - centre) / (i + 1)
    return centre, np.sqrt(((edge - centre)**2).sum(1).max())


centre, radius = circle(solid)
CIRCLE = 34.6  # of 36


def layer(image, pixels, around=centre, unit=None):  # on the 108 units
    unit = unit or radius / CIRCLE  # pixels of the drawing in one unit
    half = 54 * unit
    big = Image.new('RGBA', (round(2 * half),) * 2)
    big.paste(image, (round(half - around[1]), round(half - around[0])))
    return big.resize((pixels, pixels), Image.LANCZOS)


# Themed icons: only its transparency counts, the system gives it its colour.
light = np.array(Image.open(HERE + 'mono.webp').convert('L')).astype(float)
light = np.clip((light - 40) / 175, 0, 1) * 255  # without the specks of its JPEG
MONO = Image.fromarray(np.dstack([np.zeros(light.shape + (3,)), light]).round().astype('uint8'), 'RGBA')
mono_centre, mono_radius = circle(light > 128)


def notification(image, pixels):  # Android's small icon in the status bar: 24 units, the drawing 23 of them
    image = image.crop(image.getbbox())
    side = round(max(image.size) * 24 / 23)
    out = Image.new('RGBA', (side, side))
    out.paste(image, ((side - image.width) // 2, (side - image.height) // 2))
    return out.resize((pixels, pixels), Image.LANCZOS)


def visible(pixels, shape, around=centre, unit=None):  # the 72 units, cut to a shape
    out = BACK.convert('RGBA').resize((1296, 1296), Image.LANCZOS)
    out.alpha_composite(layer(HEAD, 1296, around, unit))
    return cut(out.crop((216, 216, 1080, 1080)), pixels, shape)


def cut(out, pixels, shape):
    mask = Image.new('L', (1728, 1728))
    draw = ImageDraw.Draw(mask)
    if shape == 'round': draw.ellipse((8, 8, 1719, 1719), fill=255)
    elif shape == 'square': draw.rounded_rectangle((8, 8, 1719, 1719), 330, fill=255)
    else: draw.rectangle((0, 0, 1728, 1728), fill=255)
    out.putalpha(mask.resize(out.size, Image.LANCZOS))
    return out.resize((pixels, pixels), Image.LANCZOS)


middle = np.array([(top + bottom) / 2, (left + right) / 2])
wide = (right - left) / 66  # in squares, 3 units of room on each side

DENSITIES = (('mdpi', 1), ('hdpi', 1.5), ('xhdpi', 2), ('xxhdpi', 3), ('xxxhdpi', 4))
for name, scale in DENSITIES:
    whole_size, shown = round(108 * scale), round(48 * scale)
    for image, kind in ((layer(HEAD, whole_size), 'foreground'),
                        (layer(MONO, whole_size, mono_centre, mono_radius / CIRCLE), 'monochrome')):
        save(image, f'{APP}res/drawable-{name}/lemuroid_launcher_{kind}.webp', lossless=True, method=6)
    save(notification(MONO, round(24 * scale)), f'{APP}res/drawable-{name}/ic_lemuroid_tiny.webp', lossless=True, method=6)
    path = f'{APP}res/mipmap-{name}/lemuroid_launcher'
    save(BACK.resize((whole_size,) * 2, Image.LANCZOS), path + '_background.png', optimize=True)
    save(visible(shown, 'square', middle, wide), path + '.png', optimize=True)
    save(visible(shown, 'round'), path + '_round.png', optimize=True)
store = visible(512, 'full', middle, wide).convert('RGB')
IMAGES = ROOT + 'fastlane/metadata/android/en-US/images/'
save(store, APP + 'lemuroid_launcher-web.png', optimize=True)
save(store, IMAGES + 'icon.png', optimize=True)
save(visible(160, 'full', middle, wide).convert('RGB'), APP + 'res/mipmap-xhdpi/lemuroid_tv_channel.png', optimize=True)

# Banners: Android TV's home screen, Google Play's TV banner and feature graphic, and the picture of links to the website.
banner = Image.open(HERE + 'banner.jpg').convert('RGB')
W, H = banner.size
save(banner.resize((320, 180), Image.LANCZOS), APP + 'res/mipmap-xhdpi/ic_banner.png', optimize=True)
save(banner.resize((1280, 720), Image.LANCZOS), IMAGES + 'tvBanner.png', optimize=True)
tall = W * 500 / 1024
save(banner.resize((1024, 500), Image.LANCZOS, box=(0, (H - tall) / 2, W, (H + tall) / 2)), IMAGES + 'featureGraphic.png', optimize=True)
tall = W * 630 / 1200
save(banner.resize((1200, 630), Image.LANCZOS, box=(0, (H - tall) / 2, W, (H + tall) / 2)), ROOT + 'docs/assets/banner.jpg', quality=90)

# The website's: rounded, to go on its dark pages.
for name, pixels in (('favicon', 64), ('icon-192', 192), ('icon', 512)):
    save(visible(pixels, 'square', middle, wide), f'{ROOT}docs/assets/{name}.png', optimize=True)

# Debug and test builds: the picture is the 72 units that show. The face is the front layer, with shadows of its own.
RED = Image.open(HERE + 'debug.webp').convert('RGB')
side = RED.width
red = np.array(RED).astype(float)
eyes = nd.binary_fill_holes(nd.binary_opening(red.max(-1) < 110, iterations=6))
nose = nd.binary_fill_holes(nd.binary_opening((red[..., 1:].min(-1) > 80) & ~eyes, iterations=6))
face = eyes | nose
soft = lambda mask: np.clip(nd.gaussian_filter(mask.astype(float), 1.5) * 2 - 1, 0, 1) * 255
around = lambda image: np.pad(image, [(side // 4,) * 2] * 2 + [(0, 0)] * (image.ndim - 2)).round().astype('uint8')
off = nd.distance_transform_edt(~face)
known = off > 130  # past the picture's own shadows
sums = blur(known.astype(float))
smooth = np.stack([blur(red[..., i] * known) / np.maximum(sums, 1e-6) for i in range(3)], -1)
keep = np.clip((off - 100) / 100, 0, 1)[..., None]
RED_BACK = picture(nd.gaussian_filter(np.pad(red * keep + smooth * (1 - keep), [(side // 4,) * 2] * 2 + [(0, 0)], 'edge'), (12, 12, 0)))
shade = nd.gaussian_filter(np.roll(face, side // 50, 0).astype(float), side / 60) * 110
RED_FACE = Image.fromarray(around(np.dstack([np.zeros_like(red), shade])), 'RGBA')
RED_FACE.alpha_composite(Image.fromarray(around(np.dstack([red, soft(face)])), 'RGBA'))
marks = (eyes & (red.max(-1) > 128)) | (nose & (red[..., 1:].max(-1) < 70))  # what's drawn on the eyes and the nose
RED_MONO = Image.fromarray(around(np.dstack([np.zeros_like(red), np.clip(soft(face) - soft(marks), 0, 255)])), 'RGBA')


def red_icon(pixels, shape):
    whole = RED_BACK.convert('RGBA')
    whole.alpha_composite(RED_FACE)
    edge = side // 4
    return cut(whole.crop((edge, edge, edge + side, edge + side)).resize((864, 864), Image.LANCZOS), pixels, shape)


DEBUG = ROOT + 'android/modules/lemuroid-app/src/debug/res/'
for name, scale in DENSITIES:
    whole_size, shown = round(108 * scale), round(48 * scale)
    for image, kind in ((RED_FACE, 'foreground'), (RED_MONO, 'monochrome')):
        save(image.resize((whole_size,) * 2, Image.LANCZOS), f'{DEBUG}drawable-{name}/lemuroid_launcher_{kind}.webp', lossless=True, method=6)
    save(notification(RED_MONO, round(24 * scale)), f'{DEBUG}drawable-{name}/ic_lemuroid_tiny.webp', lossless=True, method=6)
    path = f'{DEBUG}mipmap-{name}/lemuroid_launcher'
    save(RED_BACK.resize((whole_size,) * 2, Image.LANCZOS), path + '_background.png', optimize=True)
    save(red_icon(shown, 'square'), path + '.png', optimize=True)
    save(red_icon(shown, 'round'), path + '_round.png', optimize=True)
save(red_icon(160, 'full').convert('RGB'), DEBUG + 'mipmap-xhdpi/lemuroid_tv_channel.png', optimize=True)
tv = RED_BACK.resize((320, 180), Image.LANCZOS, box=[side * x for x in (.25, .4, 1.25, .9625)]).convert('RGBA')
tv.alpha_composite(RED_FACE.resize((300, 300), Image.LANCZOS), (10, 0), (0, 66, 300, 246))
save(tv.convert('RGB'), DEBUG + 'mipmap-xhdpi/ic_banner.png', optimize=True)


def windows_icon(drawn, path):
    data = []
    for pixels in (16, 20, 24, 30, 32, 36, 40, 48, 60, 64, 72, 96, 128, 256):
        out = io.BytesIO()
        drawn(pixels).save(out, 'PNG', optimize=True)
        data.append((pixels, out.getvalue()))
    ico = struct.pack('<HHH', 0, 1, len(data))
    start = 6 + 16 * len(data)
    for pixels, png in data:
        ico += struct.pack('<BBBBHHII', pixels % 256, pixels % 256, 0, 0, 1, 32, len(png), start)
        start += len(png)
    with open(path, 'wb') as file:
        file.write(ico + b''.join(png for _, png in data))


# Windows and Linux: transparent, the head from side to side.
if os.path.isdir(ROOT + 'desktop'):
    def drawn(pixels):
        return (fitted(FLAT, 2) if pixels <= 48 else fitted(HEAD, 12)).resize((pixels, pixels), Image.LANCZOS)
    red_square = lambda pixels: red_icon(pixels, 'square')
    # About shows it at up to 630 (a 4K screen at 300%).
    save(drawn(630), ROOT + 'desktop/resources/app.png', optimize=True)
    save(red_square(630), ROOT + 'desktop/resources/app-test.png', optimize=True)
    windows_icon(drawn, ROOT + 'desktop/src/windows/neobandit.ico')
    windows_icon(red_square, ROOT + 'desktop/src/windows/neobandit-test.ico')

# The loading animation: the head without its eyes, which move (native/shared/src/loading says where they go).
still = FLAT.copy()
for x in (356, 667):
    ImageDraw.Draw(still).ellipse((x - 46, 624 - 48, x + 46, 624 + 48), fill=still.getpixel((x - 50, 624)))
still = still.crop((-8, 52, 1032, 972)).resize((416, 368), Image.LANCZOS)
save(still, APP + 'res/drawable-nodpi/loading_head.webp', quality=92, method=6)
if os.path.isdir(ROOT + 'desktop'): save(still, ROOT + 'desktop/resources/loading.png', optimize=True)
