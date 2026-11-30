"""Draws the Floating Folders app icon (assets/app.ico + assets/icon.png).

An Android-launcher style folder: a blue-violet gradient squircle holding a
frosted plate with four colourful app tiles. Each icon size is rendered at 8x
and downsampled, so small sizes stay crisp.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).parent
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
TILE_COLORS = [(255, 107, 107), (255, 194, 75), (46, 211, 183), (79, 195, 247)]


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def rounded_mask(size, box, radius):
    m = Image.new("L", (size, size), 0)
    ImageDraw.Draw(m).rounded_rectangle(box, radius=radius, fill=255)
    return m


def render(px):
    S = px * 8
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    small = px <= 24
    margin = S * (0.03 if small else 0.06)
    box = (margin, margin, S - margin, S - margin)
    radius = (S - 2 * margin) * 0.26

    # Soft shadow (only where there's room for it).
    if not small:
        sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle((box[0], box[1] + S * 0.02, box[2], box[3] + S * 0.02), radius=radius, fill=(20, 20, 60, 110))
        img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(S * 0.025)))

    # Gradient squircle.
    grad = Image.new("RGBA", (S, S))
    top, bottom = (86, 140, 255), (142, 84, 255)
    gd = ImageDraw.Draw(grad)
    for y in range(S):
        gd.line([(0, y), (S, y)], fill=lerp(top, bottom, y / S) + (255,))
    img.paste(grad, (0, 0), rounded_mask(S, box, radius))

    # Gloss on the upper half.
    gloss = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(gloss).rounded_rectangle((box[0], box[1], box[2], box[1] + (box[3] - box[1]) * 0.5), radius=radius, fill=(255, 255, 255, 26))
    img.alpha_composite(gloss.filter(ImageFilter.GaussianBlur(S * 0.01)))

    # Frosted plate + 2x2 tiles.
    inner = (box[2] - box[0])
    pad = inner * (0.17 if small else 0.2)
    plate = (box[0] + pad, box[1] + pad, box[2] - pad, box[3] - pad)
    pw = plate[2] - plate[0]
    if not small:
        layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(layer).rounded_rectangle(plate, radius=pw * 0.24, fill=(255, 255, 255, 70), outline=(255, 255, 255, 120), width=max(1, int(S * 0.006)))
        img.alpha_composite(layer)
    gap = pw * (0.12 if small else 0.1)
    inset = pw * (0.0 if small else 0.12)
    cell = (pw - 2 * inset - gap) / 2
    tiles = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    shine = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(tiles)
    ds = ImageDraw.Draw(shine)
    for i, col in enumerate(TILE_COLORS):
        r, c = divmod(i, 2)
        x = plate[0] + inset + c * (cell + gap)
        y = plate[1] + inset + r * (cell + gap)
        d.rounded_rectangle((x, y, x + cell, y + cell), radius=cell * 0.3, fill=col + (255,))
        if not small:  # soft shine on the top half of each tile (blended, not punched)
            ds.rounded_rectangle((x, y, x + cell, y + cell * 0.5), radius=cell * 0.3, fill=(255, 255, 255, 45))
    img.alpha_composite(tiles)
    img.alpha_composite(shine)
    return img.resize((px, px), Image.LANCZOS)


def main():
    images = [render(s) for s in SIZES]
    big = images[-1]
    big.save(HERE / "app.ico", format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[:-1])
    render(512).save(HERE / "icon.png")
    print("wrote", HERE / "app.ico", HERE / "icon.png")


if __name__ == "__main__":
    main()
