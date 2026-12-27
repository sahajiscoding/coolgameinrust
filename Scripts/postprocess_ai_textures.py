#!/usr/bin/env python3
"""Convert AI-generated source images into game textures (requires Pillow).

Reads Content/SourceTexturesAI/*.jpg and writes final textures into
Content/SourceTextures/ (imported by Scripts/GenerateNeonCity.py):

  facade_glass.jpg   -> T_FacadeA_D.png + derived emissive T_FacadeA_E.png
  facade_brick.jpg   -> T_FacadeB_D.png + emissive
  facade_concrete.jpg-> T_FacadeC_D.png + emissive
  facade_stone.jpg   -> T_FacadeD_D.png + emissive
  asphalt.jpg        -> T_Asphalt.png (seamless) and T_Road.png (512x2048,
                        photo asphalt with aligned markings drawn on top)
  concrete.jpg       -> T_Concrete.png (seamless)
  grass.jpg          -> T_Grass.png (seamless)
  roof.jpg           -> T_Roof.png (seamless)
  appicon.jpg        -> launcher/build/icon.png + icon.ico

Emissive maps are derived from the diffuse: pixels that look like lit
interiors (bright + warm) become emissive, everything else goes black —
so photographed windows glow in the same places at night.

Run AFTER Scripts/generate_assets.py if you regenerate the procedural set.
Usage:  pip install pillow && python3 Scripts/postprocess_ai_textures.py
"""
import os
import random

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Content", "SourceTexturesAI")
TEX = os.path.join(ROOT, "Content", "SourceTextures")
BUILD = os.path.join(ROOT, "launcher", "build")


def center_crop_square(img, size=1024):
    w, h = img.size
    s = min(w, h)
    img = img.crop(((w - s) // 2, (h - s) // 2, (w + s) // 2, (h + s) // 2))
    return img.resize((size, size), Image.LANCZOS)


def make_seamless(img):
    """Mirror-tile a square texture so it wraps seamlessly on both axes."""
    w, h = img.size
    quad = img.crop((0, 0, w // 2, h // 2))
    out = Image.new(img.mode, (w, h))
    out.paste(quad, (0, 0))
    out.paste(quad.transpose(Image.FLIP_LEFT_RIGHT), (w // 2, 0))
    out.paste(quad.transpose(Image.FLIP_TOP_BOTTOM), (0, h // 2))
    out.paste(quad.transpose(Image.FLIP_LEFT_RIGHT).transpose(Image.FLIP_TOP_BOTTOM), (w // 2, h // 2))
    return out


def derive_emissive(img, lum_start=152):
    """Lit-window mask from a diffuse facade photo -> emissive map."""
    px = img.load()
    w, h = img.size
    out = Image.new("RGB", (w, h), (0, 0, 0))
    op = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y][:3]
            lum = (r + g + b) / 3.0
            warm = r - b
            glow = 0.0
            if warm > 20:
                glow = min(1.0, (lum - lum_start) / 88.0) * min(1.0, (warm - 12) / 55.0)
            elif b > r + 25 and lum > 190:
                glow = 0.3 * min(1.0, (lum - 185) / 65.0)
            if glow > 0.02:
                f = glow * 1.25
                op[x, y] = (min(255, int(r * f)), min(255, int(g * f)), min(255, int(b * f)))
    return out


def build_road(asphalt_img):
    """512x2048 road: photo asphalt + tyre polish + aligned markings."""
    base = asphalt_img.resize((512, 2048), Image.LANCZOS).convert("RGBA")
    overlay = Image.new("RGBA", (512, 2048), (0, 0, 0, 0))
    d = ImageDraw.Draw(overlay)
    for (x0, x1) in [(64, 168), (344, 448), (196, 240), (272, 316)]:
        d.rectangle([x0, 0, x1, 2048], fill=(8, 8, 10, 64))
    overlay = overlay.filter(ImageFilter.GaussianBlur(8))
    base = Image.alpha_composite(base, overlay).convert("RGB")
    d = ImageDraw.Draw(base)
    d.rectangle([24, 0, 36, 2048], fill=(205, 208, 210))
    d.rectangle([476, 0, 488, 2048], fill=(205, 208, 210))
    d.rectangle([242, 0, 254, 2048], fill=(216, 174, 54))
    d.rectangle([258, 0, 270, 2048], fill=(216, 174, 54))
    for y in range(0, 2048, 256):
        d.rectangle([122, y, 132, y + 104], fill=(208, 210, 212))
        d.rectangle([380, y + 128, 390, y + 232], fill=(208, 210, 212))
    # paint wear: knock asphalt-coloured chips out of the markings
    rng = random.Random(9)
    px = base.load()
    paint_bands = [(20, 40), (118, 136), (238, 274), (376, 394), (472, 492)]
    for _ in range(9000):
        if rng.random() < 0.75:
            x0, x1 = paint_bands[rng.randrange(len(paint_bands))]
            x = rng.randint(x0, x1)
        else:
            x = rng.randint(0, 511)
        y = rng.randint(0, 2047)
        px[x, y] = (rng.randint(40, 60), rng.randint(42, 62), rng.randint(44, 66))
    return base


def main():
    os.makedirs(TEX, exist_ok=True)
    facades = [
        ("facade_glass.jpg", "A"),
        ("facade_brick.jpg", "B"),
        ("facade_concrete.jpg", "C"),
        ("facade_stone.jpg", "D"),
    ]
    for fname, letter in facades:
        src = os.path.join(RAW, fname)
        if not os.path.exists(src):
            print("skip (missing):", fname)
            continue
        img = center_crop_square(Image.open(src).convert("RGB"), 1024)
        img.save(os.path.join(TEX, "T_Facade%s_D.png" % letter))
        lum0 = 186 if fname == "facade_stone.jpg" else 152
        derive_emissive(img, lum0).save(os.path.join(TEX, "T_Facade%s_E.png" % letter))
        print("facade", letter, "done")

    asphalt_src = os.path.join(RAW, "asphalt.jpg")
    if os.path.exists(asphalt_src):
        asphalt = Image.open(asphalt_src).convert("RGB")
        make_seamless(center_crop_square(asphalt, 1024)).save(os.path.join(TEX, "T_Asphalt.png"))
        build_road(asphalt).save(os.path.join(TEX, "T_Road.png"))
        print("asphalt + road done")

    for fname, out_name in [("concrete.jpg", "T_Concrete.png"),
                            ("grass.jpg", "T_Grass.png"),
                            ("roof.jpg", "T_Roof.png")]:
        src = os.path.join(RAW, fname)
        if not os.path.exists(src):
            print("skip (missing):", fname)
            continue
        make_seamless(center_crop_square(Image.open(src).convert("RGB"), 1024)).save(
            os.path.join(TEX, out_name))
        print(out_name, "done")

    icon_src = os.path.join(RAW, "appicon.jpg")
    if os.path.exists(icon_src):
        icon = center_crop_square(Image.open(icon_src).convert("RGB"), 512)
        icon.save(os.path.join(BUILD, "icon.png"))
        icon.save(os.path.join(BUILD, "icon.ico"),
                  format="ICO", sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (16, 16)])
        print("launcher icon done")

    print("All textures written to", TEX)


if __name__ == "__main__":
    main()
