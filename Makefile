# ============================================================
#  Makefile for the Library Management System
# ============================================================
#  Targets:
#    make          - build the program (default)
#    make run      - build then run
#    make clean    - remove build artifacts
#    make cleandata- remove the binary data + lock files
# ============================================================

CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -O2
TARGET  := library
SRC     := library.c

# On Windows the executable needs the .exe suffix.
ifeq ($(OS),Windows_NT)
    BIN := $(TARGET).exe
    RM  := del /Q
else
    BIN := $(TARGET)
    RM  := rm -f
endif

.PHONY: all run clean cleandata

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $(BIN) $(SRC)

run: $(BIN)
	./$(BIN)

clean:
	-$(RM) $(BIN)

cleandata:
	-$(RM) library.dat library.lock
