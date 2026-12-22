CC ?= cc
CFLAGS = -std=c99 -Wall -Wextra -Werror -g -fsanitize=address,undefined
P = firmware/components/xfproto

test: test-c test-pf test-rust

test-c:
	mkdir -p build
	$(CC) $(CFLAGS) -I$(P)/include $(P)/xfproto.c tests/protocol/test_xfproto.c -o build/test_xfproto
	./build/test_xfproto tests/protocol/vectors.txt

test-pf:
	mkdir -p build
	$(CC) $(CFLAGS) -Ifirmware/main firmware/main/picoflasher.c tests/picoflasher/test_picoflasher.c -o build/test_picoflasher
	./build/test_picoflasher

test-rust:
	cargo test --manifest-path host/Cargo.toml

.PHONY: test test-pf test-c test-rust
