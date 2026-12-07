
CC = gcc

CFLAGS = -Wall -Wextra -O2
CFLAGS += $(shell pkg-config --cflags freetype2)

LDLIBS = -lgpiod
LDLIBS += $(shell pkg-config --libs freetype2)

LCD_SRC = lcd/st7789v.c \
          lcd/graphics.c \
          lcd/lcd_controller.c

IR_SRC = ir_math/math_controller.c \
         ir_math/math_quiz.c \
         ir_math/ir_input.c \
         ir_math/display.c

.PHONY: all clean

all: lcd_test main

lcd_test: lcd/test_lcd.c $(LCD_SRC)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

main: ir_math/test_main.c $(IR_SRC) $(LCD_SRC)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f lcd_test main
