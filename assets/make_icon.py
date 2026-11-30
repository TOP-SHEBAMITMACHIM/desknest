"""Draws the app icon (assets/app.ico + assets/icon.png).

A dark slate rounded square with a thin light rim, holding a yellow
Windows-style folder: the floating-folder bubble itself. The background around
the square is transparent. Each size is rendered at 8x and downsampled.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).parent
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(len(a)))


def vgradient(size, box, top, bottom, radius):
    """A vertical gradient clipped to a rounded rectangle."""
    w, h = size
    grad = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(grad)
    y0, y1 = int(box[1]), int(box[3])
    for y in range(h):
        t = 0 if y <= y0 else 1 if y >= y1 else (y - y0) / max(1, y1 - y0)
        d.line([(0, y), (w, y)], fill=lerp(top, bottom, t))
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, radius=radius, fill=255)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.paste(grad, (0, 0), mask)
    return out


def render(px):
    S = px * 8
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    small = px <= 24
    m = S * (0.02 if small else 0.05)
    box = (m, m, S - m, S - m)
    side = box[2] - box[0]
    radius = side * 0.24

    if not small:  # soft shadow under the square
        sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle((box[0], box[1] + S * 0.015, box[2], box[3] + S * 0.015), radius=radius, fill=(0, 0, 0, 90))
        img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(S * 0.02)))

    # Dark slate square, a little lighter at the top.
    img.alpha_composite(vgradient((S, S), box, (52, 70, 92, 255), (30, 42, 58, 255), radius))
    # Thin light rim.
    rim = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle(box, radius=radius, outline=(200, 215, 235, 120), width=max(1, int(S * (0.03 if small else 0.012))))
    img.alpha_composite(rim)

    # Yellow folder, Windows 11 style: a darker back with a tab, a lighter front.
    fw = side * (0.66 if small else 0.58)
    fh = fw * 0.78
    fx = box[0] + (side - fw) / 2
    fy = box[1] + (side - fh) / 2 + side * 0.01
    r = fw * 0.07
    back = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd = ImageDraw.Draw(back)
    tab_w, tab_h = fw * 0.42, fh * 0.16
    bd.rounded_rectangle((fx, fy, fx + tab_w, fy + tab_h * 2), radius=r, fill=(232, 160, 32, 255))
    bd.rounded_rectangle((fx, fy + tab_h, fx + fw, fy + fh), radius=r, fill=(232, 160, 32, 255))
    img.alpha_composite(back)
    front_box = (fx, fy + fh * 0.28, fx + fw, fy + fh)
    img.alpha_composite(vgradient((S, S), front_box, (255, 222, 110, 255), (250, 190, 50, 255), r))
    if not small:  # a faint highlight line along the front's top edge
        hl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(hl).rounded_rectangle((fx + r, front_box[1] + S * 0.004, fx + fw - r, front_box[1] + S * 0.012), radius=S * 0.004, fill=(255, 245, 200, 160))
        img.alpha_composite(hl)
    return img.resize((px, px), Image.LANCZOS)


def main():
    images = [render(s) for s in SIZES]
    images[-1].save(HERE / "app.ico", format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[:-1])
    render(512).save(HERE / "icon.png")
    print("wrote", HERE / "app.ico", HERE / "icon.png")


if __name__ == "__main__":
    main()
