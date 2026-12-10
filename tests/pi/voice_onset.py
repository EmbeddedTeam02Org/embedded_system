"""Physical LCD-to-microphone onset check. Run from the repo with app stopped and settings exported."""
import ctypes
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import wave
import numpy as np

def read_wav(path):
    with wave.open(str(path)) as f:
        assert f.getframerate()==16000 and f.getnchannels()==1
        return np.frombuffer(f.readframes(f.getnframes()),"<i2").astype(float)

def ms():
    return time.clock_gettime_ns(time.CLOCK_BOOTTIME)/1e6

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    subprocess.run(["cc","-shared","-fPIC","-O2","hw.c","ui.c","-o",str(root/"lcd.so")],check=True)
    lcd=ctypes.CDLL(str(root/"lcd.so"))
    stimulus=root/"word.wav"
    subprocess.run(["ffmpeg","-loglevel","error","-f","lavfi","-i","flite=text=water:voice=slt",
                    "-ar","16000","-ac","1",str(stimulus)],check=True)
    x=read_wav(stimulus)
    # Keep 2 ms before the first active sample, discard the synthesizer's leading pause.
    x=x[max(0,np.flatnonzero(abs(x)>64)[0]-32):]
    x=np.round(x*14500/max(abs(x))).astype("<i2")
    with wave.open(str(stimulus),"wb") as w:
        w.setparams((1,2,16000,0,"NONE",""));w.writeframes(x.tobytes())

    # Inspect this test attempt's anonymous input, then exec the real Whisper CLI.
    adapter=root/"inspect-audio"
    adapter.write_text("#!/usr/bin/python3\nimport os,sys,shutil\n"
        "shutil.copyfile(sys.argv[sys.argv.index('-f')+1],os.environ['CAPTURE'])\n"
        "cli=os.environ['REAL_WHISPER'];os.execv(cli,[cli,*sys.argv[1:]])\n")
    adapter.chmod(0o755)
    recording=root/"capture.wav"
    env={**os.environ,"REAL_WHISPER":os.environ["WHISPER_CLI"],"WHISPER_CLI":str(adapter),"CAPTURE":str(recording)}
    def show(status):
        lcd.screen("음성 미션".encode(),b"water",status.encode(),b"",2)
    lcd.board_open()
    try:
        show("마이크 준비 중")
        with subprocess.Popen(["build/voice"],stdout=subprocess.PIPE,text=True,env=env) as p:
            assert p.stdout.readline().strip()=="recording"
            ready=ms()
            show("녹음 중")
            displayed=ms()
            subprocess.run(["aplay","-q","-D",os.environ["SPEAKER"],"--period-time=5000",
                            "--buffer-time=20000",str(stimulus)],check=True)
            out,_=p.communicate(timeout=20)
            assert p.returncode==0
    finally:
        lcd.board_close()
    y=read_wav(recording)
    # Match the first 120 ms separately from the next 120 ms; unrelated matches
    # at different lags do not establish that the onset survived.
    def scores(start,count):
        a=x[start:start+count].astype(float);a-=a.mean()
        part=y[start:start+count+8000]
        windows=np.lib.stride_tricks.sliding_window_view(part,count)
        corr=np.correlate(part,a,"valid")
        energy=np.sum(windows**2,axis=1)-np.sum(windows,axis=1)**2/count
        return corr/np.sqrt(np.maximum(energy,1)*sum(a*a))
    # Estimate delay using the complete word and evaluate independent portions
    # at that same delay, allowing 1 ms for sample-clock / filter differences.
    full=scores(0,min(len(x),8000))
    lag=int(np.argmax(abs(full)))
    def aligned(start):
        portion=scores(start,1920)
        return float(np.max(abs(portion[max(0,lag-16):lag+17])))
    first,following=aligned(0),aligned(1920)
    print(f"ready_to_LCD_ms={displayed-ready:.1f} lag_from_capture_start_ms={lag/16:.1f} "
          f"correlation(full/first120ms/next120ms)={full[lag]:.3f}/{first:.3f}/{following:.3f}; {out.strip()}")
    if min(abs(full[lag]),first,following)<.25:
        sys.exit("Acoustic match inconclusive")
