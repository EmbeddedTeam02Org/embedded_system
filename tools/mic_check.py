from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import subprocess
import tempfile
import wave
import numpy as np

root = Path(os.getenv("WHISPER_ROOT", Path.home()/"96/whisper11130943/whisper.cpp"))
def capture(card):
    with tempfile.TemporaryDirectory() as tmp:
        wav=Path(tmp)/"mic.wav"
        subprocess.run(["arecord","-q","-D",f"plughw:CARD={card},DEV=0","-f","S16_LE","-r","16000","-c","1","-d","5",str(wav)],check=True,timeout=8)
        with wave.open(str(wav)) as reader:
            pcm=np.frombuffer(reader.readframes(reader.getnframes()),dtype="<i2").astype(float)
        print(card,"peak",abs(pcm).max(),"rms",round(np.mean(pcm**2)**.5),flush=True)
        if np.max(abs(pcm))>150:
            proc=subprocess.run([os.getenv("WHISPER_CLI",str(root/"build/bin/whisper-cli")),"-m",os.getenv("WHISPER_MODEL_PATH",str(root/"models/ggml-tiny.bin")),"-f",str(wav),"-l","en","-nt","-np"],capture_output=True,text=True,timeout=30)
            print(card,repr(proc.stdout.strip()),flush=True)
with ThreadPoolExecutor(2) as pool:
    list(pool.map(capture,["Audio","Device"]))
