// SPDX-License-Identifier: GPL-2.0-only
/*
 * Ported from PicoFlasher (https://github.com/X360Tools/PicoFlasher, 16bdcb4)
 * Copyright (c) 2022 Balazs Triszka <balika011@gmail.com>
 * Modified in 2026 for XFlasher (ESP32-S3, ESP-IDF).
 */
#ifndef XF_XBOX_H
#define XF_XBOX_H

#include <stdint.h>

#define XF_NAND_DATA 0x200
#define XF_NAND_SPARE 0x10
#define XF_NAND_PAGE (XF_NAND_DATA + XF_NAND_SPARE)

/* Stops the SMC and takes over the SPI bus. Does nothing if already done. */
void xbox_enter(void);
/* Releases the bus and restarts the SMC. Does nothing if not entered. */
void xbox_leave(void);

uint32_t xbox_get_flash_config(void);
/* Both return 0 on success, or an error word to report to the host. */
uint32_t xbox_nand_read_block(uint32_t lba, uint8_t *data, uint8_t *spare);
uint32_t xbox_nand_write_block(uint32_t lba, const uint8_t *data, const uint8_t *spare);

#endif
