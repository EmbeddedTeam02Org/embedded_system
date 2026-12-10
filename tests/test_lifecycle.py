"""Real poll, process-group, pipe and LCD dispatch, with instrumented hardware endpoints."""
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import time

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    (root/"mission").write_text("voice\n")
    def program(name,source):
        p=root/name
        p.write_text("#!/usr/bin/python3\n"+source)
        p.chmod(0o755)
        return str(p)
    vision=program("camera", """import os, signal, time
signal.signal(signal.SIGTERM,signal.SIG_IGN)
for seq in range(1,10):
    t=time.clock_gettime_ns(time.CLOCK_BOOTTIME)//1000000
    print(seq,t,t,int(seq>1),1,1,flush=True)
    time.sleep(.08)
while True: time.sleep(1)
""")
    program("aplay","import time; time.sleep(.08)")
    program("arecord","import time; time.sleep(30)")
    env={**os.environ,"STATE_DIRECTORY":tmp,"PATH":tmp+":"+os.environ["PATH"],
         "MIN_VALID_MS":"100","WINDOW_MS":"500","FRESH_MS":"500","BLINK":".35","WARN_PERCENT":"30","DANGER_PERCENT":"60",
         "VISION_PY":vision,"SPEAKER":"test","MIC":"test","WHISPER_CLI":"test","WHISPER_MODEL_PATH":"test"}
    log=root/"events"
    with log.open("w") as output, subprocess.Popen(["build/test_controller_io"],stdin=subprocess.PIPE,
            stderr=output,env=env) as p:
        def wait_for(mark,deadline=3):
            end=time.monotonic()+deadline
            while time.monotonic()<end:
                text=log.read_text()
                if mark in text: return text
                time.sleep(.02)
            raise AssertionError((mark,log.read_text()))
        try:
            p.stdin.write(bytes([10]));p.stdin.flush()
            text=wait_for("vision_stopped")
            assert text.index("fixture display=Camera ...") < text.index("fixture display=얼굴 없음")
            danger=text.index("play_request=danger")
            warning=text.index("play_request=warn")
            assert warning < text.index("fixture led=2",warning) < text.index("fixture display=주의",warning) < danger
            assert danger < text.index("fixture led=4",danger) < text.index("vision_stop pid=")
            assert text.index("lcd=",text.index("fixture led=4",danger)) < text.index("vision_stop pid=")
            camera_pid=int(text.split("vision_stop pid=")[1].splitlines()[0])
            assert not Path(f"/proc/{camera_pid}").exists()
            # Only the home screen received OK. Capture and retries must be automatic.
            text=wait_for("state=4 epoch=1 mission=1 attempt=1",9)
            assert text.index("3초 후 녹음") < text.index("2초 후 녹음") < text.index("1초 후 녹음") < text.index("state=5 ")
            start_ms = int(next(line.split()[0] for line in text.splitlines() if "state=4 epoch=1 mission=1 attempt=0" in line))
            capture_ms = int(next(line.split()[0] for line in text.splitlines() if "state=5 " in line))
            assert capture_ms - start_ms >= 3000
            assert text.count("fixture countdown=") >= 3
            assert text.count("key=10")==1
            assert text.count("state=5 ")==1
            assert text.count("play_request=danger",text.index("state=4 epoch=1 mission=1 attempt=1")) >= 1
        finally:
            p.send_signal(signal.SIGTERM)
            p.wait(timeout=3)
print("First no-face LCD, alarm before camera teardown, hung camera reap, automatic 3-2-1 capture and stalled capture recovery passed")
