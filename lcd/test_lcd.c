
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lcd_controller.h"

static void wait_screen(bool mock)
{
    if (!mock)
        sleep(2);
}


int main(int argc, char *argv[])
{
    bool mock =
        argc > 1 &&
        strcmp(argv[1], "--mock") == 0;

    if (lcd_init(mock) < 0) {

        fprintf(stderr, "LCD init failed.\n");

        return EXIT_FAILURE;
    }

    lcd_show_normal();
    wait_screen(mock);

    lcd_show_warning();
    wait_screen(mock);

    lcd_show_alert();
    wait_screen(mock);

    lcd_show_math("7 * 8 = ?");
    wait_screen(mock);

    lcd_show_input("5");
    wait_screen(mock);

    lcd_show_input("56");
    wait_screen(mock);

    lcd_show_result(true);
    wait_screen(mock);

    lcd_show_word("간장 공장 공장장");
    wait_screen(mock);

    lcd_show_listening();
    wait_screen(mock);

    lcd_show_processing();
    wait_screen(mock);

    lcd_show_result(false);
    wait_screen(mock);

    lcd_close();

    return EXIT_SUCCESS;
}
