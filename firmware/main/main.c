// SPDX-License-Identifier: GPL-2.0-or-later
#include "esp_err.h"
#include "esp_log.h"

#include "usb.h"
#include "xfproto.h"

static const char *TAG = "xflasher";

void app_main(void)
{
    ESP_ERROR_CHECK(xf_usb_start());
    ESP_LOGI(TAG, "USB CDC ready, protocol version %d", XF_VERSION);
}
