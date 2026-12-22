# PicoFlasher compatibility

The firmware speaks the PicoFlasher v3 protocol for SPI NAND and uses its USB IDs
(600D:7001), so PC tools such as J-Runner with Extras or NandProMax can find it.
The XFlasher CLI keeps working on the same port.

Not supported: Corona 4GB (eMMC) and ISD1200.

## Wiring

| ESP32-S3 | Xbox 360      |
|----------|---------------|
| GPIO10   | SPI_SS_N      |
| GPIO11   | SPI_MOSI      |
| GPIO12   | SPI_CLK       |
| GPIO13   | SPI_MISO      |
| GPIO14   | SMC_DBG_EN    |
| GPIO21   | SMC_RST_XDK_N |
| GND      | GND           |

Solder with the console unplugged. To read, plug in the PSU and leave the console off.

## First use

1. Read the flash config. All zeros or all ones means a wiring problem.
2. Read the NAND twice and compare the files. Keep a copy elsewhere.
3. Do not write anything until step 2 gives identical dumps.

This port has not yet been tested on a console.
