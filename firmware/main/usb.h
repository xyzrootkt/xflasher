// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef XF_USB_H
#define XF_USB_H

#include "esp_err.h"

/* Starts the USB CDC device and the protocol task. */
esp_err_t xf_usb_start(void);

#endif
