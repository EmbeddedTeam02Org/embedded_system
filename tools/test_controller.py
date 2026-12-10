"""Regression checks for the production C event loop."""
import os
import subprocess
import tempfile
import time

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
    math=simulate(folder,["key 10","level 0","level 1","level 0","level 1","level 2",1.1,
                          "key 11","key 10","key 5","key 5","key 10",
                          "key 5","key 5","key 11","key 0","key 10","result apple","answer",1.1])
    assert math.count("play_request=warn")==1
    assert "math_submit=55" in math and "math_submit=50" in math
    assert math.count("wrong math")==3 and math.count("mission_solved=")==1 and "state=2 epoch=2" in math
    repeated=simulate(folder,["key 10","level 2",1.1,"answer",1.1,
                              "level 2",1.1,"answer",1.1])
    for epoch in (1,2):
        cycle=repeated.split(f"state=2 epoch={epoch} ",1)[1].split(f"state=2 epoch={epoch+1} ",1)[0]
        assert cycle.count("play_request=warn")==1
        assert cycle.index("play_request=warn") < cycle.index("play_request=danger") < cycle.index("mission_solved=")
    assert "state=2 epoch=3" in repeated
    voice=simulate(folder,["key 14","key 10","key 14","key 10","key 10","level 2","key 11","level -2",1.1,
             "key 10","key 10","result apple","recording","recorded","result silence","key 10",4.6,
             "recorded","correct","key 10","recording","recorded","correct",1.1])
    assert voice.count("play_request=warn")==1 and voice.index("play_request=warn") < voice.index("play_request=danger")
    assert "saved=voice" in voice and voice.count("state=5 ")==3
    assert voice.count("mission_solved=")==1 and "state=2 epoch=2" in voice
    assert "home mode=voice" in simulate(folder,[])
print("Four threshold boundaries, missing/stale intervals, rolling expiry, warning cooldown, math error and reset, voice silence/timeout/late result, saved-mode restart: OK")
