"""Measure tone arrival on the identified physical mic; discard PCM after each block."""
import os
import signal
import subprocess
import sys
import time
import numpy as np

rate=16000
chunk=320
proc=subprocess.Popen(["arecord","-q","-D",os.environ["MIC"],"-t","raw","-f","S16_LE",
    "-r",str(rate),"-c","1","--period-time=20000","--buffer-time=80000"],stdout=subprocess.PIPE)
def stop(*_): raise KeyboardInterrupt
signal.signal(signal.SIGTERM,stop)
ref={f:np.exp(-2j*np.pi*f*np.arange(chunk)/rate) for f in (550,900)}
streak={f:0 for f in ref}
try:
    while True:
        data=proc.stdout.read(chunk*2)
        if len(data)!=chunk*2:break
        t=time.clock_gettime_ns(time.CLOCK_BOOTTIME)//1000000
        x=np.frombuffer(data,dtype="<i2").astype(float)
        x-=x.mean()
        rms=np.mean(x*x)**.5
        for f in ref:
            amplitude=abs(x@ref[f])*2/chunk
            streak[f]=streak[f]+1 if amplitude>12 and amplitude>rms*.8 else 0
            if streak[f]==2:
                print(f"onset_end_ms={t-20} hz={f} rms={rms:.1f} amplitude={amplitude:.1f}",flush=True)
                if f==900: sys.exit(0)
except KeyboardInterrupt: pass
finally:
    proc.terminate()
    proc.wait()
