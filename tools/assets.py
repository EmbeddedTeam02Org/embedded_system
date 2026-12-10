from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
import os
import math
import struct
import wave

out = Path("build")
out.mkdir(exist_ok=True)
# Rasterize only characters used in the LCD copy, using Noto's Korean face.
source = "".join(Path(p).read_text() for p in ("ui.c", "controller.c", "device_check.c"))
chars = sorted(set(chr(n) for n in range(32, 127)) | {c for c in source if ord(c) > 127})
font_dir = Path("/usr/share/fonts/opentype/noto")
font_file = os.getenv("LCD_FONT") or next((p for p in
    (font_dir/"NotoSansCJK-Medium.ttc", font_dir/"NotoSansCJK-Regular.ttc") if p.exists()), None)
if not font_file:
    raise SystemExit("Install fonts-noto-cjk or set LCD_FONT to a Korean font.")
font_index = int(os.getenv("LCD_FONT_INDEX", "1" if str(font_file).endswith(".ttc") else "0"))
with (out/"glyphs.h").open("w") as f:
    print("struct glyph {unsigned code, width, rows[32];};", file=f)
    for table, size, baseline in (("caption", 16, 18), ("body", 24, 26), ("headline", 30, 29)):
        font = ImageFont.truetype(str(font_file), size, index=font_index)
        print(f"static const struct glyph {table}[] = {{", file=f)
        for char in chars:
            im = Image.new("1", (32, 32))
            ImageDraw.Draw(im).text((0, baseline), char, 1, font=font, anchor="ls")
            rows = [sum(int(im.getpixel((x,y))) << x for x in range(32)) for y in range(32)]
            print("{%d,%d,{%s}}," % (ord(char), round(font.getlength(char)), ",".join(map(str,rows))), file=f)
        print("};", file=f)
    # Three large numerals for the 320 x 240 countdown. Pack each row MSB first.
    width, height = 120, 140
    font = ImageFont.truetype(str(font_file), 192, index=font_index)
    print(f"enum {{ DIGIT_WIDTH = {width}, DIGIT_HEIGHT = {height} }};", file=f)
    print("static const unsigned char digits_bitmap[3][DIGIT_HEIGHT][DIGIT_WIDTH/8] = {", file=f)
    for digit in "123":
        left, top, right, bottom = font.getbbox(digit)
        glyph = Image.new("L", (right-left, bottom-top))
        ImageDraw.Draw(glyph).text((-left, -top), digit, fill=255, font=font)
        glyph = glyph.crop(glyph.getbbox())
        scale = min(width/glyph.width, height/glyph.height)
        glyph = glyph.resize((round(glyph.width*scale), round(glyph.height*scale)), Image.Resampling.LANCZOS)
        canvas = Image.new("L", (width, height))
        canvas.paste(glyph, ((width-glyph.width)//2, (height-glyph.height)//2))
        data = canvas.point(lambda value: 255 if value >= 128 else 0, mode="1").tobytes()
        print("{", file=f)
        for i in range(0, len(data), width//8):
            print("{" + ",".join(map(str, data[i:i+width//8])) + "},", file=f)
        print("},", file=f)
    print("};", file=f)
with wave.open(str(out/"warn.wav"), "wb") as w:
    w.setparams((1, 2, 48000, 0, "NONE", ""))
    for i in range(int(.52 * 48000)):
        t = i / 48000
        phase = t if t < .32 else t - .32
        gain = max(0, min(1, phase / .009, (.20 - phase) / .009))
        w.writeframesraw(struct.pack("<h", round(7800 * gain * math.sin(2 * math.pi * 550 * t))))
