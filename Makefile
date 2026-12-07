CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic
.PHONY: all check
all: build/controller build/check models/face_landmarker.task
build/glyphs.h build/alarm.wav build/warn.wav &: tools/assets.py ui.c controller.c device_check.c
	python3 tools/assets.py
build/controller: controller.c process.c process.h hw.c ui.c hw.h build/glyphs.h build/alarm.wav build/warn.wav
	$(CC) $(CFLAGS) controller.c process.c hw.c ui.c -o $@
build/check: device_check.c process.c process.h hw.c ui.c hw.h build/glyphs.h
	$(CC) $(CFLAGS) device_check.c hw.c ui.c process.c -o $@
models/face_landmarker.task:
	mkdir -p models
	git show snapshot/psm:face_landmarker.task > $@.tmp
	echo "64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff  $@.tmp" | sha256sum -c -
	mv $@.tmp $@
check: all
	python3 tools/test_controller.py
