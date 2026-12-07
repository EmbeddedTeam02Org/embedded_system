"""Record one attempt on the selected input. The worker never receives the word."""
import os
from pathlib import Path
import string
import subprocess
import sys
import tempfile
import time
import wave

import numpy as np


def run():
    root = Path(os.environ["WHISPER_ROOT"])
    # An anonymous file also disappears if a stopped worker needs SIGKILL.
    with tempfile.TemporaryFile() as audio:
        fd = audio.fileno()
        path = f"/proc/self/fd/{fd}"
        start = time.monotonic()
        subprocess.run(
            ["arecord", "-q", "-D", os.environ["MIC"], "-t", "wav",
             "-f", "S16_LE", "-r", "16000", "-c", "1", "-d", "3", path],
            pass_fds=(fd,), check=True, timeout=4.5,
        )
        recorded = time.monotonic()
        print("recorded", flush=True)
        audio.seek(0)
        with wave.open(audio, "rb") as reader:
            pcm = np.frombuffer(reader.readframes(reader.getnframes()), dtype="<i2").astype(float)
        if len(pcm) != 48000:
            raise ValueError("incomplete microphone recording")
        pcm -= pcm.mean()
        # Five 20 ms blocks must exceed the AC noise floor.
        if np.count_nonzero(np.mean(pcm.reshape(-1, 320)**2, axis=1) > 140**2) < 5:
            print("result silence", flush=True)
            return
        proc = subprocess.run(
            [str(root/"build/bin/whisper-cli"), "-m", str(root/"models"/os.environ["WHISPER_MODEL"]),
             "-f", path, "-l", "en", "-nt", "-np"],
            pass_fds=(fd,), check=True, capture_output=True, text=True, timeout=15,
        )
        text = " ".join(proc.stdout.lower().split()).strip(string.punctuation+" ")
        print("result", text if text.isascii() and text.isalpha() else "unknown", flush=True)
        print(f"record={recorded-start:.3f}s infer={time.monotonic()-recorded:.3f}s", file=sys.stderr)


if __name__ == "__main__":
    run()
