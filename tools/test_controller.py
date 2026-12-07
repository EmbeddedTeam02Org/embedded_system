"""Regression checks for time-weighted observation and the production C event loop."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"workers"))
from vision import Window
for raw in (root/"settings.env").read_text().splitlines():
    if raw and not raw.startswith("#"):
        k,v=raw.split("=",1)
        os.environ[k]=v
for shut,expected in ((2900,0),(3000,1),(5900,1),(6000,2)):
    w=Window()
    for t in range(0,10001,100): lv,valid,closed=w.update(t,t<shut)
    assert (lv,valid,closed)==(expected,10000,shut)
w=Window()
assert w.update(1000,True)==(-1,0,0)
assert w.update(2000,True)==(-1,0,0)
assert w.update(2050,None)==(-2,0,0)
assert w.update(2100,True)==(-1,0,0)
for t in range(2200,15101,100): lv,valid,closed=w.update(t,False)
assert (lv,valid,closed)==(0,10000,0)

def simulate(folder,commands):
    with tempfile.TemporaryFile(mode="w+") as log:
        p=subprocess.Popen(["./run","--simulate"],stdin=subprocess.PIPE,stderr=log,text=True,
                           env={**os.environ,"STATE_DIRECTORY":folder})
        for cmd in commands:
            if isinstance(cmd,float): time.sleep(cmd)
            else:
                p.stdin.write(cmd+"\n");p.stdin.flush();time.sleep(.035)
        p.stdin.write("quit\n");p.stdin.flush();assert p.wait(timeout=3)==0
        log.seek(0);return log.read()
with tempfile.TemporaryDirectory() as folder:
    math=simulate(folder,["key 10","level 0","level 1","level 0","level 1","level 2",
                          "key 11","key 10","key 5","key 5","key 10",
                          "key 5","key 5","key 11","key 0","key 10","result apple","answer",1.1])
    assert math.count("play_request=warn")==1
    assert "math_submit=55" in math and "math_submit=50" in math
    assert math.count("wrong math")==3 and math.count("mission_solved=")==1 and "state=2 epoch=2" in math
    voice=simulate(folder,["key 14","key 10","key 14","key 10","key 10","level 2",
             "key 10","key 10","result apple","recorded","result silence","key 10",4.6,
             "recorded","correct","key 10","recorded","correct",1.1])
    assert "saved=voice" in voice and voice.count("state=5 ")==3
    assert voice.count("mission_solved=")==1 and "state=2 epoch=2" in voice
    assert "home mode=voice" in simulate(folder,[])
print("Four threshold boundaries, missing/stale intervals, rolling expiry, warning cooldown, math error and reset, voice silence/timeout/late result, saved-mode restart: OK")
