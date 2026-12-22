// SPDX-License-Identifier: GPL-2.0-or-later
/* XFlasher wire protocol. Portable C99, no ESP-IDF dependencies. */
#ifndef XFPROTO_H
#define XFPROTO_H

#include <stddef.h>
#include <stdint.h>

#define XF_VERSION 1
#define XF_HEADER_LEN 16
#define XF_CRC_LEN 4
#define XF_MAX_PAYLOAD 4096
#define XF_MAX_FRAME (XF_HEADER_LEN + XF_MAX_PAYLOAD + XF_CRC_LEN)

#define XF_FLAG_RESPONSE 0x0001
#define XF_FLAG_ERROR 0x0002

enum xf_command {
    XF_CMD_PING = 0x01,
    XF_CMD_INFO = 0x02,
    XF_CMD_STATUS = 0x03,
    XF_CMD_CAPS = 0x04,
    XF_CMD_READ = 0x10,
    XF_CMD_VERIFY = 0x11,
    XF_CMD_WRITE = 0x20,
    XF_CMD_ERASE = 0x21,
    XF_CMD_ABORT = 0x7F,
};

enum xf_error {
    XF_ERR_UNKNOWN_COMMAND = 1,
    XF_ERR_BAD_PAYLOAD = 2,
    XF_ERR_BUSY = 3,
    XF_ERR_BACKEND = 4,
};

struct xf_frame {
    uint8_t command;
    uint16_t flags;
    uint32_t seq;
    const uint8_t *payload; /* valid only during the callback */
    uint32_t length;
};

/* The callback must not call back into the same parser. */
typedef void (*xf_frame_cb)(const struct xf_frame *frame, void *ctx);

struct xf_parser {
    uint8_t buf[XF_MAX_FRAME];
    size_t len;
    uint32_t dropped_bytes;
    xf_frame_cb cb;
    void *ctx;
};

uint32_t xf_crc32(const uint8_t *data, size_t len);

/* Returns the frame size, or 0 if the payload or output size is invalid. */
size_t xf_encode(uint8_t *out, size_t cap, uint8_t command, uint16_t flags, uint32_t seq,
                 const uint8_t *payload, size_t length);

void xf_parser_init(struct xf_parser *p, xf_frame_cb cb, void *ctx);
void xf_parser_push(struct xf_parser *p, const uint8_t *data, size_t len);
/* Call after the inter-byte timeout: abandons the partial frame. */
void xf_parser_timeout(struct xf_parser *p);

#endif
