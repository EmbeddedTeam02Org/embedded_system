"""Detect the warning tone and the team's danger track on the physical microphone."""
import argparse
import os
import signal
import subprocess
import time
import wave

import numpy as np

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--controller-log", help="Match audio only after its playback request")
args = parser.parse_args()
rate = 16000
chunk = 320
with wave.open("build/alarm.wav", "rb") as wav:
    assert (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) == (48000, 1, 2)
    # Average each three source samples to match the mono capture rate.
    raw = np.frombuffer(wav.readframes(5760), dtype="<i2")
    reference = raw.reshape(-1, 3).mean(axis=1)
reference -= reference.mean()
reference_norm = np.linalg.norm(reference)
history = np.zeros(len(reference) + chunk)
tone = np.exp(-2j * np.pi * 550 * np.arange(chunk) / rate)
requested = {}
streak = 0


def stop(*_):
    raise KeyboardInterrupt


signal.signal(signal.SIGTERM, stop)
log = open(args.controller_log) if args.controller_log else None
proc = subprocess.Popen(["arecord", "-q", "-D", os.environ["MIC"], "-t", "raw", "-f", "S16_LE",
                         "-r", str(rate), "-c", "1", "--period-time=20000", "--buffer-time=80000"],
                        stdout=subprocess.PIPE)
try:
    while True:
        data = proc.stdout.read(chunk * 2)
        if len(data) != chunk * 2:
            break
        now = time.clock_gettime_ns(time.CLOCK_BOOTTIME) // 1000000
        samples = np.frombuffer(data, dtype="<i2").astype(float)
        samples -= samples.mean()
        if log:
            for line in log.readlines():
                fields = line.split()
                if len(fields) == 2 and fields[0].isdigit() and fields[1] in ("play_request=warn", "play_request=danger"):
                    requested.setdefault(fields[1], int(fields[0]))
        rms = np.sqrt(np.mean(samples ** 2))
        amplitude = abs(samples @ tone) * 2 / chunk
        streak = streak + 1 if amplitude > max(12, rms * .8) else 0
        if streak == 2 and (not log or 0 <= now - 20 - requested.get("play_request=warn", -10000) <= 600):
            print(f"onset_end_ms={now - 20} hz=550 rms={rms:.1f} amplitude={amplitude:.1f}", flush=True)

        history[:-chunk] = history[chunk:]
        history[-chunk:] = samples
        danger = requested.get("play_request=danger")
        if log and danger is None:
            continue
        # Choose the best alignment of the first 120 ms of the actual WAV.
        dots = np.correlate(history, reference, "valid")
        energy = np.r_[0., np.cumsum(history ** 2)]
        norms = np.sqrt(np.maximum(1., energy[len(reference):] - energy[:-len(reference)]))
        scores = np.abs(dots) / (norms * reference_norm)
        offset = int(np.argmax(scores))
        onset = now - round((len(history) - offset) * 1000 / rate)
        if scores[offset] >= .30 and (not log or 0 <= onset - danger <= 600):
            print(f"music_onset_ms={onset} correlation={scores[offset]:.3f}", flush=True)
            break
        if log and now - danger > 750:
            print("No matching danger track onset in first 600 ms", flush=True)
            break
except KeyboardInterrupt:
    pass
finally:
    proc.terminate()
    proc.wait()
    if log:
        log.close()
