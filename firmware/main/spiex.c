// SPDX-License-Identifier: GPL-2.0-only
/*
 * Ported from PicoFlasher (https://github.com/X360Tools/PicoFlasher, 16bdcb4)
 * Copyright (c) 2022 Balazs Triszka <balika011@gmail.com>
 * Modified in 2026 for XFlasher (ESP32-S3, ESP-IDF).
 */
#include "spiex.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_err.h"

#include "pins.h"

/* PicoFlasher uses 28 MHz. Start slower; raise once dumps are verified. */
#define SPI_HZ (10 * 1000 * 1000)

static spi_device_handle_t dev;

void spiex_init(void)
{
    if (dev)
        return;

    const spi_bus_config_t bus = {
        .mosi_io_num = PIN_SPI_MOSI,
        .miso_io_num = PIN_SPI_MISO,
        .sclk_io_num = PIN_SPI_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    const spi_device_interface_config_t cfg = {
        .mode = 0,
        .clock_speed_hz = SPI_HZ,
        .spics_io_num = -1, /* chip select is driven by hand */
        .flags = SPI_DEVICE_BIT_LSBFIRST,
        .queue_size = 1,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &cfg, &dev));
    ESP_ERROR_CHECK(gpio_set_pull_mode(PIN_SPI_MISO, GPIO_PULLUP_ONLY));
}

void spiex_deinit(void)
{
    if (!dev)
        return;
    ESP_ERROR_CHECK(spi_bus_remove_device(dev));
    ESP_ERROR_CHECK(spi_bus_free(SPI2_HOST));
    dev = NULL;
    gpio_reset_pin(PIN_SPI_MOSI);
    gpio_reset_pin(PIN_SPI_CLK);
}

static void transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    spi_transaction_t t = {
        .length = len * 8,
        .rxlength = rx ? len * 8 : 0,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };
    gpio_set_level(PIN_SPI_SS_N, 0);
    ESP_ERROR_CHECK(spi_device_polling_transmit(dev, &t));
    gpio_set_level(PIN_SPI_SS_N, 1);
}

uint32_t spiex_read_reg(uint8_t reg)
{
    const uint8_t tx[6] = {(uint8_t)((reg << 2) | 1), 0xFF};
    uint8_t rx[8] = {0};
    uint32_t val;

    transfer(tx, rx, sizeof tx);
    memcpy(&val, &rx[2], sizeof val);
    return val;
}

void spiex_write_reg(uint8_t reg, uint32_t val)
{
    uint8_t tx[5] = {(uint8_t)((reg << 2) | 2)};

    memcpy(&tx[1], &val, sizeof val);
    transfer(tx, NULL, sizeof tx);
}
