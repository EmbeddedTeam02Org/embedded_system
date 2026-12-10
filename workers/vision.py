"""One process per observation epoch. Sensor timestamps use CLOCK_BOOTTIME."""
import os
import signal
import time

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
    options=vision.FaceLandmarkerOptions(base_options=python.BaseOptions(model_asset_path=os.getenv("FACE_MODEL","models/face_landmarker.task")),
        running_mode=vision.RunningMode.VIDEO,num_faces=1,output_face_blendshapes=True)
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
            face=bool(result.face_blendshapes)
            left=right=0.0
            if face:
                scores={c.category_name:c.score for c in result.face_blendshapes[0]}
                left,right=scores["eyeBlinkLeft"],scores["eyeBlinkRight"]
            seq+=1
            print(seq,stamp,done,int(face),left,right,flush=True)
        camera.stop()
if __name__=="__main__":
    main()
