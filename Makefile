# Lynx64 - Commodore 64 text web browser
#
# Uses the locally-built cc65 toolchain in third_party/cc65.
#   make            -> build/lynx64.prg (interactive UP9600 build)
#   make autostart  -> build/lynx64-auto.prg (opens START_URL at boot)
#   make ultimate   -> build/lynx64-u64.prg and build/lynx64-u64-auto.prg
#                      (C64 Ultimate MOS 6551 ACIA build; PRGs only)
#   make dist       -> build/lynx64.d64 (stock KERNAL) and build/lynx64.tap
#   make transwarp  -> build/lynx64-tw.d64 (Krill/Plush Transwarp fastloader)
#   make clean
#
# MODEM_BAUD selects the UP9600 build's initial startup-screen baud rate
# (300/1200/2400/4800/9600; default 4800).  The Ultimate ACIA build is
# fixed at 9600 baud.

CC65      := third_party/cc65
CL65      := $(CC65)/bin/cl65
CA65      := $(CC65)/bin/ca65
LD65      := $(CC65)/bin/ld65
TARGET    := c64
MODEM_BAUD ?= 4800
CFLAGS    := -t $(TARGET) -O -I src -I src/lynx_compat \
             -DMODEM_BAUD=$(MODEM_BAUD)
PARSER_CFLAGS := -t $(TARGET) -O -I src -I src/lynx_compat
LDFLAGS   := -t $(TARGET) -Wl '-D__STACKSIZE__=768'
PARSER_SOURCES := src/lynx/HTMLDTD.c src/lynx/SGML.c
PARSER_OBJS := build/lynx/HTMLDTD.o build/lynx/SGML.o
BROWSER_C := $(filter-out $(PARSER_SOURCES),$(wildcard src/*.c))
CORE_C    := $(filter-out src/start_url.c,$(BROWSER_C))
ALL_ASM   := $(wildcard src/*.s)
CORE_ASM  := $(filter-out src/acia6551.s,$(ALL_ASM))
CORE_OBJS := $(patsubst src/%.c,build/obj/%.o,$(CORE_C)) \
             $(patsubst src/%.s,build/obj/%.o,$(CORE_ASM))

# Separate C64 Ultimate (MOS 6551 ACIA, fixed 9600 baud) build objects.
# The ACIA build excludes up9600.s, and the UP9600 build excludes
# acia6551.s, so both drivers never share memory or symbols.
ACIA_CFLAGS     := -t $(TARGET) -O -I src -I src/lynx_compat -DLYNX64_ACIA=1
ACIA_OBJDIR     := build/u64/obj
ACIA_ASM        := $(filter-out src/up9600.s,$(ALL_ASM))
ACIA_CORE_OBJS  := $(patsubst src/%.c,$(ACIA_OBJDIR)/%.o,$(CORE_C)) \
                   $(patsubst src/%.s,$(ACIA_OBJDIR)/%.o,$(ACIA_ASM))
HEADERS   := $(wildcard src/*.h) $(wildcard src/lynx_compat/*.h)

START_URL ?=
PYTHON    ?= python3

.PHONY: all autostart ultimate dist transwarp clean FORCE

all: build/lynx64.prg

build build/obj build/u64/obj:
	mkdir -p $@

# Rebuild only when the configured default baud changes.
FORCE:

build/baud.stamp: FORCE | build
	@printf '%s\n' '$(MODEM_BAUD)' > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv $@.tmp $@; fi

build/starturl.stamp: FORCE | build
	@printf '%s\n' '$(START_URL)' > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv $@.tmp $@; fi

build/lynx/%.o: src/lynx/%.c $(HEADERS) Makefile | build
	@mkdir -p build/lynx
	$(CL65) $(PARSER_CFLAGS) -c -o $@ $<

build/obj/%.o: src/%.c $(HEADERS) Makefile build/baud.stamp | build/obj
	$(CL65) $(CFLAGS) -c -o $@ $<

build/obj/%.o: src/%.s $(HEADERS) Makefile build/baud.stamp | build/obj
	$(CL65) -t $(TARGET) -c -o $@ $<

# Interactive builds have no compiled-in start URL.
build/obj/start_url.o: src/start_url.c $(HEADERS) Makefile build/baud.stamp | build/obj
	$(CL65) $(CFLAGS) -DLYNX64_START_URL='""' -c -o $@ $<

# Compile the autostart data separately so the URL never needs shell
# quoting inside the C compiler command line.
build/start_url_auto.c: tools/mkstarturl.py Makefile build/starturl.stamp | build
	$(PYTHON) tools/mkstarturl.py '$(START_URL)' $@

build/obj/start_url_auto.o: build/start_url_auto.c $(HEADERS) Makefile build/starturl.stamp | build/obj
	$(CL65) $(CFLAGS) -c -o $@ $<

build/lynx64.prg: $(CORE_OBJS) build/obj/start_url.o $(PARSER_OBJS) | build
	$(CL65) $(LDFLAGS) -m build/lynx64.map -o $@ $(CORE_OBJS) build/obj/start_url.o $(PARSER_OBJS)

build/lynx64-auto.prg: $(CORE_OBJS) build/obj/start_url_auto.o $(PARSER_OBJS) | build
	$(CL65) $(LDFLAGS) -m build/lynx64-auto.map -o $@ $(CORE_OBJS) build/obj/start_url_auto.o $(PARSER_OBJS)

autostart: build/lynx64-auto.prg

# --- C64 Ultimate / MOS 6551 ACIA build (fixed 9600 baud) -------------
$(ACIA_OBJDIR)/%.o: src/%.c $(HEADERS) Makefile | $(ACIA_OBJDIR)
	$(CL65) $(ACIA_CFLAGS) -c -o $@ $<

$(ACIA_OBJDIR)/%.o: src/%.s $(HEADERS) Makefile | $(ACIA_OBJDIR)
	$(CL65) -t $(TARGET) -c -o $@ $<

$(ACIA_OBJDIR)/start_url.o: src/start_url.c $(HEADERS) Makefile | $(ACIA_OBJDIR)
	$(CL65) $(ACIA_CFLAGS) -DLYNX64_START_URL='""' -c -o $@ $<

$(ACIA_OBJDIR)/start_url_auto.o: build/start_url_auto.c $(HEADERS) Makefile build/starturl.stamp | $(ACIA_OBJDIR)
	$(CL65) $(ACIA_CFLAGS) -c -o $@ $<

build/lynx64-u64.prg: $(ACIA_CORE_OBJS) $(ACIA_OBJDIR)/start_url.o $(PARSER_OBJS) | build
	$(CL65) $(LDFLAGS) -m build/lynx64-u64.map -o $@ $(ACIA_CORE_OBJS) $(ACIA_OBJDIR)/start_url.o $(PARSER_OBJS)

build/lynx64-u64-auto.prg: $(ACIA_CORE_OBJS) $(ACIA_OBJDIR)/start_url_auto.o $(PARSER_OBJS) | build
	$(CL65) $(LDFLAGS) -m build/lynx64-u64-auto.map -o $@ $(ACIA_CORE_OBJS) $(ACIA_OBJDIR)/start_url_auto.o $(PARSER_OBJS)

ultimate: build/lynx64-u64.prg build/lynx64-u64-auto.prg

dist: build/lynx64.d64 build/lynx64.tap

build/lynx64.d64: build/lynx64.prg build/lynx64-auto.prg tools/mkd64.py | build
	$(PYTHON) tools/mkd64.py \
		--browser build/lynx64.prg --auto build/lynx64-auto.prg \
		--output $@

build/taploader.bin: tools/taploader.s tools/taploader.cfg | build
	$(CA65) -t $(TARGET) -o build/taploader.o tools/taploader.s
	$(LD65) -C tools/taploader.cfg -o $@ build/taploader.o

build/lynx64.tap: build/lynx64.prg build/taploader.bin tools/prg2tap.py | build
	$(PYTHON) tools/prg2tap.py --loader build/taploader.bin $@ \
		LYNX64=build/lynx64.prg

# Transwarp fastloader disk (Krill/Plush). cc1541 (MIT) writes the
# Transwarp-encoded files; the matching boot PRG is written last.
CC1541       := third_party/cc1541
CC1541_BIN   := build/cc1541
TW_BOOT      := $(CC1541)/transwarp-v086.prg

transwarp: build/lynx64-tw.d64

build/cc1541: $(CC1541)/cc1541.c | build
	$(CC) -std=c99 -O2 -o $@ $<

build/lynx64-tw.d64: build/lynx64.prg build/lynx64-auto.prg \
                     build/cc1541 | build
	$(CC1541_BIN) -n "LYNX64" -i "2A" \
		-f LYNX64 -W build/lynx64.prg \
		-f LYNX64-AUTO -W build/lynx64-auto.prg \
		-f "transwarp v0.86" -w "$(TW_BOOT)" \
		$@

clean:
	rm -rf build
