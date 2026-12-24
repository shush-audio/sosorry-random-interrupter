"""Render SoSorry's robot mascot as a Windows icon and a README image."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)


def robot(size):
    aa = 4
    image = Image.new("RGBA", (size * aa,) * 2)
    draw = ImageDraw.Draw(image)
    scale = size * aa / 64
    box = lambda coords: tuple(round(v * scale) for v in coords)
    width = lambda v: max(1, round(v * scale))
    outline = "#203c4a"
    draw.line(box((32, 8, 32, 22)), fill=outline, width=width(5))
    draw.ellipse(box((26, 3, 38, 15)), fill="#c8452c")
    draw.rounded_rectangle(box((6, 17, 58, 60)), radius=width(11),
                           fill="#bbdae4", outline=outline, width=width(4))
    if size >= 40:
        draw.line(box((16, 22, 47, 22)), fill="#eaf5f8", width=width(2))
    for x in (22, 42):
        draw.ellipse(box((x - 7, 25, x + 7, 41)), fill="#ffffff",
                     outline=outline, width=width(2.6))
        draw.ellipse(box((x - 2, 31, x + 4, 38)), fill=outline)
    draw.arc(box((24, 38, 40, 51)), start=18, end=162,
             fill=outline, width=width(3.5))
    return image.resize((size, size), Image.Resampling.LANCZOS)


def main():
    import io
    import struct

    entries = []
    for size in SIZES:
        buf = io.BytesIO()
        robot(size).save(buf, format="ICO", sizes=[(size, size)], bitmap_format="bmp")
        entries.append((size, buf.getvalue()[22:]))
    offset = 6 + 16 * len(entries)
    with (ROOT / "resources/SoSorry.ico").open("wb") as target:
        target.write(struct.pack("<HHH", 0, 1, len(entries)))
        for size, body in entries:
            target.write(struct.pack("<BBBBHHII", size % 256, size % 256,
                                     0, 0, 1, 32, len(body), offset))
            offset += len(body)
        for _, body in entries:
            target.write(body)
    robot(256).save(ROOT / "docs/robot-icon.png")


if __name__ == "__main__":
    main()
