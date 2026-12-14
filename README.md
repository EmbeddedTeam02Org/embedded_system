<h1 align="center">On-Device Drowsiness Detection System</h1>

<p align="center">Real-Time Eye Monitoring with Math and Voice Challenges on Raspberry Pi 5</p>

<p align="center">
  <img src="https://img.shields.io/badge/Raspberry%20Pi%205-112B3C?style=for-the-badge&amp;logo=raspberrypi&amp;logoColor=67E2CF" alt="Raspberry Pi 5" />
  <img src="https://img.shields.io/badge/C-112B3C?style=for-the-badge&amp;logo=c&amp;logoColor=67E2CF" alt="C" />
  <img src="https://img.shields.io/badge/Python-112B3C?style=for-the-badge&amp;logo=python&amp;logoColor=67E2CF" alt="Python" />
  <img src="https://img.shields.io/badge/MediaPipe-112B3C?style=for-the-badge&amp;logo=mediapipe&amp;logoColor=67E2CF" alt="MediaPipe" />
  <img src="https://img.shields.io/badge/whisper.cpp-112B3C?style=for-the-badge&amp;logo=cplusplus&amp;logoColor=67E2CF" alt="whisper.cpp" />
</p>

<p align="center">
  <img src="docs/figures/lcd-screens.png" width="984" alt="시작 메뉴, 수학 미션, 음성 미션 카운트다운">
</p>

라즈베리파이 5가 최근 10초 동안 얼굴이 보인 시간 중 양쪽 눈을 감은 비율을 계산합니다. 위험 단계에 들어서면 눈을 다시 떠도 경보가 이어지며, 리모컨으로 곱셈 문제를 풀거나 화면에 표시된 영단어를 정확히 말하면 경보가 해제됩니다.

실제 카메라 시험에서 감시 속도는 **24.59~25.00 FPS**였고, 수학과 음성 미션을 각각 두 번 완주했습니다(시험 버전 `32013e9`).

[시스템 구성](#시스템-구성) · [Pi 실측 결과](#pi-실측-결과) · [실제 배선](#실제-배선) · [빌드와 실행](#빌드와-실행) · [데모 영상](#데모-영상)

## 시스템 구성

![Raspberry Pi 5 안에서 Python 영상 프로세스의 MediaPipe가 좌우 눈 감김을 추정합니다. C 음성 프로세스는 녹음과 무음 검사를 맡고, 자식인 C++ 음성 인식 프로세스(whisper-cli)는 WAV 파일을 영어 단어로 전사합니다. 눈 점수는 영상 프로세스에서, 녹음 상태와 인식 결과는 음성 프로세스에서 각각 C 제어기로 전달됩니다.](https://raw.githubusercontent.com/EmbeddedTeam02Org/embedded_system/412745f8fb7ba459f96f2aa258c5016430dd46b9/docs/figures/system.png)

**그림 1. 두 온디바이스 AI와 C 제어기.** 영상 경로에서는 MediaPipe Face Landmarker가 좌우 눈 감김 점수를 구합니다. 음성 경로에서는 C 음성 프로세스가 whisper.cpp의 `whisper-cli`를 자식으로 실행해 영어 단어를 인식합니다. C 제어기는 두 프로세스의 파이프에서 각각 눈 점수와 녹음 상태·인식 결과를 받아 LCD·LED·스피커를 제어합니다. [구조도 원본](docs/figures/system.svg)

### 눈을 감으면 언제 경보가 울리나요?

Picamera2로 받은 640×480 영상에서 MediaPipe Face Landmarker가 한 사람의 왼눈·오른눈 점수(`eyeBlinkLeft`, `eyeBlinkRight`)를 구합니다. 두 눈의 감김 정도를 따로 얻을 수 있어 한쪽 눈만 감은 프레임을 구분하기에 적합합니다. **두 점수가 모두 0.35 이상**이면 두 눈을 감은 것으로 봅니다. [영상 추론 코드](workers/vision.py)

C 제어기는 최근 **10초** 안에서 *눈을 감은 시간 / 얼굴을 관측한 시간*을 계산합니다. 예를 들어 얼굴을 10초 내내 관측했다면, 그중 3초를 감았을 때 주의, 6초를 감았을 때 위험입니다. 얼굴이 사라지거나 프레임 간격이 500 ms를 넘으면 그 사이 시간은 분모에서도 뺍니다. 창의 경계에서는 겹치는 시간만 더하고, 중복·역순·오래된 결과는 버립니다. [시간 계산 코드](detection.c) · [판정 설정](settings.env)

| 단계 | 판정 조건 | LCD와 상태등 | 소리 |
|---|---|---|---|
| 관측 대기 | 얼굴 미감지 또는 유효 관측 5초 미만 | 얼굴 없음 / 관측 중 · 소등 | 무음 |
| 정상 | 유효 관측 5초 이상, 감김률 30% 미만 | 정상 · 초록 점등 | 무음 |
| 주의 | 감김률 30% 이상 60% 미만 | 주의 · 노랑 500 ms 간격 점멸 | 550 Hz 두 번. 5초 안에 다시 주의에 들어오면 생략 |
| 위험 | 감김률 60% 이상 확정 | 선택한 미션 · 빨강 125 ms 간격 점멸 | 팀 경보 음악 반복 |

첫 판정부터 60%를 넘어도 **주의를 최소 1초 표시한 뒤** 위험 미션을 엽니다. 이미 주의가 1초 이상 이어졌다면 즉시 미션을 엽니다. 위험이 확정된 뒤에는 눈을 뜨거나 얼굴이 화면 밖으로 나가도 경보가 계속됩니다.

### 미션은 어떻게 통과하나요?

**수학 미션**에서는 한 자리 수 두 개를 곱합니다. 예를 들어 `7 × 1`에 `0`을 제출하면 같은 문제가 남고 경보가 계속됩니다. 리모컨 숫자로 답을 입력하고, ←로 한 자리를 지우고, OK로 제출합니다.

**음성 미션**에서는 목표 단어 아래에 큰 숫자로 **3 → 2 → 1**이 뜹니다. ‘녹음 중’이 보일 때 단어를 말합니다. Pi에서 실행할 수 있고 짧은 영어 발화를 로컬에서 전사할 수 있어 whisper.cpp의 tiny 모델을 선택했습니다. 정답을 모델에 힌트로 주지 않고, 인식 결과에서 대소문자·양끝 공백·구두점을 정리한 뒤 단어 하나가 일치하는지 확인합니다. 오답이나 무음이면 같은 단어로 카운트다운이 다시 시작됩니다. [LCD 크기로 보기](docs/figures/countdown.png) · [음성 처리 코드](workers/voice.c)

### 녹음과 경보를 함께 제어하는 방법

![음성 미션 시퀀스. 카운트다운 후 스피커를 멈추고, 첫 샘플을 받은 뒤에 녹음 중을 표시합니다. 녹음이 끝나면 경보를 먼저 재개하고 전사 결과를 기다립니다.](docs/figures/voice-sequence.png)

**그림 2. 음성 미션의 동기화.** 스피커는 마이크를 준비하고 3초간 녹음하는 동안만 멈춥니다. 빨간 LED는 계속 점멸하고, 녹음이 끝나는 즉시 경보 음악이 돌아옵니다. [시퀀스 그림 원본](docs/figures/voice-sequence.svg)

| 프로세스 | 맡은 일 | 파이프로 전달하는 값 |
|---|---|---|
| Python 영상 | 감시 중 Picamera2 입력과 Face Landmarker 추론 | 프레임마다 순번, 촬영·추론 완료 시각, 얼굴 유무, 좌·우 눈 점수를 C 제어기로 보냅니다. |
| C 음성 | 시도마다 `arecord`로 16 kHz 모노 PCM을 수집하고 무음 검사 후 로컬 Whisper에 익명 WAV를 전달 | 첫 20 ms를 확보하면 `recording`, 3초 녹음이 끝나면 `recorded`, 전사가 끝나면 `result 단어`를 보냅니다. 무음이면 `result silence`를 보냅니다. |
| C 제어기 | 리모컨 입력, 졸음 단계, LCD·LED·스피커와 미션 상태 관리 | `poll`로 입력과 자식의 파이프를 함께 읽고 타이머를 갱신합니다. 현재 시도의 정답만 경보를 해제합니다. |

이렇게 역할을 나누면 Whisper가 단어를 인식하는 동안에도 제어기가 경보를 재생하고 입력을 받을 수 있습니다. 위험 미션에 들어갈 때는 경보와 화면을 먼저 켜고 영상 프로세스를 종료합니다. 음성 시도마다 별도 파이프와 프로세스 그룹을 두어 녹음 4.5초·인식 16초의 제한을 넘긴 작업을 정리합니다. 정답 뒤에는 약 1초간 성공을 표시하고 빈 관측 창에서 다시 시작합니다. [제어 루프](controller.c#L384) · [자식 프로세스와 파이프](process.c)

## Pi 실측 결과

감시 속도는 Pi에서 추론을 마친 프레임 수로 계산했습니다. 경보 지연은 별도 USB 마이크가 소리를 검출한 시각을 기준으로 삼았습니다. 위험음을 짧은 삑음에서 음악으로 바꾸고 주의 표시 시간을 추가하면서 측정 조건도 달라졌습니다.

| 제안 목표 / 검증 항목 | 측정 조건과 시작점 | 결과 |
|---|---|---|
| 감시 속도 ≥10 FPS | 실제 카메라. 초기 삑음 버전 2회 / C 판정 버전 `32013e9` 4회. 완료 프레임 수와 추론 완료 시각으로 계산 | 초기 25.01~25.03 FPS / C 판정 24.59~25.00 FPS. 현 버전 동일 조건 미측정 |
| 위험 조건 충족 → 실제 경보음 ≤3초 | 초기 삑음 버전, 실제 카메라·수학 2회. 조건 충족 프레임 촬영 → 마이크의 900 Hz 검출 | 232~316 ms (제어기 판정부터 200~240 ms). 검출 2, 미검출 0 |
| 같은 목표, C 판정 도입 후 | `32013e9`, 실제 카메라·수학 2회·음성 2회. 같은 시작점과 검출 방식 | 109~166 ms (판정부터 75~133 ms). 검출 3, 첫 600 ms 내 미검출 1 |
| 팀 위험 음원 지연 | `e3f6089`, 합성 눈 감김 1회. 위험 **재생 요청** → USB 마이크에서 곡의 첫 120 ms 파형 검출 | 76 ms. 검출 1, 미검출 0 |
| 주의 최소 1초 적용 후 | `0c4fc60`, 첫 판정이 위험인 합성 입력 2회. 주의 재생 요청 → 첫 주의음 검출 | 104 / 100 ms. 두 회차 모두 주의음 두 번 검출(검출 2, 미검출 0) |
| 같은 두 회차의 위험음 | 주의 재생 요청 → 위험 재생 요청. 별도로 위험 요청 뒤 600 ms 동안 곡의 시작 파형 확인 | **요청 간격** 1,002 / 1,003 ms. 위험 음악 검출 0, 미검출 2. 현 버전 실제 카메라 촬영 → 음향 지연 **미측정** |
| 판정 로직 회귀 비교 | 기존 Python과 새 C 판정에 미감지·경계·지연을 포함한 동일 시험 입력 사용 | 3,406/3,406건에서 프레임 수락 여부, 단계, 누적 시간이 일치 |

**실물에서 확인한 해제 과정.** 수학 시험에서는 오답 `0` 뒤 정답 `7`을 제출해 감시로 돌아갔습니다. 음성 시험의 목표는 `water`였고 전사는 `please → please → water`였습니다. 앞의 두 시도에서 경보가 유지됐고, 마지막 시도의 녹음 종료부터 정답 전사까지는 872 ms였습니다. 자동 녹음을 적용한 뒤에는 합성 위험 입력과 실제 USB 마이크로도 시험했습니다. 약 3.03초 뒤 녹음을 시작했고, 별도 시험에서 리모컨 입력 없이 네 번째 시도의 `hello`를 인식해 해제했습니다.

음향 측정에는 ALSA 버퍼와 20 ms 분석 블록의 지연이 포함됩니다. 파형을 검출하지 못한 회차의 지연은 알 수 없습니다. 자동 카운트다운 버전에서 실제 카메라로 두 미션을 다시 완주한 결과와 사람별 졸음 인식 정확도도 미측정입니다. [시험 방법과 전체 결과](results/REPORT.md) · [실물 이벤트 로그](results/pi-events.log)

## 실제 배선

![최종 회로도. IR 수신기와 LED의 브레드보드 배선, SPI LCD의 헤더 핀, 스피커·마이크·카메라의 연결 경로](docs/figures/wiring.png)

**그림 3. 최종 실물 배선도.** 그림의 LCD 단자 아래 숫자는 40핀 헤더에서의 물리적 위치입니다. 표의 BCM은 코드에서 쓰는 GPIO 번호입니다. [원본 크기로 보기](docs/figures/wiring.png)

| 부품 | 신호 | BCM / 물리 핀 또는 연결 경로 |
|---|---|---|
| IMX708 카메라 | 영상 | CSI 리본 → Pi CAM/DISP |
| IR 수신기 | OUT, VCC, GND | OUT **23 / 16**. 오른쪽 전원 레일은 물리 **17번(3.3 V)**과 **9번(GND)**에 연결 |
| ST7789V LCD | DIN, SCK, CS | SPI0 MOSI **10 / 19**, SCLK **11 / 23**, CE0 **8 / 24** |
| LCD 제어·전원 | D/C, RST, BL, VCC, GND | D/C **25 / 22**, RST **22 / 15**, BL **24 / 18**. VCC 물리 **1번(3.3 V)**, GND **6번** |
| 상태 LED | 초록, 노랑, 빨강 | **17 / 11**, **27 / 13**, **26 / 37**. 각각 GPIO → 1 kΩ → 애노드, 캐소드 → GND |
| 독립 핀 마이크 | 녹음 | AB13X → Pi USB |
| SDS-1000U 스피커 | 소리·전원 | Pi USB → PILLAR 헤드폰 단자 → 스피커 3.5 mm 플러그. 스피커 USB 전원선은 별도 5 V 전원에 연결 |

## 설계 변경과 시행착오

제안한 10초 관측 창과 두 미션은 유지했습니다. 초기 시제품의 GPIO 부저와 1602A 문자 LCD는 **팀 음원을 재생할 스피커**와 **한글 문제·답을 함께 표시할 SPI LCD**로 교체했습니다. 키보드로 풀던 퀴즈는 리모컨 곱셈 문제로, 한국어 문장·TTS 시제품은 화면의 영어 단어를 말하는 미션으로 바꿨습니다. 팀별 시제품을 합치면서 단계 판정도 C로 옮겨 한 제어기가 경보와 해제를 결정하게 했습니다.

- **처음부터 위험이면 주의음을 건너뛰었습니다.** 실제 두 회차에서 첫 유효 판정의 감김률이 약 93%, 99%였습니다. 위험 판정을 기억한 채 먼저 주의를 1초간 표시하도록 고쳤습니다. 정답 후에는 이 타이머도 초기화합니다.
- **음성 미션을 푸는 동안 카메라가 계속 추론했습니다.** 이전 버전은 합성 위험 입력 뒤에도 실제 카메라 추론을 2초간 50회 더 수행했습니다. 미션 진입 시 영상 프로세스에 종료를 요청하도록 바꾼 뒤, 실물 음성 시험에서 정답 전까지 영상 프로세스가 다시 뜨지 않는 것을 확인했습니다.
- **‘녹음 중’이라는 안내와 마이크 준비 시점이 달랐습니다.** 첫 PCM 블록을 확보한 뒤에만 안내를 띄우도록 바꿨습니다. 표시 직후 재생한 `water`의 첫 120 ms 파형이 실제 녹음에 남았습니다.

**남은 한계.** 현재 눈 점수 기준은 모든 사용자에게 0.35로 같습니다. 얼굴이 보이지 않을 때는 졸음을 판단할 수 없고, 조명·안경·개인별 오경보율을 검증할 정답 데이터도 부족합니다. 다음 시험에서는 이 조건을 나눠 오경보율을 기록하고, 마이크 위치를 고정해 현재 위험 음원의 지연을 다시 측정할 필요가 있습니다.

## 빌드와 실행

검증 장비는 Raspberry Pi 5 Model B Rev 1.0, Debian 13 ARM64입니다. C 제어기는 GCC 14.2.0과 GNU Make로 빌드했습니다. 영상에는 Python 3.13.5, Picamera2 0.3.37, 팀 가상환경의 MediaPipe 1.2.3과 NumPy 2.2.4를 사용했습니다. 음성은 ALSA와 whisper.cpp `d2c6f05a`에서 다국어 tiny 모델을 영어 모드로 실행합니다.

### 1. 통합 브랜치 빌드

```sh
git clone --single-branch --branch integration/pi5-speaker \
  https://github.com/EmbeddedTeam02Org/embedded_system.git
cd embedded_system
sudo apt install build-essential linux-libc-dev python3-pil fonts-noto-cjk ffmpeg \
  alsa-utils ir-keytable python3-picamera2 python3-venv python3-numpy
make -j2
make check
```

빌드할 때 팀 얼굴 모델을 `assets/`에서 `models/face_landmarker.task`로 복원하고 SHA-256을 검사합니다. FFmpeg는 경보 음악을 WAV로 변환하고, Pillow는 Noto CJK 글꼴로 LCD 글자를 만듭니다. 다른 글꼴은 `LCD_FONT`와 `LCD_FONT_INDEX`로 지정할 수 있습니다. [빌드 규칙과 모델 해시](Makefile)

### 2. 영상 환경과 Whisper 모델 확인

팀 Pi에서는 기존 `venv_mp`와 whisper.cpp를 그대로 사용합니다. 새 Pi에서는 `python3 -m venv --system-site-packages .venv`로 배포판 Picamera2를 읽을 수 있는 환경을 만들고, 해당 Python·ARM64와 호환되는 MediaPipe Tasks 설치본을 준비합니다. 이 환경을 쓰려면 프로젝트 루트에서 `export VISION_PY="$PWD/.venv/bin/python"`을 실행합니다.

Whisper가 없는 장치에서는 다음 명령으로 검증에 사용한 CLI와 모델을 준비합니다. 다운로드는 설치할 때 한 번 필요합니다.

```sh
sudo apt install cmake
export WHISPER_ROOT="$HOME/whisper.cpp"
git clone https://github.com/ggml-org/whisper.cpp.git "$WHISPER_ROOT"
git -C "$WHISPER_ROOT" checkout d2c6f05a
cmake -S "$WHISPER_ROOT" -B "$WHISPER_ROOT/build"
cmake --build "$WHISPER_ROOT/build" --target whisper-cli -j2
bash "$WHISPER_ROOT/models/download-ggml-model.sh" tiny
```

`WHISPER_CLI`와 `WHISPER_MODEL_PATH`의 기본값은 각각 `$WHISPER_ROOT/build/bin/whisper-cli`, `$WHISPER_ROOT/models/ggml-tiny.bin`입니다. 설치 위치가 다르면 아래 설정을 읽기 전에 경로를 지정합니다. [실행 설정](settings.env)

```sh
set -a
. ./settings.env
set +a
"$VISION_PY" -c 'from picamera2 import Picamera2; from mediapipe.tasks.python.vision import FaceLandmarker'
test -r "$FACE_MODEL" && test -x "$WHISPER_CLI" && test -r "$WHISPER_MODEL_PATH"
```

### 3. GPIO23 리모컨과 USB 오디오 설정

전원을 끈 상태에서 배선합니다. SPI와 IR을 처음 설정한다면 `/boot/firmware/config.txt`를 백업한 뒤 기존 `[all]` 아래에 다음 값이 한 번씩 있는지 확인합니다. 부팅 설정을 변경했다면 재부팅합니다. 팀 Pi의 실행 계정은 `spi`, `gpio`, `input`, `video`, `audio` 그룹을 사용합니다.

```ini
[all]
dtparam=spi=on
dtoverlay=gpio-ir,gpio_pin=23
```

리모컨 수신기의 RC 번호는 부팅마다 달라질 수 있습니다. 아래 명령은 이름으로 GPIO 수신기를 골라 NEC를 활성화합니다. 1·2·OK를 순서대로 눌러 `0x16`, `0x19`, `0x40`을 확인하고 Ctrl+C로 종료합니다. 팀 Pi는 udev 규칙으로 부팅 시 같은 수신기에 NEC를 적용합니다. [앱의 수신기 선택 코드](hw.c)

```sh
for dev in /sys/class/rc/rc*; do
  if grep -qx 'DRV_NAME=gpio_ir_recv' "$dev/uevent"; then
    sudo ir-keytable -s "${dev##*/}" -p nec -t
  fi
done
```

두 USB 카드 모두 재생과 녹음을 지원합니다. `aplay -l`과 `arecord -l`로 ID를 찾고 실물로 출력과 입력을 각각 확인합니다. 팀 Pi에서 검증한 설정은 다음과 같습니다.

| 설정 | 연결 장치 | ALSA 장치 |
|---|---|---|
| `SPEAKER` | PILLAR → SDS-1000U | `plughw:CARD=Device,DEV=0` |
| `MIC` | AB13X 핀 마이크 | `plughw:CARD=Audio,DEV=0` |

### 4. 장치 점검과 실행

자동 시작 서비스가 켜져 있다면 수동 시험 전에 `systemctl --user stop pi-drowsiness`로 중지합니다. 프로젝트 루트에서 일반 사용자로 실행합니다.

| 명령 | 용도 |
|---|---|
| `./build/check keys` / `./build/check led` | 리모컨·LCD 확인 / 초록·노랑·빨강 LED 개별 점등 |
| `./build/check audio` | 팀 카드 ID로 AB13X에 한 쌍, PILLAR에 두 쌍의 시험음을 재생한 뒤 두 입력을 5초 녹음 |
| `./run` | **시작 / 설정** 홈에서 ↑↓로 이동하고 OK로 선택. 미션은 `~/.pi-drowsiness/mission`에 저장 |
| `./run --check-watch` / `./run --simulate` | 실제 카메라 감시부터 실행 / 하드웨어 없이 상태 전이 시험 |

음향 지연을 재측정하려면 `./run --check-watch 2>live.log`로 시작하고, 같은 환경을 읽은 다른 터미널에서 `python3 tools/sound_probe.py --controller-log live.log`를 위험 판정 전에 실행합니다. 자동 시작을 등록할 때는 서비스의 `WorkingDirectory`와 `ExecStart`를 설치 경로에 맞춘 뒤 `systemctl --user enable --now "$PWD/deploy/pi-drowsiness.service"`를 실행합니다. [서비스 파일](deploy/pi-drowsiness.service)

## 데모 영상

**촬영 예정 · 1분 55초.** 영상 업로드 위치는 이 브랜치의 `demo/pi5-drowsiness.mp4`입니다.

| 구간 | 장면 |
|---|---|
| 0:00–0:15 | 카메라·스피커·독립 마이크와 LCD를 보여 주고 리모컨으로 수학 미션 선택 |
| 0:15–0:50 | 눈 감김 → 노란 주의등과 삐삑 → 빨간 위험등과 음악. 수학 오답 뒤 정답으로 해제 |
| 0:50–1:40 | 음성 미션 선택 후 다시 위험 유발. 3·2·1 자동 녹음, 녹음 중 음악 정지, 오답 뒤 자동 재시도와 정답 해제 |
| 1:40–1:55 | 새 감시 회차와 얼굴을 치웠을 때의 ‘얼굴 없음’ 표시 |

## 팀원과 역할

| 팀원 | 담당 |
|---|---|
| 정선우 (`tjsdn`) | 카메라 입력, Face Landmarker 눈 점수 추출·파이프 송신, 스피커 제어 시제품 |
| 구근호 (`geunho`) | USB 마이크 녹음, 로컬 Whisper 연동, 음성 미션 시제품 |
| 박성민 (`psm`) | IR 키 매핑과 곱셈 퀴즈, 팀 얼굴 모델·위험 음원 제공 |
| 정지유 (통합) | 최종 배선, C 제어기와 LCD 메뉴, 장치·AI 통합 및 Pi 실물 시험 |
