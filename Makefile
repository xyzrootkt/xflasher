CC ?= cc
CFLAGS = -std=c99 -Wall -Wextra -Werror -g -fsanitize=address,undefined
P = firmware/components/xfproto

test: test-c test-rust

test-c:
	mkdir -p build
	$(CC) $(CFLAGS) -I$(P)/include $(P)/xfproto.c tests/protocol/test_xfproto.c -o build/test_xfproto
	./build/test_xfproto tests/protocol/vectors.txt

test-rust:
	cargo test --manifest-path host/Cargo.toml

.PHONY: test test-c test-rust
