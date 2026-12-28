CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -O2
SRCS    := src/queue.c src/main.c
HEADERS := src/queue.h
DISTDIR := dist

ifeq ($(OS),Windows_NT)
  TARGET   := $(DISTDIR)/sangeet.exe
  MKDIR_P  := if not exist "$(DISTDIR)" mkdir "$(DISTDIR)"
  RM_BUILD := if exist "$(TARGET)" del /Q "$(TARGET)"
  RM_TRACE := if exist "$(DISTDIR)\trace.json" del /Q "$(DISTDIR)\trace.json"
  RUN_CMD  := $(subst /,\,$(TARGET))
else
  TARGET   := $(DISTDIR)/sangeet
  MKDIR_P  := mkdir -p $(DISTDIR)
  RM_BUILD := rm -f $(TARGET)
  RM_TRACE := rm -f $(DISTDIR)/trace.json
  RUN_CMD  := ./$(TARGET)
endif

.PHONY: all run explain test serve clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(MKDIR_P)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

run: $(TARGET)
	$(RUN_CMD) --json $(DISTDIR)/trace.json

explain: $(TARGET)
	$(RUN_CMD) --explain --json $(DISTDIR)/trace.json

test: $(TARGET)
	$(RUN_CMD) --self-test

serve: explain
	node server.mjs

clean:
	$(RM_BUILD)
	$(RM_TRACE)
