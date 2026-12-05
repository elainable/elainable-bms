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

LDLIBS = $(shell pkg-config --libs $(PKGS))

SUDO = $(if $(SUDO_UID),,sudo -E)

.PHONY: all run clean install test-run test-linux-input test-linux-sound-device test-linux-sound-adjust test-atd test-sound test-schedule test-linux-audio test-audio-with-scheduler test-audio-bench test-latency test-bms test-bms-library test-lib-async test-lib-arr
all:
	@printf '%s\n' -xc -std=c99 $(BASE_CFLAGS) > compile_flags.txt
	@$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET) $(LDLIBS)

run: all
	@trap 'rm -f $(TARGET)' EXIT; $(SUDO) ./$(TARGET) $(ARGS) "$(FILE)"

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
