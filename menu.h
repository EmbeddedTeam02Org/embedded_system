#pragma once
#include "hw.h"
static inline void menu_screen(int settings, int choice, int voice)
{
    screen(settings ? "미션 설정" : "경보", settings ? "수학" : "시작", settings ? "음성" : "설정",
           settings ? "OK  저장" : (voice ? "미션  음성" : "미션  수학"), choice);
}
