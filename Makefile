# lcc locates sdcc and its libraries relative to the invocation path.
# Running the bare name can make it fall back to /opt/gbdk instead.
LCC_PATH := $(if $(GBDK_HOME),$(GBDK_HOME)/bin/lcc,$(shell command -v lcc))
# Evaluate only in a compile or link recipe, so make clean works without GBDK.
LCC = $(if $(LCC_PATH),$(LCC_PATH),$(error Set GBDK_HOME or add bin/lcc to PATH))
PYTHON ?= python3
ROM := build/Mickey.gb
OBJECTS := build/main.o build/memory.o
CFLAGS_GB := -msm83:gb -Inative -Ibuild

.PHONY: all clean
all: $(ROM)

build:
	mkdir -p $@

build/%.o: src/%.c Makefile src/memory.h | build
	"$(LCC)" $(CFLAGS_GB) -c -o $@ $<

# The implementation headers share state with main.c within fixed ROM.
build/labels.h: tools/decks.py tools/pixels.py native/words.tsv native/portraits.bin | build
	$(PYTHON) -B tools/decks.py

build/score.h: tools/score.py native/cues.tsv | build
	$(PYTHON) -B tools/score.py

build/main.o: build/labels.h build/score.h src/audio.h src/screen.h native/media.h
build/memory.o: src/random.h

# Bank 10 starts with a 3 KiB slot for the rules. The packer checks
# both ends of this reservation. Type 19h is MBC5 without save RAM.
build/program.gb: $(OBJECTS)
	"$(LCC)" $(CFLAGS_GB) -Wm-yt0x19 -Wm-ynMICKEYES -Wl-m -Wl-j -Wm-yo16 -Wm-yc -o $@ $^

$(ROM): build/program.gb $(wildcard tools/*.py) $(wildcard native/*.bin)
	$(PYTHON) -B tools/cartridge.py "$<" "$@"

clean:
	rm -rf build
