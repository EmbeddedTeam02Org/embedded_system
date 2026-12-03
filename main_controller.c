#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <gpiod.h>

// 라즈베리파이 5 GPIO 칩 경로 (gpiodetect 명령으로 pinctrl-rp1 칩 번호 확인)
#define CHIP_NAME "/dev/gpiochip0"
#define PIN_BUZZER 18  // 피에조 부저 (1단계 주의 경고)
#define PIN_IR_IN  17  // IR 수신기 (OK 버튼 감지)

typedef enum {
    STATE_NORMAL = 0,
    STATE_WARNING = 1,
    STATE_ALERT = 2,
    STATE_MISSION = 3
} SystemState;

volatile SystemState current_state = STATE_NORMAL;
pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;
pid_t alarm_pid = -1;
int fd_c_to_ai = -1;

// libgpiod v2용 라인 요청 헬퍼 함수
struct gpiod_line_request* request_gpio_line(const char *chip_path, unsigned int offset, enum gpiod_line_direction dir, enum gpiod_line_value init_val) {
    struct gpiod_chip *chip = gpiod_chip_open(chip_path);
    if (!chip) return NULL;

    struct gpiod_line_settings *settings = gpiod_line_settings_new();
    gpiod_line_settings_set_direction(settings, dir);
    if (dir == GPIOD_LINE_DIRECTION_OUTPUT) {
        gpiod_line_settings_set_output_value(settings, init_val);
    }

    struct gpiod_line_config *line_cfg = gpiod_line_config_new();
    gpiod_line_config_add_line_settings(line_cfg, &offset, 1, settings);

    struct gpiod_request_config *req_cfg = gpiod_request_config_new();
    gpiod_request_config_set_consumer(req_cfg, "drowsy_ctrl");

    struct gpiod_line_request *request = gpiod_chip_request_lines(chip, req_cfg, line_cfg);

    gpiod_request_config_free(req_cfg);
    gpiod_line_config_free(line_cfg);
    gpiod_line_settings_free(settings);
    gpiod_chip_close(chip);

    return request;
}

void send_to_python(const char *cmd) {
    if (fd_c_to_ai >= 0) {
        write(fd_c_to_ai, cmd, strlen(cmd));
    }
}

void start_speaker_alarm() {
    if (alarm_pid > 0) return;
    if (access("alarm.wav", F_OK) != 0) {
        printf("[C 알람] alarm.wav 없음 -> 스피커 재생 생략 (시뮬레이션 계속)\n");
        return;
    }
    alarm_pid = fork();
    if (alarm_pid == 0) {
        while (1) {
            system("aplay -q alarm.wav 2>/dev/null");
            usleep(100000);
        }
        exit(0);
    }
}

void stop_speaker_alarm() {
    if (alarm_pid > 0) {
        kill(alarm_pid, SIGKILL);
        waitpid(alarm_pid, NULL, 0);
        alarm_pid = -1;
        system("killall -q aplay 2>/dev/null");
    }
}

// 스레드 1: IR 수신기 OK 입력 감지
void* ir_input_thread(void* arg) {
    struct gpiod_line_request *ir_req = request_gpio_line(CHIP_NAME, PIN_IR_IN, GPIOD_LINE_DIRECTION_INPUT, GPIOD_LINE_VALUE_INACTIVE);
    if (!ir_req) {
        printf("[C 안내] IR 핀 초기화 생략 (키보드 'ok'로 테스트 가능)\n");
        return NULL;
    }

    enum gpiod_line_value prev_val = GPIOD_LINE_VALUE_ACTIVE;
    while (1) {
        enum gpiod_line_value val = gpiod_line_request_get_value(ir_req, PIN_IR_IN);
        if (prev_val == GPIOD_LINE_VALUE_ACTIVE && val == GPIOD_LINE_VALUE_INACTIVE) {
            pthread_mutex_lock(&state_mutex);
            if (current_state == STATE_ALERT) {
                printf("[C 제어] 리모컨 OK 감지 -> 알람 음소거 & 미션 시작\n");
                stop_speaker_alarm();
                current_state = STATE_MISSION;
                send_to_python("OK\n");
            }
            pthread_mutex_unlock(&state_mutex);
            usleep(300000);
        }
        prev_val = val;
        usleep(10000);
    }
    gpiod_line_request_release(ir_req);
    return NULL;
}

// 스레드 2: Python(AI/시뮬레이터)으로부터 상태 및 채점 결과 수신
void* ai_receiver_thread(void* arg) {
    int fd_ai_to_c = open("/tmp/ai_to_c", O_RDONLY);
    char buf[64];

    while (1) {
        int n = read(fd_ai_to_c, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            pthread_mutex_lock(&state_mutex);

            char *token = strtok(buf, "\n");
            while (token != NULL) {
                if (strcmp(token, "0") == 0 && current_state != STATE_MISSION) {
                    printf("[C 상태전이] -> STATE_NORMAL (0)\n");
                    current_state = STATE_NORMAL;
                    send_to_python("S0\n");
                } 
                else if (strcmp(token, "1") == 0 && current_state == STATE_NORMAL) {
                    printf("[C 상태전이] -> STATE_WARNING (1) : 부저 경고 작동\n");
                    current_state = STATE_WARNING;
                    send_to_python("S1\n");
                } 
                else if (strcmp(token, "2") == 0 && current_state < STATE_ALERT) {
                    printf("[C 상태전이] -> STATE_ALERT (2) : 위험 경보 & OK 대기\n");
                    current_state = STATE_ALERT;
                    start_speaker_alarm();
                    send_to_python("S2\n");
                }
                else if (strcmp(token, "SIM_OK") == 0 && current_state == STATE_ALERT) {
                    printf("[C 상태전이] -> STATE_MISSION (3) : 시뮬레이터 OK 수신 -> STT 시작\n");
                    stop_speaker_alarm();
                    current_state = STATE_MISSION;
                    send_to_python("OK\n");
                }
                else if (strcmp(token, "P") == 0) {
                    printf("[C 상태전이] -> STATE_NORMAL (0) : 음성 미션 통과(PASS)\n");
                    current_state = STATE_NORMAL;
                    send_to_python("S0\n");
                } 
                else if (strcmp(token, "F") == 0) {
                    printf("[C 상태전이] -> STATE_ALERT (2) : 음성 미션 실패(FAIL) -> 초기화\n");
                    current_state = STATE_ALERT;
                    start_speaker_alarm();
                    send_to_python("S2\n");
                }
                token = strtok(NULL, "\n");
            }
            pthread_mutex_unlock(&state_mutex);
        }
    }
    close(fd_ai_to_c);
    return NULL;
}

int main() {
    mkfifo("/tmp/ai_to_c", 0666);
    mkfifo("/tmp/c_to_ai", 0666);

    printf("[C 메인] Python UI/AI 워커 연결 대기 중...\n");
    fd_c_to_ai = open("/tmp/c_to_ai", O_WRONLY);
    printf("[C 메인] 파이프 연결 완료! 시스템 가동 시작\n");

    struct gpiod_line_request *buzzer_req = request_gpio_line(CHIP_NAME, PIN_BUZZER, GPIOD_LINE_DIRECTION_OUTPUT, GPIOD_LINE_VALUE_INACTIVE);

    pthread_t t_ir, t_ai;
    pthread_create(&t_ir, NULL, ir_input_thread, NULL);
    pthread_create(&t_ai, NULL, ai_receiver_thread, NULL);

    while (1) {
        pthread_mutex_lock(&state_mutex);
        SystemState st = current_state;
        pthread_mutex_unlock(&state_mutex);

        if (st == STATE_WARNING) {
            if (buzzer_req) gpiod_line_request_set_value(buzzer_req, PIN_BUZZER, GPIOD_LINE_VALUE_ACTIVE);
            usleep(150000);
            if (buzzer_req) gpiod_line_request_set_value(buzzer_req, PIN_BUZZER, GPIOD_LINE_VALUE_INACTIVE);
            usleep(150000);
        } else {
            if (buzzer_req) gpiod_line_request_set_value(buzzer_req, PIN_BUZZER, GPIOD_LINE_VALUE_INACTIVE);
            usleep(100000);
        }
    }

    if (buzzer_req) gpiod_line_request_release(buzzer_req);
    return 0;
}