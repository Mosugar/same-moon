"""Same moon: runs moon.c frame by frame and adds the HUD and the code."""
import os
import subprocess
import sys
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from pygments import lex
from pygments.lexers import CLexer
from pygments.token import Token

HERE = Path(__file__).resolve().parent
FONTS = HERE / "fonts"
W, H, FPS, SECONDS = 1080, 1920, 30, 20
VIEW = 1200                                     # the film, above the code
SCENES = [(0, "paris, 23:47"), (3.0, "paris · a message"), (5.2, "paris · the window"),
          (8.6, "casablanca, 23:47"), (10.4, "casablanca · typing"),
          (13.4, "casablanca · the window"), (15.6, "same moon")]
SPLIT, WORDS = 15.6, 16.8


def build():
    src, exe = HERE / "moon.c", HERE / "moon"
    if exe.exists() and exe.stat().st_mtime > src.stat().st_mtime:
        return exe
    for extra in (["-march=native"], ["-mcpu=native"], []):
        cmd = ["cc", "-O3", "-ffast-math", str(src), "-o", str(exe), "-lm"]
        if subprocess.run(cmd + extra, capture_output=True).returncode == 0:
            return exe
    sys.exit("could not compile moon.c")


FILM = subprocess.Popen([str(build())], stdin=subprocess.PIPE,
                        stdout=subprocess.PIPE)


def film(t):
    FILM.stdin.write(f"{t}\n".encode())
    FILM.stdin.flush()
    raw = FILM.stdout.read(W * VIEW * 3 + 4)
    img = np.frombuffer(raw[:-4], np.uint8).reshape(VIEW, W, 3)
    return img, int.from_bytes(raw[-4:], "little")


# ---------- the look: soft glow, a vignette, a fade in and out ----------
yy, xx = np.mgrid[0:VIEW, 0:W]
VIGNETTE = np.clip(1.2 - 0.6 * np.hypot((xx - W / 2) / W, (yy - VIEW / 2) / VIEW),
                   0, 1)[..., None].astype(np.float32)


def look(img, t):
    small = cv2.resize(img, (W // 4, VIEW // 4), interpolation=cv2.INTER_AREA)
    bright = cv2.subtract(small, np.full_like(small, 150))
    halo = cv2.GaussianBlur(bright, (0, 0), 6)
    img = cv2.add(img, cv2.resize(halo, (W, VIEW)) * 2)
    dip = min(t / 0.4, (SECONDS - t) / 0.5, 1)
    if abs(t - SPLIT) < 0.12:                      # a blink at the cut
        dip *= abs(t - SPLIT) / 0.12
    img = (img * VIGNETTE * max(dip, 0)).astype(np.uint8)
    if t >= SPLIT:                                 # the seam between the cities
        img[VIEW // 2 - 2:VIEW // 2 + 2] = 0
    return img


MONO = ImageFont.truetype(FONTS / "JetBrainsMono-Regular.ttf", 24)
BOLD = ImageFont.truetype(FONTS / "JetBrainsMono-Bold.ttf", 24)
BIG = ImageFont.truetype(FONTS / "JetBrainsMono-Regular.ttf", 46)


def hud(img, t, triangles):
    scene = [name for start, name in SCENES if t >= start][-1]
    pic = Image.fromarray(img)
    pen = ImageDraw.Draw(pic)
    pen.text((W - 40, 44), f"t {t:05.2f}s", (235, 235, 240), MONO, anchor="rm")
    pen.ellipse((W - 205, 38, W - 193, 50), fill=(255, 110, 110))
    pen.text((40, VIEW - 128), "@mosugar.dev", (235, 235, 240), MONO)
    pen.text((40, VIEW - 94), scene,
             (215, 215, 222), MONO)
    pen.text((40, VIEW - 60), f"triangles {triangles:,}", (170, 170, 180), MONO)
    if t > WORDS:                                  # the last words
        a = int(255 * min((t - WORDS) / 0.8, 1))
        layer = Image.new("RGBA", pic.size)
        box = (W / 2 - 170, VIEW / 2 - 36, W / 2 + 170, VIEW / 2 + 36)
        ImageDraw.Draw(layer).rounded_rectangle(box, 10, (0, 0, 0, a * 3 // 5))
        ImageDraw.Draw(layer).text((W / 2, VIEW / 2), "same moon.",
                                   (255, 250, 235, a), BIG, anchor="mm")
        pic = Image.alpha_composite(pic.convert("RGBA"), layer).convert("RGB")
    return np.asarray(pic)


# ---------- the code, scrolling under the film ----------
COLORS = {Token.Keyword: (255, 121, 148), Token.Comment: (112, 120, 138),
          Token.Literal.String: (166, 218, 149),
          Token.Literal.Number: (245, 190, 120),
          Token.Name.Function: (130, 190, 255), Token.Operator: (150, 205, 225)}


def code_image():
    lines = (HERE / "moon.c").read_text().split("\n")
    start = next(i for i, s in enumerate(lines) if "the two of them" in s)
    lines = lines[start:start + 170]
    adv = MONO.getlength("0")
    img = Image.new("RGB", (W, 37 * len(lines) + 37))
    pen = ImageDraw.Draw(img)
    row = col = 0
    for i in range(len(lines)):
        pen.text((44, i * 37), f"{start + i + 1:>3}", (70, 76, 92), MONO)
    for kind, text in lex("\n".join(lines), CLexer(stripnl=False)):
        color = next((c for k, c in COLORS.items() if kind in k), (222, 226, 235))
        for part in text.splitlines(keepends=True):
            body = part.rstrip("\n")
            pen.text((112 + col * adv, row * 37), body, color, MONO)
            col += len(body)
            if part.endswith("\n"):
                row, col = row + 1, 0
    return np.asarray(img)


CODE = code_image()
BAR = Image.new("RGB", (W, 46), (18, 20, 30))
pen = ImageDraw.Draw(BAR)
pen.text((44, 23), "moon.c", (225, 228, 238), BOLD, anchor="lm")
pen.text((W - 44, 23), "running · 30 fps", (150, 156, 175), MONO, anchor="rm")
pen.ellipse((W - 268, 17, W - 256, 29), fill=(255, 110, 110))
BAR = np.asarray(BAR)
FADE = np.ones((H - VIEW - 46, 1, 1))
FADE[:40, 0, 0] = np.linspace(0, 1, 40)
FADE[-160:, 0, 0] = np.linspace(1, 0, 160)


def page(t):
    img, tris = film(t)
    out = np.zeros((H, W, 3), np.uint8)
    out[:VIEW] = hud(look(img, t), t, tris)
    out[VIEW:VIEW + 46] = BAR
    h = H - VIEW - 46
    y = t / SECONDS * (len(CODE) - h - 2)
    crop = CODE[int(y):int(y) + h].astype(np.float32)
    band = slice(h // 2 - 18, h // 2 + 19)
    crop[band] = np.maximum(crop[band], (26, 29, 44))
    out[VIEW + 46:] = (crop * FADE).astype(np.uint8)
    return out


if __name__ == "__main__":
    stills = [float(a) for a in sys.argv[1:]]
    if stills:
        for t in stills:
            Image.fromarray(page(t)).save(HERE / f"still_{t:g}.png")
        sys.exit()
    (HERE / "export").mkdir(exist_ok=True)
    seg = os.environ.get("FRAMES")
    i0, i1 = map(int, seg.split(":")) if seg else (0, FPS * SECONDS)
    name = f"part_{i0:04d}.mp4" if seg else "same-moon.mp4"
    enc = subprocess.Popen(
        ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt",
         "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-", "-c:v",
         "libx264", "-crf", "17", "-pix_fmt", "yuv420p", "-movflags",
         "+faststart", str(HERE / "export" / name)],
        stdin=subprocess.PIPE)
    for i in range(i0, i1):
        enc.stdin.write(page(i / FPS).tobytes())
    enc.stdin.close()
    enc.wait()
    print("saved export/" + name)
