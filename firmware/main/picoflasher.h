// SPDX-License-Identifier: GPL-2.0-only
/*
 * Ported from PicoFlasher (https://github.com/X360Tools/PicoFlasher, 16bdcb4)
 * Copyright (c) 2022 Balazs Triszka <balika011@gmail.com>
 * Modified in 2026 for XFlasher (ESP32-S3, ESP-IDF).
 */
/* PicoFlasher v3 serial protocol, NAND commands. Portable C. */
#ifndef XF_PICOFLASHER_H
#define XF_PICOFLASHER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "xbox.h"

#define PF_HEADER 5
#define PF_MAX_COMMAND (PF_HEADER + XF_NAND_PAGE)

/* Returns false if the host stopped reading. */
typedef bool (*pf_send_fn)(const uint8_t *data, size_t len, void *ctx);

struct pf {
    uint8_t buf[PF_MAX_COMMAND];
    uint8_t reply[4 + XF_NAND_PAGE];
    size_t len;
    bool streaming;
    uint32_t stream_next, stream_end;
    pf_send_fn send;
    void *ctx;
};

void pf_init(struct pf *p, pf_send_fn send, void *ctx);
void pf_push(struct pf *p, uint8_t byte);
/* Drops a partial command. */
void pf_reset(struct pf *p);
/* Sends one page of a running stream. Returns true if more remain. */
bool pf_stream_step(struct pf *p);

#endif
