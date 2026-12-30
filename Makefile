CORE = platform/leaf.c platform/leaf_rows.c platform/leaf_save.c
HEADERS = $(wildcard platform/*.h lib/*.h)
CC ?= cc
CFLAGS ?= -O2
FLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -Ilib -Iplatform -fno-strict-aliasing
SRC = lib/leaf_pcm.c $(CORE) tests/test.c tests/platform.c tests/pace.c
.PHONY: test sanitize check clean

test: build/test
	./build/test

build/test: $(SRC) $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(FLAGS) $(SRC) -o $@

sanitize:
	mkdir -p build
	$(CC) -O1 -g $(FLAGS) -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all $(SRC) -o build/sanitize
	./build/sanitize

check: test sanitize demo
	python3 -B tests/test_timing.py
	python3 -B tests/test_input_sources.py
	python3 -B tests/test_continuity.py
	python3 tools/audit.py

clean:
	rm -rf build

SH4_CC ?= sh4-linux-gnu-gcc
SH4_RUN ?= qemu-sh4

.PHONY: test-sh4
test-sh4:
	mkdir -p build
	$(SH4_CC) -m4 -ml -std=gnu11 -Os -Wall -Wextra -Werror -ffreestanding -fno-builtin \
		-fno-pic -fno-pie -no-pie -nostdlib -static -fno-stack-protector -Ilib \
		-Iplatform -fno-strict-aliasing -DTEST_FREESTANDING $(SRC) tests/sh4.c -Wl,-e,_start,--no-relax -lgcc -o build/test-sh4
	$(SH4_RUN) ./build/test-sh4
	@echo "PASS SH-4 smoke test"

.PHONY: demo ce
demo: build/probe
	./build/probe

build/probe: $(CORE) $(HEADERS) lib/leaf_pcm.c examples/probe.c
	mkdir -p build
	$(CC) $(CFLAGS) $(FLAGS) $(CORE) lib/leaf_pcm.c examples/probe.c -o $@

ce:
	@test -f "$(LEAF_MKPE)" || { echo 'Set LEAF_MKPE to the local Windows CE mkpe.py'; exit 1; }
	mkdir -p build
	python3 "$(LEAF_MKPE)" --exe --base 0x10000 --entry WinMainCRTStartup \
	    --cflag=-DLEAF_CE --cflag=-Iplatform --cflag=-Ilib --cflag=-fno-strict-aliasing \
	    -o build/probe.exe platform/wince.c $(CORE) lib/leaf_pcm.c examples/probe.c
