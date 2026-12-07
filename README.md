# Pi 5 졸음 경보

`make`로 빌드한 뒤 일반 사용자로 `./run`을 실행한다. 부팅 서비스와 수동 실행은 하나만 사용한다. 홈 오른쪽 위의 작은 글씨는 현재 저장된 미션이다. 민트색 강조와 화살표가 있는 줄이 선택 항목이다. 홈의 ↑↓로 시작 또는 설정을 선택하고 OK로 실행한다. 설정의 수학·음성 선택은 기본적으로 ~/.pi-drowsiness/mission에 저장한다. 감시 중 ←는 홈으로 복귀한다. 위험 미션은 정답으로 해제한다. 수학은 두 자리까지 입력하고 ←로 한 자리를 지운다. 음성은 화면의 단어를 확인한 뒤 OK를 눌러 3초 동안 말한다.

## 빌드와 장치

Debian 13 arm64, GCC, make, Linux GPIO v2 및 spidev 헤더, Python 3, python3-pil, fonts-noto-cjk가 빌드에 필요하다. make는 한글 글리프와 PCM 경고음을 생성하고 로컬 snapshot/psm에서 얼굴 모델을 복원해 SHA-256을 대조한다. 통합 브랜치만 새로 복사할 때는 references/team.bundle의 psm 브랜치를 snapshot/psm으로 가져온다. 실행에는 alsa-utils, python3-numpy, Picamera2와 MediaPipe를 함께 import할 수 있는 Python, whisper-cli와 모델이 필요하다. settings.env에 이 Pi에서 사용한 경로와 임곗값을 명시했다. 모델 로드와 추론은 로컬이다. 시스템 설정을 변경하지 않고 개별 ALSA 카드 ID를 지정한다.

| 명령 | 기능 |
|---|---|
| `make && ./run` | 실기기 제어기 |
| `./build/check keys` | LCD 홈·설정 이동, IR 마지막 입력 확인. ←는 홈 |
| `./build/check led` | LCD 색 이름과 각 LED를 4초씩 대조 |
| `./build/check audio` | OK로 A 한 번·B 두 번, 두 번째 OK로 두 USB 입력을 동시에 5초 녹음·비교 |
| `(set -a; . ./settings.env; timeout 20s "$VISION_PY" workers/vision.py)` | 카메라 추론. 프레임 순번, 센서·완료 시각(ms), 단계, 유효·감긴 시간(ms) |
| `(set -a; . ./settings.env; python3 workers/voice.py)` | 지정 마이크 한 시도, recorded 및 로컬 전사 결과 |
| `make check` | 가상 시간창 경계와 하드웨어 없는 C 상태 전이 회귀 시험 |
| `./run --simulate` | 명시적 시험 입력. 표준입력 한 줄에 key 번호(0~9, OK=10, ←=11, →=12, ↑=13, ↓=14), level 0/1/2, recorded, result 단어, quit. 기본 시험 설정 폴더는 ~/.pi-drowsiness-sim이며 STATE_DIRECTORY로 변경 |

실기기 점검 명령은 앱을 중지한 뒤 실행한다. 카메라·입력·SPI·GPIO·오디오 접근에는 pi 사용자에게 이미 부여된 video/input/spi/gpio/audio 그룹을 쓴다. 실행 계정에 프로젝트 폴더 읽기와 설정 디렉터리 쓰기 권한이 필요하다. GPIO23에는 커널 gpio-ir 및 NEC 디코더가 필요하다. 화면은 Seengreat의 [2인치 LCD](https://seengreat.com/wiki/70/2inch-lcd-display) 초기화 값을 사용한다. SPI0 CE0, BCM22/25/24와 LED BCM17/27/26만 출력으로 요청한다.

## 구조

C가 GPIO23 커널 수신기의 LIRC scancode 모드를 사용한다. NEC repeat 플래그로 길게 누름을 거르고 별개 프레임은 같은 숫자도 연속 허용한다. psm의 키 표·숫자 편집과 곱셈, tjsdn의 FaceLandmarker blendshape 옵션과 speakerController의 소유 PID 종료, geunho의 arecord/whisper-cli 호출을 현재 배선에 맞게 통합했다. 스피커 경보는 쉘 반복 대신 명시한 PCM 장치로 짧은 WAV를 재생한다. 부저와 TTS는 쓰지 않는다.

영상 worker는 epoch마다 새 프로세스와 파이프를 갖는다. Picamera2 BGR888 배열의 실제 바이트 순서는 RGB다. SensorTimestamp와 CLOCK_BOOTTIME으로 유효 프레임 시간 및 결과 신선도를 비교한다. 유효한 인접 프레임의 앞쪽 상태를 구간에 적용하며 경계를 잘라 합산한다. 양쪽 blink 점수 0.35, 10초 창, 유효 관측 최소 5초, 최대 프레임 간격과 신선도 500ms. 주의 30%, 위험 60%. 새 추론만 계산하며 미감지·멈춤은 정상등을 끈다.

녹음·추론은 시도마다 전용 자식 그룹과 파이프를 새로 만들며 정답을 worker에 전하지 않는다. C는 녹음 중 빨간 LED 점멸을 계속한다. recorded, 오류, 타임아웃에 스피커를 복구한다. 일치한 단어만 성공시킨다. SIGTERM/Ctrl-C 시 자식 그룹, 오디오, 카메라, LED와 LCD 백라이트를 정리한다.

## 자동 시작

이 Pi의 프로젝트 경로용 사용자 단위는 deploy/pi-drowsiness.service에 있다. `systemctl --user enable --now "$PWD/deploy/pi-drowsiness.service"`로 등록한다. 자동 로그인 뒤 홈을 표시한다. `systemctl --user stop pi-drowsiness`와 `systemctl --user start pi-drowsiness`로 제어하고 `journalctl -b _SYSTEMD_USER_UNIT=pi-drowsiness.service`로 본다. LCD에서 선택한 미션은 재시작해도 유지된다. 실측 결과와 남은 검증은 상위 폴더 results/REPORT.md를 본다.
