CC = tcc
DEFINES =
CFLAGS = -Wall -Wextra -Iinclude $(DEFINES)
SOURCES = $(wildcard src/*.c)
TARGET = elainable-bms

.PHONY: all run clean allow disallow
all:
	@printf '%s\n' -xc -std=c99 $(CFLAGS) > compile_flags.txt
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

run: all
	@trap 'rm -f $(TARGET)' EXIT; ./$(TARGET)

clean:
	rm -f $(TARGET)

KEYBOARDS = /dev/input/by-id/*-event-kbd

allow:
	sudo setfacl -m u:$$(id -un):r $(KEYBOARDS)

disallow:
	sudo setfacl -b $(KEYBOARDS)

