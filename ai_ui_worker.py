from difflib import SequenceMatcher
import os
import random
import subprocess
import threading
import time

# 한국어 전용 인지 각성 미션 리스트 (잰말놀이 및 각성 문장)
MISSIONS = [
    "간장 공장 공장장",
    "내가 그린 기린 그림",
    "저기 계신 저 분이 박 법학박사님",
    "서울특별시 특허허가과 허가과장",
    "임베디드 시스템 졸음 방지 완료",
    "잠에서 깨어나 집중하겠습니다",
]

# 오디오 장치 설정 (AB13X USB Audio = 카드 2번)
AUDIO_DEV = "plughw:2,0"

# Named Pipe(FIFO) 생성 및 열기
if not os.path.exists("/tmp/ai_to_c"):
    os.mkfifo("/tmp/ai_to_c")
if not os.path.exists("/tmp/c_to_ai"):
    os.mkfifo("/tmp/c_to_ai")

fd_c_to_ai = open("/tmp/c_to_ai", "r")
fd_ai_to_c = open("/tmp/ai_to_c", "w", buffering=1)


def send_to_c(msg):
    """C 메인 컨트롤러로 상태 및 채점 결과 전송"""
    fd_ai_to_c.write(msg + "\n")
    fd_ai_to_c.flush()


def speak_korean(text):
    """espeak-ng로 한국어 음성을 생성해 USB 스피커(plughw:2,0)로 출력"""
    cmd = f'espeak-ng -v ko -s 140 "{text}" --stdout | aplay -q -D {AUDIO_DEV}'
    subprocess.run(cmd, shell=True)


def print_ui_box(title, line1, line2=""):
    """디스플레이 화면을 대신하는 터미널 UI 출력 함수"""
    print("\n" + "=" * 48)
    print(f" [LCD 화면 출력] {title}")
    print("-" * 48)
    print(f"  1줄: {line1}")
    if line2:
        print(f"  2줄: {line2}")
    print("=" * 48 + "\n")


def execute_speech_mission():
    """문제 출제(시각+TTS) -> 4초 음성 녹음 -> whisper.cpp STT -> 유사도 채점"""
    target_sentence = random.choice(MISSIONS)

    # 1. 디스플레이에 문제 표시 및 스피커 안내
    print_ui_box(
        "한국어 발음 각성 미션",
        f'제시 문장: "{target_sentence}"',
        "스피커 안내 중... 잘 듣고 따라 말하세요.",
    )
    speak_korean(f"다음 문장을 따라 말하세요. {target_sentence}")
    time.sleep(0.3)  # 스피커 잔향 및 하울링 방지용 대기

    # 2. USB 마이크로 4초간 녹음 시작
    print_ui_box(
        "한국어 발음 각성 미션",
        f'제시 문장: "{target_sentence}"',
        "녹음 시작! 지금 마이크에 대고 4초간 읽으세요...",
    )

    wav_file = "mission_input.wav"
    cmd_rec = [
        "arecord",
        "-D",
        AUDIO_DEV,
        "-f",
        "S16_LE",
        "-r",
        "44100",
        "-c",
        "1",
        "-d",
        "4",
        wav_file,
    ]
    subprocess.run(cmd_rec, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    # 3. whisper.cpp 온디바이스 한국어 STT 실행
    print(" >> 녹음 완료! whisper.cpp 한국어 AI 채점 중...")
    cmd_stt = [
        "./whisper.cpp/build/bin/whisper-cli",
        "-m",
        "./whisper.cpp/models/ggml-tiny.bin",
        "-f",
        wav_file,
        "-l",
        "ko",
        "--prompt",
        target_sentence,
        "-nt",
    ]
    res = subprocess.run(
        cmd_stt, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True
    )
    recognized = res.stdout.strip()

    # 4. 공백·기호 제거 후 문자열 유사도 채점 (70% 이상 통과)
    clean_target = "".join(ch for ch in target_sentence if ch.isalnum())
    clean_recog = "".join(ch for ch in recognized if ch.isalnum())
    similarity = SequenceMatcher(None, clean_target, clean_recog).ratio()

    if similarity >= 0.70 and len(clean_recog) > 0:
        print_ui_box(
            f"채점 결과: 통과 (PASS - 일치율 {similarity*100:.0f}%)",
            f"정답 문장: {target_sentence}",
            f"인식 문장: {recognized}  --> 알람 해제!",
        )
        speak_korean("정답입니다. 졸음 경보를 해제합니다.")
        send_to_c("P")
    else:
        disp_recog = recognized if recognized else "(인식된 음성 없음)"
        print_ui_box(
            f"채점 결과: 실패 (FAIL - 일치율 {similarity*100:.0f}%)",
            f"정답 문장: {target_sentence}",
            f"인식 문장: {disp_recog}  --> 문제 초기화 & 알람 재작동!",
        )
        speak_korean("틀렸습니다. 다시 시도하세요.")
        send_to_c("F")


def c_command_listener():
    """C 메인 컨트롤러로부터 상태 전이 명령(S0, S1, S2, OK) 수신 스레드"""
    print_ui_box("상태 0: NORMAL", "집중 에너지 100%", "정상 집중 상태 유지 중")
    while True:
        line = fd_c_to_ai.readline()
        if not line:
            break
        cmd = line.strip()
        if cmd == "S0":
            print_ui_box(
                "상태 0: NORMAL", "집중 에너지 100%", "정상 집중 상태 유지 중"
            )
        elif cmd == "S1":
            print_ui_box(
                "상태 1: WARNING",
                "집중 에너지 30%",
                "졸음 주의! 부저 경고음 작동",
            )
        elif cmd == "S2":
            print_ui_box(
                "상태 2: ALERT",
                "집중 에너지 0%",
                "졸음 감지! 'ok'를 입력해 미션을 시작하세요",
            )
        elif cmd == "OK":
            execute_speech_mission()


if __name__ == "__main__":
    threading.Thread(target=c_command_listener, daemon=True).start()

    print("================================================")
    print(" [C + Python 한글 TTS/STT 통합 미션 시뮬레이터]")
    print("  1  : 1단계 주의 (WARNING)")
    print("  2  : 2단계 위험 (ALERT)")
    print("  ok : 리모컨 OK 입력 (TTS 문제 출제 & STT 채점)")
    print("  0  : 평상시 복귀 (NORMAL)")
    print("================================================")

    while True:
        user_in = input().strip().lower()
        if user_in in ["0", "1", "2"]:
            send_to_c(user_in)
        elif user_in == "ok":
            send_to_c("SIM_OK")