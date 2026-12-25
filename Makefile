CC      ?= cc
WINDRES ?= windres
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -pedantic
GUI_SRC := gui/gui_main.c gui/gui_dialogs.c
GUI_RES := gui/gui_res.o

ifeq ($(OS),Windows_NT)
TARGET     := word_stats.exe
GUI_TARGET := word_stats_gui.exe
else
TARGET     := word_stats
GUI_TARGET := word_stats_gui
endif

.PHONY: all gui clean

ifeq ($(OS),Windows_NT)
all: $(TARGET) $(GUI_TARGET)
gui: $(GUI_TARGET)
else
all: $(TARGET)
gui:
	@echo "GUI target is Windows only (Win32 API)."
endif

$(TARGET): word_stats.c word_stats.h
	$(CC) $(CFLAGS) -I. -o $(TARGET) word_stats.c

ifeq ($(OS),Windows_NT)
$(GUI_TARGET): word_stats.c word_stats.h $(GUI_SRC) gui/gui.h gui/gui.rc gui/gui.manifest
	$(WINDRES) -I gui -i gui/gui.rc -O coff -o $(GUI_RES)
	$(CC) $(CFLAGS) -DUNICODE -D_UNICODE -I. -municode -mwindows -o $(GUI_TARGET) word_stats.c $(GUI_SRC) $(GUI_RES) -lcomctl32 -lcomdlg32 -lshell32 -lole32 -luser32 -lgdi32 -ladvapi32
endif

clean:
	-rm -f word_stats word_stats.exe word_stats_gui word_stats_gui.exe gui/gui_res.o
