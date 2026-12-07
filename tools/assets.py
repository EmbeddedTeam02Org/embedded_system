from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
import math
import struct
import wave

out = Path("build")
out.mkdir(exist_ok=True)
font = ImageFont.truetype("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 25, index=1)
chars = sorted(set(chr(n) for n in range(32,127)) | set("시작설정수학음성미션감중경보주의정상선택홈확인완료얼굴없관측대기위험녹다시입력정답오류초록노랑빨강종료돌아가기지움왼쪽키누르세요실패저장×←↑↓→"))
with (out/"glyphs.h").open("w") as f:
    print("static const struct glyph {unsigned code, width, rows[32];} glyphs[] = {", file=f)
    for char in chars:
        im = Image.new("1", (32,32))
        ImageDraw.Draw(im).text((0,24),char,1,font=font,anchor="ls")
        rows = [sum(int(im.getpixel((x,y))) << x for x in range(32)) for y in range(32)]
        print("{%d,%d,{%s}}," % (ord(char),round(font.getlength(char)),",".join(map(str,rows))),file=f)
    print("};",file=f)
for name, hz, duration in (("warn",550,.18),("alarm",900,.64)):
    with wave.open(str(out/(name+".wav")),"wb") as w:
        w.setparams((1,2,48000,0,"NONE",""))
        for i in range(int(duration*48000)):
            t=i/48000
            phase=t%0.31
            gain=min(1,phase/.009,max(0,(.21-phase)/.009))
            w.writeframesraw(struct.pack("<h",round(3900*gain*math.sin(2*math.pi*hz*t))))
