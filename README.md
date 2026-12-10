# Pi 5 졸음 경보

`make`로 빌드한 뒤 일반 사용자로 `./run`을 실행한다. 부팅 서비스와 수동 실행은 하나만 사용한다. 홈 오른쪽 위의 작은 글씨는 현재 저장된 미션이다. 민트색 강조와 화살표가 있는 줄이 선택 항목이다. 홈의 ↑↓로 시작 또는 설정을 선택하고 OK로 실행한다. 설정의 수학·음성 선택은 기본적으로 ~/.pi-drowsiness/mission에 저장한다. 감시 중 ←는 홈으로 복귀한다. 위험 미션은 정답으로 해제한다. 수학은 두 자리까지 입력하고 ←로 한 자리를 지운다. 음성은 화면의 단어를 확인한 뒤 OK를 눌러 3초 동안 말한다.

## 빌드와 장치

Pi 5, Debian 13 arm64 기준 빌드 패키지는 build-essential, linux-libc-dev, python3, python3-pil, fonts-noto-cjk, ffmpeg다. fonts-noto-cjk-extra가 있으면 기존 Medium.ttc를 사용하고 기본 패키지만 있으면 Regular.ttc를 선택한다. 다른 한글 폰트는 빌드할 때 LCD_FONT와 LCD_FONT_INDEX로 지정할 수 있다.

새 클론에서 해당 브랜치를 체크아웃한 뒤 프로젝트 루트에서 다음을 실행한다.

```sh
make -j2
make check
./run
```

팀 psm의 모델 원본을 assets/face_landmarker.task에 포함했다. make는 models/로 복원하고 SHA-256 64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff를 검사한다. 빌드·시험에는 다른 브랜치, 카메라, 음성 모델이 필요하지 않다. 실기기 실행에는 alsa-utils, Picamera2와 MediaPipe를 함께 import할 수 있는 Python, whisper-cli 및 모델이 필요하다. 마이크 비교 도구는 python3-numpy도 쓴다.

settings.env의 기본값은 검증한 Pi의 값이다. 실행 전에 VISION_PY, FACE_MODEL, WHISPER_ROOT 또는 WHISPER_CLI와 WHISPER_MODEL_PATH, MIC, SPEAKER를 환경변수로 지정할 수 있다. 예를 들어 `VISION_PY=/opt/vision/bin/python WHISPER_ROOT=/opt/whisper.cpp ./run`으로 실행한다.

| 명령 | 기능 |
|---|---|
| `make && ./run` | 실기기 제어기 |
| `./run --check-watch` | 실기기 점검용. 저장한 미션으로 감시부터 시작하며 카메라·판정·미션·리모컨은 일반 실행과 동일 |
| `./build/check keys` | LCD 홈·설정 이동, IR 마지막 입력 확인. ←는 홈 |
| `./build/check led` | LCD 색 이름과 각 LED를 4초씩 대조 |
| `./build/check audio` | OK로 A 한 번·B 두 번, 두 번째 OK로 두 USB 입력을 동시에 5초 녹음·비교 |
| `(set -a; . ./settings.env; timeout 20s "$VISION_PY" workers/vision.py)` | 카메라 추론. 프레임 순번, 센서·완료 시각(ms), 얼굴 유무(0/1), 좌·우 eyeBlink 점수 |
| `(set -a; . ./settings.env; ./build/voice)` | 지정 마이크 한 시도, recording, recorded 및 로컬 전사 결과 |
| `make check` | 가상 시간창 경계와 하드웨어 없는 C 상태 전이 회귀 시험 |
| `./run --simulate` | 명시적 시험 입력. 표준입력 한 줄에 key 번호(0~9, OK=10, ←=11, →=12, ↑=13, ↓=14), level 0/1/2, recorded, result 단어, quit. 기본 시험 설정 폴더는 ~/.pi-drowsiness-sim이며 STATE_DIRECTORY로 변경 |

실기기 점검 명령은 앱을 중지한 뒤 실행한다. 카메라·입력·SPI·GPIO·오디오 접근에는 pi 사용자에게 이미 부여된 video/input/spi/gpio/audio 그룹을 쓴다. 실행 계정에 프로젝트 폴더 읽기와 설정 디렉터리 쓰기 권한이 필요하다. GPIO23에는 커널 gpio-ir 및 NEC 디코더가 필요하다. 화면은 Seengreat의 [2인치 LCD](https://seengreat.com/wiki/70/2inch-lcd-display) 초기화 값을 사용한다. SPI0 CE0, BCM22/25/24와 LED BCM17/27/26만 출력으로 요청한다.

## 구조

C가 GPIO23 커널 수신기의 LIRC scancode 모드를 사용한다. NEC repeat 플래그로 길게 누름을 거르고 별개 프레임은 같은 숫자도 연속 허용한다. psm의 키 표·숫자 편집과 곱셈, tjsdn의 FaceLandmarker blendshape 옵션과 speakerController의 소유 PID 종료, geunho의 arecord/whisper-cli 호출을 현재 배선에 맞게 통합했다. 주의 단계에 들어가면 노란 LED가 켜지고 짧은 ‘삐삑’ 한 쌍이 울린다. 위험 단계에서는 팀 psm 브랜치의 후보1.mp3(assets/danger.mp3)를 PILLAR로 재생한다. 빌드 시 앞 무음 615ms를 잘라내고 음량을 원본 대비 12dB 낮춘 WAV를 만든다. 위험이 계속되면 곡이 끝날 때마다 반복하며 음성 녹음 종료 시 곡 처음부터 재생한다. 부저와 TTS는 쓰지 않는다.

영상 Python은 Picamera2 BGR888(배열 순서 RGB)와 Face Landmarker VIDEO 추론을 맡는다. 프레임마다 순번, 센서 시각과 추론 완료 시각(CLOCK_BOOTTIME ms), 얼굴 여부와 양쪽 눈 점수를 파이프로 보낸다. C의 detection.c가 10초 이동 창 안의 유효 구간과 양쪽 눈이 0.35 이상 감겼던 시간을 합산한다. 500ms를 초과한 간격과 얼굴 누락은 제외하고, 유효 5초 이후 30%/60%로 주의·위험을 판정한다. 첫 미감지 프레임도 LCD를 갱신한다.

매 감시 회차마다 위험 미션 전에 주의 화면을 최소 1초 표시한다. 첫 유효 판정이 이미 위험이어도 주의를 먼저 알린다. 위험이 확정되면 이 1초 동안 얼굴이 사라져도 미션을 연다. 이미 주의가 1초 이상 표시됐다면 위험 판정 즉시 미션을 연다. 정답으로 재감시할 때 이 순서를 초기화한다.

위험 진입 시 제어기는 경보 재생·LED·화면을 먼저 처리하고 영상 그룹에 종료를 요청한다. 이벤트 루프에서 비차단 회수하고 500ms 뒤에도 남으면 종료를 강제한다. 성공 후 새 파이프·새 관측 창으로 시작한다. 한 번의 음성 시도는 별도 C 프로세스와 전용 파이프를 사용한다. 녹음 첫 20ms가 실제 도착해 보존된 뒤 LCD에 녹음 중을 표시한다. 녹음 종료 신호에서 C 제어기가 경보를 복구한다. worker는 DC 성분을 뺀 20ms 블록 RMS로 무음을 거르고 익명 WAV를 로컬 whisper-cli에 전달한다. 상태 전이와 정답 비교는 제어기에서만 수행한다. 녹음·인식 타임아웃, 오류, 자식 그룹 정리를 지원한다.

## 자동 시작

이 Pi의 프로젝트 경로용 사용자 단위는 deploy/pi-drowsiness.service에 있다. `systemctl --user enable --now "$PWD/deploy/pi-drowsiness.service"`로 등록한다. 자동 로그인 뒤 홈을 표시한다. `systemctl --user stop pi-drowsiness`와 `systemctl --user start pi-drowsiness`로 제어하고 `journalctl -b _SYSTEMD_USER_UNIT=pi-drowsiness.service`로 본다. LCD에서 선택한 미션은 재시작해도 유지된다. 실측 결과와 남은 검증은 저장소 내 [Pi 검증 기록](results/REPORT.md)를 본다.

설치 폴더를 옮긴 경우 사용자 서비스의 WorkingDirectory와 ExecStart를 새 절대경로로 맞춘다. 환경변수 덮어쓰기는 같은 서비스의 Environment 항목에도 적용된다.

실물 지연 시험은 다른 마이크 사용 프로세스를 닫고 `./run --check-watch 2>live.log`로 기록한다. 별도 터미널에서 `(set -a; . ./settings.env; python3 tools/sound_probe.py --controller-log live.log)`를 위험 판정 전에 실행한다. 로그는 매 시험 새 파일을 쓴다. 주의음은 550Hz, 위험 음원은 재생용 WAV 첫 120ms와 녹음 파형의 정규화 상관으로 검출한다. 해당 시각과 C의 level 전이·play_request 시각을 비교한다. 위험음 검출 또는 최초 위험 요청 뒤 600ms 안의 시작 파형 비교를 마치면 측정기가 마이크를 반납한다. 파이프라인 지연과 20ms 분석 블록을 포함한 근사치다.
