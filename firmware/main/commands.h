// SPDX-License-Identifier: GPL-2.0-or-later
/* Command handling. Portable: no ESP-IDF dependencies. */
#ifndef XF_COMMANDS_H
#define XF_COMMANDS_H

#include <stddef.h>
#include <stdint.h>

#include "xfproto.h"

/* Builds the response into out. Returns its size, or 0 if none is due. */
size_t xf_handle_request(const struct xf_frame *req, uint8_t *out, size_t cap);

#endif
