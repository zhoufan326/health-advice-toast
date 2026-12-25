"""Build tray.ico from the first three-leaf logo. Notification app.ico is left unchanged."""
from __future__ import annotations

from pathlib import Path

from PIL import Image

SIZES = (16, 20, 24, 28, 32, 48, 64, 256)
ROOT = Path(__file__).resolve().parent.parent
TRAY_JPG = ROOT / "resources" / "tray-logo-source.jpg"
TRAY_SOURCE = ROOT / "resources" / "tray-logo-source.png"
TRAY_ICO = ROOT / "resources" / "tray.ico"


def is_background(r: int, g: int, b: int) -> bool:
    # 白底、浅灰阴影，以及贴边的发白毛边，都当作背景
    mx = max(r, g, b)
    mn = min(r, g, b)
    if mn > 200 and (mx - mn) < 36:
        return True
    if r > 228 and g > 228 and b > 228:
        return True
    # 叶片边缘被白底冲淡后，饱和度会明显下降
    return g > 210 and (g - r) < 28 and (g - b) < 36


def cut_out_logo(path: Path) -> Image.Image:
    src = Image.open(path).convert("RGB")
    width, height = src.size
    pixels = list(src.get_flattened_data())
    background = [False] * (width * height)
    stack: list[int] = []

    def try_push(x: int, y: int) -> None:
        index = y * width + x
        if background[index]:
            return
        r, g, b = pixels[index]
        if is_background(r, g, b):
            background[index] = True
            stack.append(index)

    for x in range(width):
        try_push(x, 0)
        try_push(x, height - 1)
    for y in range(height):
        try_push(0, y)
        try_push(width - 1, y)

    while stack:
        index = stack.pop()
        x = index % width
        y = index // width
        if x > 0:
            try_push(x - 1, y)
        if x + 1 < width:
            try_push(x + 1, y)
        if y > 0:
            try_push(x, y - 1)
        if y + 1 < height:
            try_push(x, y + 1)

    rgba = Image.new("RGBA", src.size, (0, 0, 0, 0))
    out = []
    for index, (r, g, b) in enumerate(pixels):
        if background[index]:
            out.append((0, 0, 0, 0))
        else:
            out.append((r, g, b, 255))
    rgba.putdata(out)
    return rgba


def crop_to_content(image: Image.Image, pad_ratio: float) -> Image.Image:
    bbox = image.getbbox()
    if bbox is None:
        return image
    cropped = image.crop(bbox)
    side = max(cropped.size)
    pad = max(1, int(side * pad_ratio))
    canvas_side = side + pad * 2
    canvas = Image.new("RGBA", (canvas_side, canvas_side), (0, 0, 0, 0))
    x = (canvas_side - cropped.size[0]) // 2
    y = (canvas_side - cropped.size[1]) // 2
    canvas.paste(cropped, (x, y), cropped)
    return canvas


def save_ico(image: Image.Image, path: Path) -> None:
    frames = [image.resize((size, size), Image.Resampling.LANCZOS) for size in SIZES]
    frames[-1].save(
        path,
        format="ICO",
        sizes=[(size, size) for size in SIZES],
        append_images=frames[:-1],
    )


def main() -> None:
    # 通知窗继续用现有 app.ico，这里只恢复初版三叶托盘 logo
    logo = crop_to_content(cut_out_logo(TRAY_JPG), pad_ratio=0.03)
    logo.save(TRAY_SOURCE)
    save_ico(logo, TRAY_ICO)
    print(f"Wrote {TRAY_ICO}")


if __name__ == "__main__":
    main()
