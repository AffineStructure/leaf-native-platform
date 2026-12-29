CC ?= cc
CFLAGS ?= -O2
FLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -Ilib
SRC = lib/leaf_pcm.c tests/test.c
.PHONY: test sanitize check clean

test: build/test
	./build/test

build/test: $(SRC) lib/leaf_pcm.h lib/leaf_clock.h
	mkdir -p build
	$(CC) $(CFLAGS) $(FLAGS) $(SRC) -o $@

sanitize:
	mkdir -p build
	$(CC) -O1 -g $(FLAGS) -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all $(SRC) -o build/sanitize
	./build/sanitize

check: test sanitize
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
		-DTEST_FREESTANDING $(SRC) tests/sh4.c -Wl,-e,_start,--no-relax -lgcc -o build/test-sh4
	$(SH4_RUN) ./build/test-sh4
	@echo "PASS SH-4 smoke test"
