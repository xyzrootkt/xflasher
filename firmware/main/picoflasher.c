// SPDX-License-Identifier: GPL-2.0-only
/*
 * Ported from PicoFlasher (https://github.com/X360Tools/PicoFlasher, 16bdcb4)
 * Copyright (c) 2022 Balazs Triszka <balika011@gmail.com>
 * Modified in 2026 for XFlasher (ESP32-S3, ESP-IDF).
 */
#include "picoflasher.h"

#include <string.h>

enum {
    GET_VERSION = 0x00,
    GET_FLASH_CONFIG = 0x01,
    READ_FLASH = 0x02,
    WRITE_FLASH = 0x03,
    READ_FLASH_STREAM = 0x04,
    EMMC_DETECT = 0x50,
    EMMC_INIT = 0x51,
    EMMC_WRITE = 0x57,
    ISD1200_INIT = 0xA0,
    ISD1200_WRITE_FLASH = 0xA5,
};

#define PF_VERSION 3

static void send_u32(struct pf *p, uint32_t v)
{
    const uint8_t out[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16),
                            (uint8_t)(v >> 24)};
    p->send(out, sizeof out, p->ctx);
}

/* Reads one page into reply[] and sends status, followed by data on success. */
static bool send_page(struct pf *p, uint32_t lba)
{
    xbox_enter();
    const uint32_t ret =
        xbox_nand_read_block(lba, &p->reply[4], &p->reply[4 + XF_NAND_DATA]);
    if (ret) {
        send_u32(p, ret);
        return false;
    }
    memset(p->reply, 0, 4);
    return p->send(p->reply, sizeof p->reply, p->ctx);
}

static size_t command_size(uint8_t cmd)
{
    switch (cmd) {
    case WRITE_FLASH:
        return PF_HEADER + XF_NAND_PAGE;
    case EMMC_WRITE:
        return PF_HEADER + XF_NAND_DATA;
    case ISD1200_WRITE_FLASH:
        return PF_HEADER + 16;
    default:
        return PF_HEADER;
    }
}

static void run(struct pf *p)
{
    const uint8_t *c = p->buf;
    const uint32_t lba = (uint32_t)c[1] | (uint32_t)c[2] << 8 | (uint32_t)c[3] << 16 |
                         (uint32_t)c[4] << 24;
    const uint8_t no = 0, failed = 1;

    switch (c[0]) {
    case GET_VERSION:
        send_u32(p, PF_VERSION);
        break;
    case GET_FLASH_CONFIG:
        xbox_enter();
        send_u32(p, xbox_get_flash_config());
        break;
    case READ_FLASH:
        send_page(p, lba);
        break;
    case WRITE_FLASH:
        xbox_enter();
        send_u32(p,
                 xbox_nand_write_block(lba, &c[PF_HEADER], &c[PF_HEADER + XF_NAND_DATA]));
        break;
    case READ_FLASH_STREAM:
        p->stream_next = 0;
        p->stream_end = lba;
        p->streaming = lba != 0;
        break;
    /* eMMC and ISD1200 are not supported: say so instead of staying silent. */
    case EMMC_DETECT:
        p->send(&no, 1, p->ctx);
        break;
    case EMMC_INIT:
        send_u32(p, 0xFFFFFFFFu);
        break;
    case ISD1200_INIT:
        p->send(&failed, 1, p->ctx);
        break;
    default:
        break;
    }
}

void pf_init(struct pf *p, pf_send_fn send, void *ctx)
{
    p->len = 0;
    p->streaming = false;
    p->send = send;
    p->ctx = ctx;
}

void pf_push(struct pf *p, uint8_t byte)
{
    p->buf[p->len++] = byte;
    if (p->len == command_size(p->buf[0])) {
        run(p);
        p->len = 0;
    }
}

void pf_reset(struct pf *p)
{
    p->len = 0;
}

bool pf_stream_step(struct pf *p)
{
    if (!p->streaming)
        return false;
    if (!send_page(p, p->stream_next) || ++p->stream_next >= p->stream_end)
        p->streaming = false;
    return p->streaming;
}
