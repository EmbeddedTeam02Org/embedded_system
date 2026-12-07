"""One process per observation epoch. Sensor timestamps use CLOCK_BOOTTIME."""
from collections import deque
import os
import signal
import sys
import time

class Window:
    def __init__(self):
        self.width=int(os.environ["WINDOW_MS"])
        self.minimum=int(os.environ["MIN_VALID_MS"])
        self.gap=int(os.environ["FRESH_MS"])
        self.warn=int(os.environ["WARN_PERCENT"])
        self.danger=int(os.environ["DANGER_PERCENT"])
        self.prev=None
        self.intervals=deque()
    def update(self,stamp,closed):
        if self.prev:
            last,state=self.prev
            if stamp<=last:
                raise ValueError("non-increasing frame timestamp")
            if state is not None and closed is not None and stamp-last<=self.gap:
                self.intervals.append((last,stamp,state))
        self.prev=stamp,closed
        start=stamp-self.width
        while self.intervals and self.intervals[0][1]<=start:
            self.intervals.popleft()
        valid=shut=0
        for a,b,s in self.intervals:
            dt=b-max(start,a)
            valid+=dt
            if s: shut+=dt
        if closed is None: level=-2
        elif valid<self.minimum: level=-1
        elif shut*100>=valid*self.danger: level=2
        elif shut*100>=valid*self.warn: level=1
        else: level=0
        return level,valid,shut

def main():
    from picamera2 import Picamera2
    import mediapipe as mp
    from mediapipe.tasks import python
    from mediapipe.tasks.python import vision
    running=True
    def stop(*_):
        nonlocal running
        running=False
    signal.signal(signal.SIGTERM,stop)
    options=vision.FaceLandmarkerOptions(base_options=python.BaseOptions(model_asset_path="models/face_landmarker.task"),
        running_mode=vision.RunningMode.VIDEO,num_faces=1,output_face_blendshapes=True)
    history=Window()
    threshold=float(os.environ["BLINK"])
    seq=0
    with vision.FaceLandmarker.create_from_options(options) as model, Picamera2() as camera:
        camera.configure(camera.create_video_configuration(main={"size":(640,480),"format":"BGR888"},
                         controls={"FrameRate":25},buffer_count=3,queue=False))
        camera.start()
        while running:
            with camera.captured_request() as req:
                frame=req.make_array("main")
                stamp=req.get_metadata()["SensorTimestamp"]//1000000
            image=mp.Image(image_format=mp.ImageFormat.SRGB,data=frame)
            result=model.detect_for_video(image,stamp)
            done=time.clock_gettime_ns(time.CLOCK_BOOTTIME)//1000000
            closed=None
            if result.face_blendshapes and done-stamp<=history.gap:
                scores={c.category_name:c.score for c in result.face_blendshapes[0]}
                closed=min(scores["eyeBlinkLeft"],scores["eyeBlinkRight"])>=threshold
            level,valid,shut=history.update(stamp,closed)
            seq+=1
            print(seq,stamp,done,level,valid,shut,flush=True)
        camera.stop()
if __name__=="__main__":
    main()
