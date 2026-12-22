# XFlasher

ESP32-S3 based Xbox 360 NAND programmer. Early stage: protocol only, it cannot access a console yet.

Target board: ESP32-S3 DevKitC (WROOM-1 N16R8). Host: Linux.

See `protocol/SPEC.md` and `docs/`. License: GPL-2.0-or-later (see `LICENSE`).

## Flashing

Requirements: ESP-IDF 6.1 or newer. The DevKitC has two USB ports:

- **UART**: flashing and logs.
- **USB** (native): the XFlasher protocol, used by the host CLI.

```sh
cd firmware
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor   # UART port; the name may differ
```

The log should show `USB CDC ready`. Leave the monitor with `Ctrl+]`.
After changing `sdkconfig.defaults`, delete `firmware/sdkconfig` and rebuild.

Then connect the native USB port and run, from the repository root:

```sh
cargo run --manifest-path host/Cargo.toml -- ping
```

The host build needs `pkg-config` and libudev.

## Pinout

> **Proposed only.** The firmware has no SPI backend yet, so do not connect a console.

| ESP32-S3 | Xbox 360 signal |
| -------- | --------------- |
| GPIO10   | SPI_SS_N        |
| GPIO11   | SPI_MOSI        |
| GPIO12   | SPI_CLK         |
| GPIO13   | SPI_MISO        |
| GPIO14   | SMC_DBG_EN      |
| GPIO21   | SMC_RST_XDK_N   |
| GND      | GND             |

Solder points are J1D2/J2B1 on Phat and J2C1/J2C2 on Slim boards. Check the pin numbers
against a diagram for your motherboard revision. Corona 4GB uses eMMC and is a separate case.

- Solder with the console unplugged.
- Connect only signals and GND (3.3 V logic), never 3V3 or 5V between the boards.

## License:

- See [LICENSE](./LICENSE)

## Inspiration:

- [PicoFlasher](https://github.com/X360Tools/PicoFlasher)
