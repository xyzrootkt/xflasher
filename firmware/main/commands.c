// SPDX-License-Identifier: GPL-2.0-or-later
#include "commands.h"

#define XF_FIRMWARE_VERSION "0.1.0"

static size_t reply(const struct xf_frame *req, uint8_t *out, size_t cap,
                    const uint8_t *data, size_t len)
{
    return xf_encode(out, cap, req->command, XF_FLAG_RESPONSE, req->seq, data, len);
}

static size_t fail(const struct xf_frame *req, uint8_t *out, size_t cap, uint16_t code)
{
    const uint8_t data[2] = {(uint8_t)code, (uint8_t)(code >> 8)};
    return xf_encode(out, cap, req->command, XF_FLAG_RESPONSE | XF_FLAG_ERROR, req->seq,
                     data, sizeof data);
}

size_t xf_handle_request(const struct xf_frame *req, uint8_t *out, size_t cap)
{
    static const uint8_t info[] = XF_FIRMWARE_VERSION;
    static const uint8_t status[] = {0}; /* idle */
    /* u32 max payload (LE), u8 backend (0 = none) */
    static const uint8_t caps[] = {XF_MAX_PAYLOAD & 0xFF, (XF_MAX_PAYLOAD >> 8) & 0xFF, 0,
                                   0, 0};

    if (req->flags != 0)
        return 0;
    if (req->command == XF_CMD_PING)
        return reply(req, out, cap, req->payload, req->length);

    switch (req->command) {
    case XF_CMD_INFO:
    case XF_CMD_STATUS:
    case XF_CMD_CAPS:
    case XF_CMD_ABORT:
        if (req->length != 0)
            return fail(req, out, cap, XF_ERR_BAD_PAYLOAD);
        break;
    default:
        return fail(req, out, cap, XF_ERR_UNKNOWN_COMMAND);
    }

    switch (req->command) {
    case XF_CMD_INFO:
        return reply(req, out, cap, info, sizeof info - 1);
    case XF_CMD_STATUS:
        return reply(req, out, cap, status, sizeof status);
    case XF_CMD_CAPS:
        return reply(req, out, cap, caps, sizeof caps);
    default: /* ABORT: nothing to cancel yet */
        return reply(req, out, cap, NULL, 0);
    }
}
