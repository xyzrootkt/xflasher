// SPDX-License-Identifier: GPL-2.0-only
/*
 * Ported from PicoFlasher (https://github.com/X360Tools/PicoFlasher, 16bdcb4)
 * Copyright (c) 2022 Balazs Triszka <balika011@gmail.com>
 * Modified in 2026 for XFlasher (ESP32-S3, ESP-IDF).
 */
#include "xbox.h"

#include <stdbool.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "pins.h"
#include "spiex.h"

#define NAND_TIMEOUT_US 100000
#define NO_CONSOLE 0xFFFF

static bool entered;
static uint32_t flash_config;

static void delay_50ms(void)
{
    vTaskDelay(pdMS_TO_TICKS(50));
}

static void output(int pin, int level)
{
    gpio_set_level(pin, level);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

void xbox_enter(void)
{
    if (entered)
        return;

    output(PIN_SMC_DBG_EN, 0);
    output(PIN_SMC_RST_XDK_N, 1);
    output(PIN_SPI_SS_N, 1);
    delay_50ms();

    gpio_set_level(PIN_SPI_SS_N, 0);
    gpio_set_level(PIN_SMC_RST_XDK_N, 0);
    delay_50ms();

    gpio_set_level(PIN_SMC_DBG_EN, 1);
    gpio_set_level(PIN_SMC_RST_XDK_N, 1);
    delay_50ms();

    gpio_set_level(PIN_SPI_SS_N, 1);
    delay_50ms();

    spiex_init();
    flash_config = 0;
    entered = true;
}

void xbox_leave(void)
{
    if (!entered)
        return;

    spiex_deinit();
    gpio_set_level(PIN_SMC_DBG_EN, 0);
    gpio_set_level(PIN_SMC_RST_XDK_N, 0);
    delay_50ms();
    gpio_set_level(PIN_SMC_RST_XDK_N, 1);
    gpio_set_direction(PIN_SPI_SS_N, GPIO_MODE_INPUT);
    entered = false;
}

static bool config_valid(uint32_t config)
{
    return config != 0 && config != 0xFFFFFFFFu;
}

uint32_t xbox_get_flash_config(void)
{
    if (!config_valid(flash_config))
        flash_config = spiex_read_reg(0x00);
    return flash_config;
}

static uint16_t nand_status(void)
{
    return (uint16_t)spiex_read_reg(0x04);
}

static void nand_clear_status(void)
{
    spiex_write_reg(0x04, spiex_read_reg(0x04));
}

static bool nand_wait_ready(void)
{
    const int64_t deadline = esp_timer_get_time() + NAND_TIMEOUT_US;

    do {
        if (!(nand_status() & 0x01))
            return true;
    } while (esp_timer_get_time() < deadline);
    return false;
}

static uint32_t nand_error(void)
{
    return 0x8000u | nand_status();
}

static void read_words(uint8_t *out, size_t len)
{
    for (size_t i = 0; i < len; i += 4) {
        spiex_write_reg(0x08, 0x00);
        const uint32_t word = spiex_read_reg(0x10);
        memcpy(out + i, &word, sizeof word);
    }
}

static void write_words(const uint8_t *in, size_t len)
{
    for (size_t i = 0; i < len; i += 4) {
        uint32_t word;
        memcpy(&word, in + i, sizeof word);
        spiex_write_reg(0x10, word);
        spiex_write_reg(0x08, 0x01);
    }
}

uint32_t xbox_nand_read_block(uint32_t lba, uint8_t *data, uint8_t *spare)
{
    if (!config_valid(xbox_get_flash_config()))
        return NO_CONSOLE;

    nand_clear_status();
    spiex_write_reg(0x0C, lba << 9);
    spiex_write_reg(0x08, 0x03);
    if (!nand_wait_ready())
        return nand_error();

    spiex_write_reg(0x0C, 0);
    read_words(data, XF_NAND_DATA);
    read_words(spare, XF_NAND_SPARE);
    return 0;
}

static uint32_t erase_block(uint32_t lba)
{
    nand_clear_status();
    spiex_write_reg(0x00, spiex_read_reg(0x00) | 0x08);
    spiex_write_reg(0x0C, lba << 9);
    spiex_write_reg(0x08, 0xAA);
    spiex_write_reg(0x08, 0x55);
    spiex_write_reg(0x08, 0x05);
    return nand_wait_ready() ? 0 : nand_error();
}

uint32_t xbox_nand_write_block(uint32_t lba, const uint8_t *data, const uint8_t *spare)
{
    const uint32_t config = xbox_get_flash_config();
    if (!config_valid(config))
        return NO_CONSOLE;

    const uint32_t major = (config >> 17) & 3;
    const uint32_t minor = (config >> 4) & 3;
    uint32_t block_size = 0x4000;
    if (major >= 1 && minor == 2)
        block_size = 0x20000;
    else if (major >= 1 && minor == 3)
        block_size = 0x40000;

    /* The first page of an erase block erases the whole block. */
    if (lba % (block_size / XF_NAND_DATA) == 0) {
        const uint32_t ret = erase_block(lba);
        if (ret)
            return ret;
    }

    nand_clear_status();
    spiex_write_reg(0x0C, 0);
    write_words(data, XF_NAND_DATA);
    write_words(spare, XF_NAND_SPARE);
    if (!nand_wait_ready())
        return nand_error();

    spiex_write_reg(0x0C, lba << 9);
    if (!nand_wait_ready())
        return nand_error();

    spiex_write_reg(0x08, 0x55);
    spiex_write_reg(0x08, 0xAA);
    spiex_write_reg(0x08, 0x04);
    return nand_wait_ready() ? 0 : nand_error();
}
