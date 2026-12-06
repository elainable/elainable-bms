CC = tcc
DEFINES =

PKGS = alsa raylib sndfile libpipewire-0.3
DNF_PKGS = alsa-lib-devel raylib-devel libsndfile-devel wireplumber

BASE_CFLAGS = -Wall -Wextra -Iinclude $(shell pkg-config --cflags $(PKGS))
USER_CFLAGS = 
CFLAGS = $(BASE_CFLAGS) $(USER_CFLAGS) $(DEFINES)
SOURCES = $(wildcard src/*.c)
TESTS = $(wildcard tests/*.c)

TARGET = elainable-bms
PROGRAM = elainable-bms-input
PROGRAM_SOURCES = src/el_linux_input_program.c src/el_linux_input_events.c src/el_linux_input_keyboard.c src/el_linux_input_fds.c src/el_linux_input_share.c

BUILD = build
RELEASE_CC = gcc
RELEASE_CFLAGS = -std=gnu99 -O2 -Wall -Wextra -Iinclude $(shell pkg-config --cflags $(PKGS)) $(DEFINES)

LDLIBS = $(shell pkg-config --libs $(PKGS))

.PHONY: all run release release-dev clean install test-run test-linux-input test-linux-sound-device test-linux-sound-adjust test-atd test-sound test-schedule test-linux-audio test-audio-with-scheduler test-audio-bench test-latency test-bms test-bms-library test-lib-async test-lib-arr
all:
	@printf '%s\n' -xc -std=c99 $(BASE_CFLAGS) > compile_flags.txt
	@$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET) $(LDLIBS)
	@$(CC) $(CFLAGS) -DEL_INPUT_PROGRAM $(PROGRAM_SOURCES) -o $(PROGRAM)

run: all
	@trap 'rm -f $(TARGET) $(PROGRAM)' EXIT; ./$(TARGET) $(ARGS) "$(FILE)"

release:
	@mkdir -p $(BUILD)/release
	@$(RELEASE_CC) $(RELEASE_CFLAGS) -s $(SOURCES) -o $(BUILD)/release/$(TARGET) $(LDLIBS)
	@$(RELEASE_CC) $(RELEASE_CFLAGS) -s -DEL_INPUT_PROGRAM $(PROGRAM_SOURCES) -o $(BUILD)/release/$(PROGRAM)
	@echo "built $(BUILD)/release"

release-dev:
	@mkdir -p $(BUILD)/release-dev
	@$(RELEASE_CC) $(RELEASE_CFLAGS) -g -DEL_DEBUG $(SOURCES) -o $(BUILD)/release-dev/$(TARGET) $(LDLIBS)
	@$(RELEASE_CC) $(RELEASE_CFLAGS) -g -DEL_DEBUG -DEL_INPUT_PROGRAM $(PROGRAM_SOURCES) -o $(BUILD)/release-dev/$(PROGRAM)
	@echo "built $(BUILD)/release-dev"

test-run:
	@printf '%s\n' -xc -std=c99 $(BASE_CFLAGS) > compile_flags.txt
	@$(CC) $(CFLAGS) $(SOURCES) $(TESTS) -DEL_TEST -o $(TARGET) $(LDLIBS)

test-linux-input:
	$(MAKE) test-run DEFINES="-DEL_TEST_LINUX_INPUT $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET)

test-linux-sound-device:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_LINUX_SOUND_DEVICE $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" ./$(TARGET)

test-linux-sound-adjust:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_LINUX_SOUND_ADJUST $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" EL_SOUND_PERIOD="$(PERIOD)" EL_SOUND_PERIODS="$(PERIODS)" ./$(TARGET)

test-atd:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_ATD $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET) "$(FILE)"

test-sound:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_SOUND $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" ./$(TARGET) $(ARGS) "$(FILE)"

test-linux-audio-schedule:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_SCHEDULE $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" ./$(TARGET) "$(FILE)"

test-linux-audio:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_LINUX_AUDIO $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" ./$(TARGET) "$(FILE)"

test-audio-with-scheduler:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_AUDIO_WITH_SCHEDULER $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" ./$(TARGET) $(ARGS) "$(FILE)"

test-audio-bench:
	$(MAKE) test-run DEFINES="-DEL_TEST_AUDIO_BENCH $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; EL_SOUND_DEVICE="$(DEVICE)" EL_SOUND_PERIOD="$(PERIOD)" ./$(TARGET)

test-latency:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_LATENCY $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; sudo ./$(TARGET) $(ARGS) $(DEVICE)

test-bms:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_BMS $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET) "$(FILE)"


test-bms-library:
	$(MAKE) test-run DEFINES="-DEL_DEBUG -DEL_TEST_BMS_LIBRARY $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET) "$(DIR)"


test-lib-async:
	$(MAKE) test-run DEFINES="-DEL_TEST_LIB_ASYNC $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET)

test-lib-arr:
	$(MAKE) test-run DEFINES="-DEL_TEST_LIB_ARR $(DEFINES)"
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET)
clean:
	rm -rf $(BUILD)

install:
	sudo dnf install $(DNF_PKGS)
