# sudo ./main /dev/input/event4IR Math Quiz System

라즈베리파이 5 기반 졸음 감지 시스템에서 2단계 경고에 사용되는 수학 퀴즈 모듈이다.

IR 리모컨을 통해 사용자의 정답을 입력받으며, 무작위 사칙연산 문제를 생성하고 정답 여부를 검증한다. 전체 시스템과의 통합 및 LCD 출력 확장을 고려하여 각 기능을 모듈화하였다.

## 1. 개발 환경

| 항목       | 사용 환경                 |
| -------- | --------------------- |
| 하드웨어     | Raspberry Pi 5        |
| 운영체제     | Raspberry Pi OS       |
| 개발 언어    | C                     |
| 컴파일러     | GCC                   |
| IR 수신기   | VS1838B (38kHz)       |
| IR 통신 도구 | ir-keytable           |
| 입력 인터페이스 | Linux evdev           |
| 출력 장치    | Terminal / LCD(연동 예정) |

## 2. 하드웨어 연결

VS1838B IR 수신기를 브레드보드 및 점퍼선을 이용해 Raspberry Pi 5에 연결한다.

VS1838B의 수신부를 정면으로 바라보았을 때 왼쪽부터 Vout, GND, VCC 순서이다.

| VS1838B | Raspberry Pi 5 | 물리적 핀 번호 |
| ------- | -------------- | -------- |
| Vout    | GPIO 23 (BCM)  | 16       |
| GND     | GND            | 6        |
| VCC     | 3.3V           | 1        |

초기에는 GPIO 18을 사용하였으나, 기존 PWM 사용 이력 및 GPIO 설정 충돌 가능성을 배제하기 위해 GPIO 23으로 변경하였다.

Raspberry Pi의 GPIO는 3.3V 로직을 사용하므로 5V 신호가 GPIO에 직접 입력되지 않도록 주의한다.

브레드보드의 전원 레일을 반드시 사용할 필요는 없으며, 동일한 연결 그룹을 통해 직접 배선할 수 있다.

## 3. Raspberry Pi 환경 설정

### 3.1. LIRC 비활성화 및 제거

본 프로젝트에서는 별도의 LIRC 데몬 대신 Linux 커널의 IR 수신 기능과 ir-keytable을 사용한다.

기존에 LIRC가 설치되어 있다면 다음 명령어를 통해 비활성화할 수 있다.

```
sudo systemctl disable --now lircd.service
sudo systemctl disable --now lircd.socket
sudo systemctl disable --now lircd-uinput.service
sudo systemctl disable --now lircmd.service
```

LIRC 패키지를 완전히 제거하려면 다음 명령어를 실행한다.

```
sudo apt purge lirc
sudo apt autoremove
```

LIRC 패키지의 제거는 필수 사항이 아니다.

또한 패키지를 제거하더라도 `/dev/lirc0`이 존재할 수 있다. 이는 Linux 커널이 제공하는 IR 장치 인터페이스이므로 삭제할 필요가 없다.

### 3.2. IR 통신 관련 패키지 설치

```
sudo apt update
sudo apt install ir-keytable v4l-utils
```

- ir-keytable: IR 프로토콜 설정 및 스캔 코드 확인
- ir-ctl: 복조된 RAW IR 신호 확인

### 3.3. GPIO IR 수신 설정

다음 명령어를 통해 Raspberry Pi의 설정 파일을 수정한다.

```
sudo nano /boot/firmware/config.txt
```

`[all]` 영역에 다음 설정을 추가한다.

```
dtoverlay=gpio-ir,gpio_pin=23,gpio_pull=up
```

기존에 GPIO 18을 사용하는 gpio-ir 설정이 있다면 중복되지 않도록 기존 설정을 변경한다.

gpio-ir-tx는 IR 송신용 설정이므로 수신 목적으로 사용하지 않는다.

설정 파일 저장 후 Raspberry Pi를 재부팅한다.

```
sudo reboot
```

### 3.4. GPIO 상태 확인

```
pinctrl get 23
```

정상적인 입력 설정 및 대기 상태의 출력 예시는 다음과 같다.

```
23: ip pu | hi // GPIO23 = input
```

| 표시 | 의미        |
| -- | --------- |
| ip | 입력 모드     |
| pu | 내부 풀업 활성화 |
| hi | HIGH 상태   |
| op | 출력 모드     |
| lo | LOW 상태    |

IR 수신에 사용하는 GPIO는 입력 모드로 설정되어 있어야 한다.

### 3.5. IR 수신 장치 확인

```
sudo ir-keytable
```

출력 결과 중 gpio_ir_recv 장치를 확인한다.

출력 예시:

```
Found /sys/class/rc/rc2/ with:
    Name: gpio_ir_recv
    Driver: gpio_ir_recv
    Input device: /dev/input/event4
    LIRC device: /dev/lirc0
```

- rc2: IR 수신 장치 식별자
- /dev/input/event4: 디코딩된 IR 이벤트 수신 장치
- /dev/lirc0: RAW IR 신호 수신 장치

장치 번호는 시스템 환경 및 재부팅에 따라 변경될 수 있으므로 실행 전에 확인한다.

### 3.6. IR 프로토콜 활성화

```
sudo ir-keytable -s rc2 -p all
```

모든 지원 IR 프로토콜을 활성화한다.

다음 명령어를 통해 리모컨의 스캔 코드를 확인할 수 있다.

```
sudo ir-keytable -s rc2 -t
```

또는 다음과 같이 한 번에 실행할 수 있다.

```
sudo ir-keytable -s rc2 -p all -t
```

리모컨 버튼 입력 시 스캔 코드가 출력되면 정상적으로 신호가 수신된 것이다.

### 3.7. RAW IR 신호 확인

스캔 코드가 출력되지 않을 경우 다음 명령어를 통해 RAW 신호를 확인한다.

```
sudo ir-ctl -d /dev/lirc0 -r
```

출력 예시:

```
pulse 9000
space 4500
pulse 560
space 560
```

ir-keytable은 디코딩된 스캔 코드를 확인하는 도구이며, ir-ctl은 복조된 펄스 및 공백의 지속 시간을 확인하는 도구이다.

### 3.8. IR 인터럽트 확인

IR 신호가 정상적으로 수신되지 않을 경우 GPIO 인터럽트 발생 여부를 확인한다.

```
watch -n 0.5 'grep ir-recv-irq /proc/interrupts'
```

리모컨을 누를 때 인터럽트 횟수가 증가하는지 확인한다.

인터럽트 횟수가 증가하지 않는다면 GPIO 설정, 수신기 배선, 전원 공급 및 리모컨의 적외선 송신 여부를 확인한다.

## 4. IR 리모컨 스캔 코드

실제 사용 중인 리모컨의 버튼별 스캔 코드는 다음과 같다.

| 버튼    | Scan Code | 기능            |
| ----- | --------- | ------------- |
| 0     | 0x52      | 숫자 0 입력       |
| 1     | 0x16      | 숫자 1 입력       |
| 2     | 0x19      | 숫자 2 입력       |
| 3     | 0x0D      | 숫자 3 입력       |
| 4     | 0x0C      | 숫자 4 입력       |
| 5     | 0x18      | 숫자 5 입력       |
| 6     | 0x5E      | 숫자 6 입력       |
| 7     | 0x08      | 숫자 7 입력       |
| 8     | 0x1C      | 숫자 8 입력       |
| 9     | 0x5A      | 숫자 9 입력       |
| \*    | 0x42      | 마지막 숫자 삭제     |
| #     | 0x4A      | 입력 전체 초기화     |
| OK    | 0x40      | 입력 시작 및 정답 제출 |
| LEFT  | 0x44      | 마지막 숫자 삭제     |
| RIGHT | 0x43      | 예비 기능         |
| UP    | 0x46      | 예비 기능         |
| DOWN  | 0x15      | 예비 기능         |

리모컨의 버튼 값과 실제 스캔 코드는 서로 일치하지 않으므로, ir_input.c에서 각 스캔 코드를 해당 버튼으로 매핑한다.

다른 리모컨을 사용할 경우 스캔 코드를 다시 측정한 후 매핑 정보를 수정해야 한다.

## 5. 프로젝트 파일 구조

```
ir_math/
├── test_main.c
│
├── ir_input.c
├── ir_input.h
│
├── math_quiz.c
├── math_quiz.h
│
├── display.c
├── display.h
│
├── math_controller.c
├── math_controller.h
│
└── README.md
```

### 5.1. 파일별 역할

| 파일                | 역할                                   |
| ----------------- | ------------------------------------ |
| test_main.c       | 수학 퀴즈 모듈의 독립 실행 및 테스트                |
| ir_input.c        | IR 수신, 스캔 코드 변환, 반복 입력 방지 및 숫자 입력 처리 |
| ir_input.h        | IR 입력 자료구조 및 외부 인터페이스 정의             |
| math_quiz.c       | 랜덤 사칙연산 문제 생성 및 정답 검증                |
| math_quiz.h       | 수학 문제 자료구조 및 외부 인터페이스 정의             |
| display.c         | 문제, 입력값, 정답 여부 등의 화면 출력              |
| display.h         | 화면 출력 인터페이스 정의                       |
| math_controller.c | 수학 퀴즈의 시작, 진행, 종료 및 성공 이벤트 관리        |
| math_controller.h | 외부 시스템에서 수학 퀴즈를 제어하기 위한 인터페이스        |
| README.md         | 환경 설정 및 모듈 사용 방법 설명                  |

## 6. 시스템 구조

```
test_main.c / 통합 main.c
            |
            v
    math_controller
            |
    +-------+--------+
    |       |        |
    v       v        v
ir_input math_quiz display
    |                |
    v                v
 VS1838B       Terminal / LCD
```

math_controller는 IR 입력, 문제 생성 및 정답 검증, 화면 출력 모듈을 제어한다.

외부 시스템은 각 하위 모듈을 직접 제어하지 않고 math_controller의 공개 인터페이스를 이용하여 수학 퀴즈를 실행할 수 있다.

## 7. 모듈별 구현 및 인터페이스 명세

### 7.1. ir_input

IR 리모컨을 통한 숫자 입력을 담당하는 모듈이다.

Linux의 `/dev/input/eventX` 장치에서 EV_MSC 및 MSC_SCAN 이벤트를 읽어 리모컨 버튼으로 변환한다.

별도의 LIRC 라이브러리를 사용하지 않으며 화면 출력 기능에도 의존하지 않는다.

주요 기능:

- IR 장치 초기화 및 종료
- 스캔 코드와 리모컨 버튼 매핑
- 동일 버튼 반복 입력 방지
- OK 버튼을 통한 입력 시작 및 제출
- 최대 8자리 숫자 입력
- 마지막 숫자 삭제 및 전체 초기화
- Non-blocking I/O 기반 입력 처리

#### 입력 상태

| 상태           | 설명          |
| ------------ | ----------- |
| IR_WAITING   | OK 버튼 입력 대기 |
| IR_INPUTTING | 숫자 입력 진행 중  |

#### 입력 이벤트

| 이벤트          | 반환값 | 설명        |
| ------------ | --: | --------- |
| IR_ERROR     |  -1 | 장치 오류 발생  |
| IR_NO_EVENT  |   0 | 새로운 입력 없음 |
| IR_STARTED   |   1 | 숫자 입력 시작  |
| IR_CHANGED   |   2 | 입력값 변경    |
| IR_SUBMITTED |   3 | 숫자 입력 확정  |

#### 공개 인터페이스

| 함수                                              | 역할                            |
| ----------------------------------------------- | ----------------------------- |
| ir_init(IRInput \*ir, const char \*device_path) | IR 장치 초기화. 성공 시 0, 실패 시 -1 반환 |
| ir_update(IRInput \*ir)                         | 입력 이벤트 확인 및 처리                |
| ir_get_input(const IRInput \*ir)                | 현재 입력 문자열 반환                  |
| ir_get_state(const IRInput \*ir)                | 현재 입력 상태 반환                   |
| ir_get_number(IRInput \*ir, int \*number)       | 제출된 숫자 반환 및 제출 상태 초기화         |
| ir_reset(IRInput \*ir)                          | 숫자 입력 상태 초기화                  |
| ir_close(IRInput \*ir)                          | IR 장치 종료 및 자원 해제              |

#### 반복 입력 방지

ir_input.h에 다음 상수가 정의되어 있다.

```
#define IR_REPEAT_MS 250
```

동일한 버튼이 250ms 이내에 반복 수신되면 해당 입력을 무시한다.

반복 입력이 무시되는 경우에도 마지막 수신 시간을 갱신하여 버튼을 길게 눌렀을 때 숫자가 계속 입력되는 현상을 줄인다.

sleep 또는 usleep을 사용하지 않으므로 반복 입력 방지 때문에 프로그램 실행이 중단되지 않는다.

단, 동일한 숫자를 빠르게 연속으로 누르는 경우에도 입력이 무시될 수 있으므로 실제 리모컨의 반복 신호 간격에 맞춰 조정해야 한다.

#### Non-blocking 처리

IR 장치를 다음과 같은 방식으로 연다.

```
open(device_path, O_RDONLY | O_NONBLOCK);
```

입력이 존재하지 않을 때 read 함수에서 무한정 대기하지 않도록 한다.

ir_update 함수는 한 번 호출될 때 최대 32개의 입력 이벤트를 처리한다. 따라서 연속적인 IR 이벤트가 발생하더라도 다른 모듈의 실행 기회를 확보할 수 있다.

### 7.2. math_quiz

무작위 수학 문제를 생성하고 사용자가 입력한 값이 정답인지 검증하는 모듈이다.

IR 입력 및 화면 출력 장치에 의존하지 않는다.

#### 수학 문제 자료구조

```
typedef struct {
    int operand1;
    int operand2;
    char quiz_operator;
    int answer;
} MathProblem;
```

| 멤버            | 설명        |
| ------------- | --------- |
| operand1      | 첫 번째 피연산자 |
| operand2      | 두 번째 피연산자 |
| quiz_operator | 연산자       |
| answer        | 문제의 정답    |

#### 문제 생성 규칙

| 연산  | 생성 규칙                  | 예시      |
| --- | ---------------------- | ------- |
| 덧셈  | 1\~30 사이의 두 수          | 17 + 24 |
| 뺄셈  | 1\~30 사이의 수, 음수 정답 방지  | 25 - 13 |
| 곱셈  | 1\~9 사이의 두 수           | 7 \* 8  |
| 나눗셈 | 정답과 제수를 먼저 생성하고 피제수 계산 | 56 / 8  |

나눗셈의 경우 다음 방식을 사용하여 나머지가 없는 문제를 생성한다.

```
피제수 = 정답 * 제수
```

정답과 제수의 범위가 각각 1\~9인 경우 피제수의 범위는 1\~81이다.

모든 문제의 정답은 0 이상의 정수이며, 음수 및 소수점 입력은 사용하지 않는다.

#### 공개 인터페이스

| 함수                                                       | 역할                              |
| -------------------------------------------------------- | ------------------------------- |
| math_init(void)                                          | 난수 생성 초기화                       |
| math_generate(void)                                      | 무작위 사칙연산 문제 생성 및 MathProblem 반환 |
| math_check(const MathProblem \*problem, int user_answer) | 정답 일치 여부를 bool 값으로 반환           |

### 7.3. display

수학 문제와 입력 상태 및 결과를 화면에 출력하는 모듈이다.

현재는 터미널을 이용하여 출력하며, 추후 LCD를 연결할 경우 출력 관련 구현을 LCD 제어 코드로 변경할 예정이다.

#### 공개 인터페이스

| 함수                                           | 역할              |
| -------------------------------------------- | --------------- |
| display_init(void)                           | 출력 장치 초기화       |
| display_close(void)                          | 출력 장치 종료        |
| display_clear(void)                          | 화면 초기화          |
| display_problem(const MathProblem \*problem) | 수학 문제 출력        |
| display_wait(void)                           | 입력 대기 메시지 출력    |
| display_input_start(void)                    | 입력 시작 메시지 출력    |
| display_input(const char \*input)            | 현재 입력값 출력       |
| display_submitted(int answer)                | 사용자가 제출한 답 출력   |
| display_result(bool correct)                 | 정답 또는 오답 메시지 출력 |

최종 시스템에서는 수학 퀴즈와 단어 퀴즈가 LCD를 공동으로 사용하므로, display 모듈을 공용 하드웨어 모듈로 변경할 수 있다.

LCD 초기화 및 종료는 전체 시스템에서 한 번씩 수행하도록 한다.

### 7.4. math_controller

수학 퀴즈 시스템의 전체 실행 흐름을 관리하는 컨트롤러이다.

기존 main.c에서 담당하던 수학 퀴즈 진행 로직을 분리하여 구현하였다.

주요 기능:

- IR 및 수학 문제 모듈 초기화
- 외부 요청에 따른 퀴즈 시작
- 무작위 수학 문제 생성
- IR 입력 상태에 따른 화면 갱신
- 정답 검증
- 오답 제출 시 동일한 문제 유지
- 정답 제출 시 퀴즈 종료
- 외부 시스템으로 성공 이벤트 전달
- 퀴즈 강제 종료
- IR 장치 오류 처리

#### 공개 인터페이스

| 함수                                             | 반환값  | 설명                        |
| ---------------------------------------------- | ---- | ------------------------- |
| math_controller_init(const char \*device_path) | int  | 초기화 성공 시 0, 실패 시 -1       |
| math_controller_start(void)                    | void | 새로운 수학 퀴즈 시작              |
| math_controller_update(void)                   | int  | 퀴즈 상태 갱신. 정상 시 0, 오류 시 -1 |
| math_controller_stop(void)                     | void | 퀴즈 강제 종료 및 입력 상태 초기화      |
| math_controller_is_active(void)                | bool | 현재 퀴즈 진행 여부 반환            |
| math_controller_take_success(void)             | bool | 정답 성공 이벤트 확인 및 소비         |
| math_controller_close(void)                    | void | IR 장치 및 내부 상태 정리          |

#### 인터페이스 사용 시 주의사항

math_controller_init 함수는 프로그램 초기화 시 호출한다.

math_controller_start 함수는 퀴즈 시작 요청이 발생했을 때 호출한다. 이미 퀴즈가 진행 중인 경우 기존 문제를 유지한다.

math_controller_update 함수는 메인 이벤트 루프에서 주기적으로 호출한다. 비활성 상태에서도 호출하여 이전 IR 입력이 버퍼에 쌓이지 않도록 한다.

math_controller_take_success 함수는 성공 이벤트를 한 번만 반환한다. 이벤트를 반환한 후에는 내부 성공 상태가 초기화된다.

새로운 퀴즈를 시작하거나 강제 종료하기 전에 필요한 성공 이벤트를 소비해야 한다.

math_controller_close 함수는 전체 프로그램 종료 시 호출한다.

현재 컨트롤러는 단일 인스턴스 및 단일 스레드 호출을 전제로 설계되어 있다. 여러 스레드에서 동시에 접근할 경우 별도의 동기화가 필요하다.

### 7.5. test_main

수학 퀴즈 모듈을 전체 시스템과 별도로 실행하고 검증하기 위한 테스트 프로그램이다.

주요 기능:

- math_controller 초기화
- display 초기화
- 수학 퀴즈 시작
- 메인 이벤트 루프 실행
- 성공 이벤트 확인
- 정답 제출 성공 시 테스트 프로그램 종료
- Ctrl+C 및 종료 신호 처리
- 모듈 자원 해제

전체 졸음 감지 시스템에 통합할 경우 test_main.c는 컴파일 대상에서 제외한다.

## 8. 퀴즈 실행 흐름

```
퀴즈 시작 요청
       |
       v
랜덤 수학 문제 생성
       |
       v
   문제 출력
       |
       v
  OK 버튼 입력
       |
       v
  숫자 입력 시작
       |
       v
  OK 버튼 재입력
       |
       v
    정답 검증
     /     \
   정답     오답
    |       |
    v       v
퀴즈 종료  동일 문제 유지
    |       |
    v       v
성공 이벤트 입력 대기
   반환
```

정답을 제출하면 성공 이벤트를 외부에 전달한다.

오답을 제출하면 기존 문제를 유지하고 다시 입력할 수 있도록 한다.

## 9. 컴파일 및 실행

### 9.1. 컴파일

ir_math 디렉터리에서 다음 명령어를 실행한다.

```
gcc -o main test_main.c math_controller.c ir_input.c math_quiz.c display.c
```

컴파일 경고까지 확인하려면 다음 명령어를 사용한다.

```
gcc -std=c11 -Wall -Wextra -o main test_main.c math_controller.c ir_input.c math_quiz.c display.c
```

헤더 파일은 각 C 파일에서 include하므로 컴파일 명령어에 별도로 작성하지 않는다.

### 9.2. 실행

IR 수신 장치 정보를 확인한다.

```
sudo ir-keytable
```

IR 프로토콜을 활성화한다.

```
sudo ir-keytable -s rc2 -p all
```

프로그램을 실행한다.

```
sudo ./main /dev/input/event4
```

rc2와 event4는 예시이며 실제 연결된 장치 번호에 맞게 변경해야 한다.

### 9.3. 실행 예시

```
=== IR Math Quiz ===

------------------------
Problem: 7 * 8 = ?
Press OK to start.
Input started.
Answer: 55
Submitted: 55
Wrong! Try again.

------------------------
Problem: 7 * 8 = ?
Press OK to start.
Input started.
Answer: 56
Submitted: 56
Correct!

[MAIN] Math quiz completed!
Display closed.
```

## 10. 전체 시스템 통합 방법

수학 퀴즈 모듈은 졸음 감지 시스템의 2단계 경고에서 사용된다.

전체 시스템의 경고 단계 관리, 부저 작동, 단어 퀴즈 및 Whisper 음성 인식은 수학 퀴즈 모듈 외부에서 관리한다.

```
전체 시스템 main.c
        |
        +-- 졸음 감지 (Python)
        |
        +-- 1단계 경고
        |       +-- 부저
        |
        +-- 2단계 경고
        |       +-- math_controller
        |       |       +-- IR 리모컨
        |       |       +-- 수학 문제
        |       |
        |       +-- word_controller
        |               +-- Whisper 음성 인식
        |               +-- 단어 문제
        |
        +-- 공용 출력
                +-- LCD
                +-- 스피커
```

수학 퀴즈와 단어 퀴즈는 입력 방식 및 정답 검증 방식이 다르므로 각각 독립적인 컨트롤러를 사용한다.

### 10.1. 초기화

전체 시스템 실행 시 다음 함수를 호출한다.

```
if (math_controller_init(device_path) < 0) {
    /* 초기화 오류 처리 */
}

display_init();
```

### 10.2. 수학 퀴즈 시작

2단계 경고에서 수학 퀴즈를 실행하기로 결정한 시점에 호출한다.

```
math_controller_start();
```

### 10.3. 메인 이벤트 루프

```
while (running) {

    /* 기타 시스템 상태 갱신 */

    if (math_controller_update() < 0) {
        /* IR 장치 오류 처리 */
    }

    if (math_controller_take_success()) {
        /* 수학 퀴즈 성공 이벤트 처리 */
    }

    /* 기타 하드웨어 및 IPC 처리 */
}
```

위 코드는 전체 시스템 통합을 위한 인터페이스 사용 예시이다.

실제 통합 시에는 poll 등의 대기 기능을 사용하여 CPU의 불필요한 사용을 방지해야 한다.

### 10.4. 퀴즈 강제 종료

경고 단계 변경 또는 외부 종료 요청이 발생하면 다음 함수를 호출할 수 있다.

```
math_controller_stop();
```

### 10.5. 프로그램 종료

```
math_controller_close();
display_close();
```

### 10.6. 통합 시 설계 원칙

- 수학 퀴즈는 외부 시스템의 경고 단계를 직접 변경하지 않는다.
- 수학 퀴즈는 정답 성공 이벤트만 외부에 전달한다.
- 부저 및 스피커 제어는 별도 모듈에서 담당한다.
- LCD는 수학 퀴즈와 단어 퀴즈가 공동으로 사용한다.
- 두 컨트롤러가 동시에 LCD에 출력하지 않도록 통합 시스템에서 관리한다.
- IR 입력 처리를 위해 전체 프로그램이 무한정 대기하지 않도록 한다.
- 카메라 기반 졸음 감지 및 Whisper 음성 인식은 독립적인 Python 프로세스로 실행할 수 있다.
- 실제 경고 해제 여부는 전체 시스템이 졸음 감지 상태를 고려하여 결정한다.

## 11. 개발 과정에서 발생한 문제 및 해결 방법

| 문제                           | 원인 또는 확인 사항                | 해결 방법                           |
| ---------------------------- | -------------------------- | ------------------------------- |
| Unable to attach BPF program | IR 수신 장치 선택 오류 가능성         | gpio_ir_recv 장치 확인 후 -s 옵션으로 지정 |
| Can't find -all bpf protocol | 명령어 옵션 입력 오류               | -p -all 대신 -p all 사용            |
| GPIO가 출력 모드로 설정됨             | 기존 GPIO 설정 충돌 가능성          | gpio-ir 설정 및 입력 모드 확인           |
| GPIO 18에서 신호 수신 실패           | 기존 PWM 설정 및 배선 문제 가능성      | GPIO 23으로 변경하여 테스트              |
| 리모컨 버튼 반복 입력                 | 동일 스캔 코드 반복 수신             | 시간 기반 반복 입력 필터 적용               |
| KEY_UNKNOWN 컴파일 오류           | Linux input 헤더의 매크로와 이름 충돌 | IR_KEY_UNKNOWN으로 변경             |
| operator 관련 오류               | 식별자 충돌 또는 컴파일 환경 문제 가능성    | quiz_operator로 변경               |
| 퀴즈 입력 중 프로그램 대기              | Blocking I/O 구조            | Non-blocking I/O 및 상태 기반 처리 적용  |
| 전체 시스템 통합의 어려움               | main에 퀴즈 진행 로직이 집중됨        | math_controller로 진행 로직 분리       |

## 12. 개발 현황

### 구현 코드 작성 완료

- [x] Raspberry Pi IR 수신 환경 설정
- [x] 리모컨 스캔 코드 매핑
- [x] 숫자 입력 및 수정
- [x] OK 버튼 기반 입력 시작 및 제출
- [x] 반복 입력 필터링
- [x] Non-blocking I/O
- [x] 무작위 사칙연산 문제 생성
- [x] 정답 및 오답 검증
- [x] 터미널 출력 모듈
- [x] 수학 퀴즈 컨트롤러
- [x] 외부 제어 인터페이스
- [x] 정답 성공 이벤트 반환

### 추가 개발 및 검증 예정

- [ ] 최신 컨트롤러 코드의 실기기 동작 검증
- [ ] 반복적인 퀴즈 시작 및 종료 테스트
- [ ] IR 수신 장치 연결 오류 테스트
- [ ] LCD 출력 구현
- [ ] 공용 LCD 인터페이스 통합
- [ ] 단어 퀴즈 컨트롤러와 통합
- [ ] 스피커 및 부저 모듈과 통합
- [ ] 졸음 감지 시스템과 통합
- [ ] 필요한 경우 스레드 및 IPC 연동

## 13. 향후 확장 방향

현재 수학 퀴즈 시스템은 독립적으로 실행할 수 있으며, 전체 시스템에서 호출할 수 있는 인터페이스를 제공한다.

LCD 연결 이후에는 display 모듈을 수정하고, 전체 시스템 통합 시에는 math_controller의 공개 인터페이스를 이용한다.

Non-blocking 입력 구조를 기반으로 다른 하드웨어 및 프로세스와 연동할 수 있도록 설계하였다.

실제 운전 환경에서는 리모컨 조작 및 퀴즈가 운전자의 주의를 분산시킬 수 있으므로 정차 상태에서 사용해야 한다. 또한 퀴즈 정답 여부만으로 졸음이 해소되었다고 판단하지 않는다.
