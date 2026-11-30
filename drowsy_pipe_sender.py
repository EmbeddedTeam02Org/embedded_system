import os
import time
import struct
from collections import deque
import mediapipe as mp
from mediapipe.tasks import python
from mediapipe.tasks.python import vision
from picamera2 import Picamera2

# --- 졸음 판별 기준 설정 (PERCLOS + 미세 수면) ---
BLINK_THRESHOLD = 0.35       # 눈 감김 인정 점수 (0.0 ~ 1.0)
RESET_GRACE_SEC = 0.15       # 순간 노이즈로 인한 타이머 리셋 방지 유예(초)

LEVEL1_CLOSED_SEC = 1.0      # 1단계: 연속 눈 감김 1.0초 이상
LEVEL2_CLOSED_SEC = 2.0      # 2단계: 연속 눈 감김 2.0초 이상 (미세 수면)

PERCLOS_WINDOW_SEC = 30.0    # PERCLOS 관찰 시간 (최근 30초)
MIN_HISTORY_SEC = 5.0        # 프로그램 시작 직후 오탐 방지용 최소 데이터 수집 시간(초)
LEVEL1_PERCLOS = 0.20        # 1단계: 30초 중 20% 이상 눈 감음
LEVEL2_PERCLOS = 0.40        # 2단계: 30초 중 40% 이상 눈 감음

# --- 양방향 파이프 설정 ---
DATA_PIPE_PATH = "/tmp/drowsy_pipe"      # Python -> C (16 bytes)
CTRL_PIPE_PATH = "/tmp/control_pipe"     # C -> Python (1 byte 재개 신호)
PACKET_FORMAT = "<iffI"                  # int32(level), float(closed_sec), float(perclos), uint32(seq)

# 1. Named Pipe 생성 및 C 프로세스 연결
for path in (DATA_PIPE_PATH, CTRL_PIPE_PATH):
    if not os.path.exists(path):
        os.mkfifo(path)

print("C 프로세스 연결 대기 중...")
data_fd = os.open(DATA_PIPE_PATH, os.O_WRONLY)
ctrl_fd = os.open(CTRL_PIPE_PATH, os.O_RDONLY | os.O_NONBLOCK)
print("C 프로세스 양방향 연결 완료!")

# 2. MediaPipe 초기화
latest_result = None
def result_callback(result: vision.FaceLandmarkerResult, output_image: mp.Image, timestamp_ms: int):
    global latest_result
    latest_result = result

options = vision.FaceLandmarkerOptions(
    base_options=python.BaseOptions(model_asset_path='face_landmarker.task'),
    running_mode=vision.RunningMode.LIVE_STREAM,
    num_faces=1,
    output_face_blendshapes=True,
    result_callback=result_callback
)
detector = vision.FaceLandmarker.create_from_options(options)

# 3. Picamera2 초기화
picam2 = Picamera2()
config = picam2.create_preview_configuration(main={"size": (640, 480), "format": "RGB888"})
picam2.configure(config)
picam2.start()
time.sleep(0.5)

# 상태 추적 변수
eyes_closed_start = None
last_closed_seen = None
eye_history = deque()        # (timestamp, is_closed) 저장용
frame_seq = 0
paused_for_quiz = False

try:
    while True:
        rgb_frame = picam2.capture_array()
        mp_image = mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb_frame)
        detector.detect_async(mp_image, int(time.monotonic() * 1000))

        now = time.monotonic()

        # --- [잠금 상태] 2단계 전송 후 C에서 문제 해결 신호 대기 ---
        if paused_for_quiz:
            try:
                if os.read(ctrl_fd, 16):
                    paused_for_quiz = False
                    eyes_closed_start = None
                    last_closed_seen = None
                    eye_history.clear()
                    print("\n[Python] 문제 해결 신호 수신 -> 감지 및 전송 재개!")
            except BlockingIOError:
                pass

            time.sleep(0.05)
            continue

        # --- [정상 상태] PERCLOS 및 미세 수면 판별 ---
        while eye_history and (now - eye_history[0][0]) > PERCLOS_WINDOW_SEC:
            eye_history.popleft()

        face_detected = bool(latest_result and latest_result.face_blendshapes)

        closed_duration = 0.0
        perclos = 0.0
        drowsy_level = 0

        if face_detected:
            blink_left = 0.0
            blink_right = 0.0
            for cat in latest_result.face_blendshapes[0]:
                if cat.category_name == 'eyeBlinkLeft':
                    blink_left = cat.score
                elif cat.category_name == 'eyeBlinkRight':
                    blink_right = cat.score

            blink_score = max(blink_left, blink_right)
            is_closed = blink_score >= BLINK_THRESHOLD

            # 1) PERCLOS 계산 (최근 30초 중 눈 감은 비율)
            eye_history.append((now, is_closed))
            perclos = sum(1 for _, closed in eye_history if closed) / len(eye_history)

            # 2) 연속 눈 감김 시간(미세 수면) 계산
            if is_closed:
                if eyes_closed_start is None:
                    eyes_closed_start = now
                last_closed_seen = now
                closed_duration = now - eyes_closed_start
            else:
                if eyes_closed_start is not None and (now - last_closed_seen) <= RESET_GRACE_SEC:
                    closed_duration = now - eyes_closed_start
                else:
                    eyes_closed_start = None
                    last_closed_seen = None

            # 3) 최종 단계 판정 (최소 5초 이상 데이터가 쌓인 뒤부터 PERCLOS 적용)
            has_enough_history = (now - eye_history[0][0]) >= MIN_HISTORY_SEC

            if closed_duration >= LEVEL2_CLOSED_SEC or (has_enough_history and perclos >= LEVEL2_PERCLOS):
                drowsy_level = 2
            elif closed_duration >= LEVEL1_CLOSED_SEC or (has_enough_history and perclos >= LEVEL1_PERCLOS):
                drowsy_level = 1
            else:
                drowsy_level = 0
        else:
            eyes_closed_start = None
            last_closed_seen = None
            drowsy_level = -1

        # C 프로세스로 16바이트 패킷 전송
        frame_seq = (frame_seq + 1) & 0xFFFFFFFF
        packet = struct.pack(PACKET_FORMAT, drowsy_level, closed_duration, perclos, frame_seq)
        os.write(data_fd, packet)

        if drowsy_level == 2:
            paused_for_quiz = True
            print(f"\n[Python] 2단계 전송 완료 (지속:{closed_duration:.2f}s, PERCLOS:{perclos*100:.1f}%) -> 대기 중...")
        else:
            print(f"\r[송신] Lv:{drowsy_level} | 지속:{closed_duration:.1f}s | PERCLOS:{perclos*100:.0f}% | Seq:{frame_seq}   ", end="", flush=True)

        time.sleep(0.02)

except (KeyboardInterrupt, BrokenPipeError):
    print("\n연결 종료 또는 사용자 중단.")

finally:
    os.close(data_fd)
    os.close(ctrl_fd)
    for path in (DATA_PIPE_PATH, CTRL_PIPE_PATH):
        if os.path.exists(path):
            os.unlink(path)
    picam2.stop()
    picam2.close()
    detector.close()