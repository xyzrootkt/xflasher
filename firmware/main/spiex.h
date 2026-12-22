// SPDX-License-Identifier: GPL-2.0-only
/*
 * Ported from PicoFlasher (https://github.com/X360Tools/PicoFlasher, 16bdcb4)
 * Copyright (c) 2022 Balazs Triszka <balika011@gmail.com>
 * Modified in 2026 for XFlasher (ESP32-S3, ESP-IDF).
 */
#ifndef XF_SPIEX_H
#define XF_SPIEX_H

#include <stdint.h>

void spiex_init(void);
void spiex_deinit(void);
uint32_t spiex_read_reg(uint8_t reg);
void spiex_write_reg(uint8_t reg, uint32_t val);

#endif
