.DELETE_ON_ERROR:
CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Wpedantic
.PHONY: all check
all: build/controller build/voice build/check verify-model
build/glyphs.h build/warn.wav &: tools/assets.py ui.c controller.c device_check.c
	python3 tools/assets.py
build/alarm.wav: assets/danger.mp3 Makefile
	mkdir -p build
	ffmpeg -nostdin -v error -y -i $< -af "atrim=start=0.615,volume=-12dB" -ar 48000 -ac 1 -c:a pcm_s16le -f wav $@.tmp
	mv $@.tmp $@
build/controller: detection.c detection.h controller.c process.c process.h hw.c ui.c hw.h build/glyphs.h build/alarm.wav build/warn.wav
	$(CC) $(CFLAGS) controller.c detection.c process.c hw.c ui.c -o $@
build/check: device_check.c process.c process.h hw.c ui.c hw.h build/glyphs.h
	$(CC) $(CFLAGS) device_check.c hw.c ui.c process.c -o $@
build/voice: workers/voice.c
	mkdir -p build
	$(CC) $(CFLAGS) $< -o $@
build/test_detection: tests/test_detection.c detection.c detection.h
	mkdir -p build
	$(CC) $(CFLAGS) tests/test_detection.c detection.c -o $@
MODEL_SHA = 64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff
models/face_landmarker.task: assets/face_landmarker.task
	mkdir -p models
	echo "$(MODEL_SHA)  $<" | sha256sum -c -
	cp $< $@.tmp && mv $@.tmp $@
.PHONY: verify-model
verify-model: models/face_landmarker.task
	echo "$(MODEL_SHA)  $<" | sha256sum -c -
build/test_controller_io: controller.c process.c detection.c tests/io_fixture.c hw.h process.h detection.h
	mkdir -p build
	$(CC) $(CFLAGS) controller.c process.c detection.c tests/io_fixture.c -o $@
check: all build/test_detection build/test_controller_io
	python3 tests/compare_detection.py
	python3 tests/test_voice.py
	python3 tests/test_lifecycle.py
	python3 tools/test_controller.py
