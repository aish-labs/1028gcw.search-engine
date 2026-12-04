CC = gcc
CFLAGS = -std=c11 -O2 -g -Wall -Wextra -Isrc

ifeq ($(OS),Windows_NT)
EXE = .exe
endif

CORE_SRC = $(wildcard src/hash/*.c src/index/*.c src/ranking/*.c) src/engine.c src/report.c
APP_SRC  = src/main.c src/ui.c $(CORE_SRC)
BENCH_SRC = $(wildcard benchmark/*.c) $(CORE_SRC)
HDRS     = $(wildcard src/*.h src/hash/*.h src/index/*.h src/ranking/*.h benchmark/*.h)

.PHONY: all clean
all: app$(EXE) bench$(EXE)

clean:
	$(RM) app$(EXE) bench$(EXE)

app$(EXE): $(APP_SRC) $(HDRS)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

bench$(EXE): $(BENCH_SRC) $(HDRS)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@
