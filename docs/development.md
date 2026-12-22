# Development

- Tests (host): `make test` (needs a C compiler, Cargo, Python only to regenerate vectors)
- Firmware: `cd firmware && idf.py set-target esp32s3 build`
- Flash through the UART port: `idf.py -p /dev/ttyUSB0 flash monitor` (the port name may differ)
- Then connect the native USB port and run `python3 tools/xfping.py /dev/ttyACM0`
- Requirements: ESP-IDF 6.1.1+, esp_tinyusb 3.x, Rust 1.85+, `pip install -r tools/requirements.txt`

## Host CLI

Needs `pkg-config` and libudev headers.

    cargo run --manifest-path host/Cargo.toml -p xflasher-cli -- info

Commands: `list`, `ping [-c N] [-s BYTES]`, `info`, `status`. `--port` overrides detection.

## Editor setup

Build the firmware once so `firmware/build/compile_commands.json` exists. Xtensa needs
Espressif's clangd (`idf_tools.py install esp-clang`). Format with
`clang-format -i` using the repository's `.clang-format`.
