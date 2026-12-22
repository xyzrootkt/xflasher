// SPDX-License-Identifier: GPL-2.0-or-later
#include "xfproto.h"

#include <string.h>

static const uint8_t magic[4] = {'X', 'F', 'L', 'S'};

static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
           (uint32_t)p[3] << 24;
}

static void put_le32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

uint32_t xf_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

size_t xf_encode(uint8_t *out, size_t cap, uint8_t command, uint16_t flags, uint32_t seq,
                 const uint8_t *payload, size_t length)
{
    if (length > XF_MAX_PAYLOAD || cap < XF_HEADER_LEN + length + XF_CRC_LEN)
        return 0;
    /* Move the payload first so it may alias the output buffer. */
    if (length)
        memmove(out + XF_HEADER_LEN, payload, length);
    memcpy(out, magic, sizeof magic);
    out[4] = XF_VERSION;
    out[5] = command;
    out[6] = (uint8_t)flags;
    out[7] = (uint8_t)(flags >> 8);
    put_le32(out + 8, seq);
    put_le32(out + 12, (uint32_t)length);
    put_le32(out + XF_HEADER_LEN + length, xf_crc32(out, XF_HEADER_LEN + length));
    return XF_HEADER_LEN + length + XF_CRC_LEN;
}

void xf_parser_init(struct xf_parser *p, xf_frame_cb cb, void *ctx)
{
    p->len = 0;
    p->dropped_bytes = 0;
    p->cb = cb;
    p->ctx = ctx;
}

static void consume(struct xf_parser *p, size_t n)
{
    p->len -= n;
    memmove(p->buf, p->buf + n, p->len);
}

/* Drop the first byte and everything up to the next possible magic. */
static void resync(struct xf_parser *p)
{
    const uint8_t *next = memchr(p->buf + 1, magic[0], p->len - 1);
    size_t n = next ? (size_t)(next - p->buf) : p->len;
    p->dropped_bytes += (uint32_t)n;
    consume(p, n);
}

static void process(struct xf_parser *p)
{
    while (p->len) {
        size_t m = p->len < 4 ? p->len : 4;
        if (memcmp(p->buf, magic, m) != 0 || (p->len > 4 && p->buf[4] != XF_VERSION)) {
            resync(p);
            continue;
        }
        if (p->len < XF_HEADER_LEN)
            return;
        uint32_t length = get_le32(p->buf + 12);
        if (length > XF_MAX_PAYLOAD) {
            resync(p);
            continue;
        }
        size_t body = XF_HEADER_LEN + (size_t)length;
        if (p->len < body + XF_CRC_LEN)
            return;
        if (get_le32(p->buf + body) != xf_crc32(p->buf, body)) {
            resync(p);
            continue;
        }
        struct xf_frame f = {
            .command = p->buf[5],
            .flags = (uint16_t)(p->buf[6] | p->buf[7] << 8),
            .seq = get_le32(p->buf + 8),
            .payload = p->buf + XF_HEADER_LEN,
            .length = length,
        };
        p->cb(&f, p->ctx);
        consume(p, body + XF_CRC_LEN);
    }
}

void xf_parser_push(struct xf_parser *p, const uint8_t *data, size_t len)
{
    /* process() never leaves a full buffer, so there is always room. */
    for (size_t i = 0; i < len; i++) {
        p->buf[p->len++] = data[i];
        process(p);
    }
}

void xf_parser_timeout(struct xf_parser *p)
{
    while (p->len) {
        resync(p);
        process(p);
    }
}
