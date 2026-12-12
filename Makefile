# 通用 Makefile：只依赖 C11 标准库，不绑定任何 IDE 或专有工程文件
CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -pedantic
TARGET  ?= word_stats

ifeq ($(OS),Windows_NT)
TARGET  := word_stats.exe
endif

.PHONY: all clean

all: $(TARGET)

$(TARGET): word_stats.c
	$(CC) $(CFLAGS) -o $(TARGET) word_stats.c

clean:
	-rm -f word_stats word_stats.exe
