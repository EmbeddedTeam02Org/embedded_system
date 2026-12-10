"""Compare every accepted result, including exact cutoff and stale deliveries."""
import os
import random
import subprocess
from reference_window import Window

os.environ.update(WINDOW_MS="10000", MIN_VALID_MS="5000", FRESH_MS="500", WARN_PERCENT="30", DANGER_PERCENT="60")
rows=[]
expected=[]
ref=Window()
seq=stamp=0
level,valid,shut=-2,0,0
def frame(n,t,done,arrival,face,l,r):
    global seq,stamp,level,valid,shut
    rows.append(f"{n} {t} {done} {arrival} {face} {l} {r}")
    accept=n>seq and t>stamp and t<=done<=arrival<=t+500
    if accept:
        level,valid,shut=ref.update(t,min(l,r)>=.35 if face else None)
        seq,stamp=n,t
    expected.append(f"{int(accept)} {level} {valid} {shut}")

for cutoff,wanted in ((2999,0),(3000,1),(5999,1),(6000,2)):
    base=stamp+10001
    times=sorted(set(range(0,10001,100))|{cutoff})
    for dt in times:
        t=base+dt
        frame(seq+1,t,t,t,1,.35,.35 if dt<cutoff else .349)
    assert (level,valid,shut)==(wanted,10000,cutoff)

rng=random.Random(41)
for i in range(3000):
    t=stamp+rng.choice([1,35,39,43,90,500,501])
    n=seq+1;done=t+10;arrival=done
    if i%29==0:n=seq
    if i%31==0:arrival=t+501
    if i%53==0:t=stamp
    frame(n,t,done,arrival,int(i%9!=0),rng.choice([0,.35,1]),rng.choice([0,.35,1]))
got=subprocess.run(["build/test_detection"],input="\n".join(rows)+"\n",capture_output=True,text=True,check=True).stdout.splitlines()
assert len(got)==len(expected)
for i,(a,b) in enumerate(zip(got,expected)):
    assert a==b,(i,rows[i],a,b)
print(f"{len(rows)} frame decisions and durations matched baseline Window + freshness gate")
