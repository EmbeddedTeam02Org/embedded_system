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
for name, hz, duration in (("warn",550,.18),("alarm",900,.64)):
    with wave.open(str(out/(name+".wav")),"wb") as w:
        w.setparams((1,2,48000,0,"NONE",""))
        for i in range(int(duration*48000)):
            t=i/48000
            phase=t%0.31
            gain=min(1,phase/.009,max(0,(.21-phase)/.009))
            w.writeframesraw(struct.pack("<h",round(3900*gain*math.sin(2*math.pi*hz*t))))
