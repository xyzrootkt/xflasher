// SPDX-License-Identifier: GPL-2.0-or-later
#include "usb.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tinyusb.h"
#include "tinyusb_cdc_acm.h"
#include "tinyusb_default_config.h"

#include "commands.h"
#include "xfproto.h"

#define RX_TIMEOUT_MS 500
#define TX_TIMEOUT_MS 1000

static const char *TAG = "xf_usb";
static TaskHandle_t protocol_task_handle;

/* Static: too large for a task stack. */
static struct xf_parser parser;
static uint8_t tx[XF_MAX_FRAME];
static uint8_t rx[64];

static void send_all(const uint8_t *data, size_t len)
{
    TickType_t last_progress = xTaskGetTickCount();
    while (len) {
        size_t n = tinyusb_cdcacm_write_queue(TINYUSB_CDC_ACM_0, data, len);
        data += n;
        len -= n;
        /* ESP_ERR_NOT_FINISHED is expected; the loop keeps flushing. */
        tinyusb_cdcacm_write_flush(TINYUSB_CDC_ACM_0, 0);
        if (n) {
            last_progress = xTaskGetTickCount();
        } else if (xTaskGetTickCount() - last_progress > pdMS_TO_TICKS(TX_TIMEOUT_MS)) {
            ESP_LOGW(TAG, "host is not reading, response truncated");
            return;
        } else {
            vTaskDelay(1);
        }
    }
    tinyusb_cdcacm_write_flush(TINYUSB_CDC_ACM_0, pdMS_TO_TICKS(TX_TIMEOUT_MS));
}

static void on_frame(const struct xf_frame *frame, void *ctx)
{
    (void)ctx;
    size_t n = xf_handle_request(frame, tx, sizeof tx);
    if (n)
        send_all(tx, n);
}

static void protocol_task(void *arg)
{
    (void)arg;
    for (;;) {
        bool woken = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(RX_TIMEOUT_MS)) != 0;
        size_t n = 0;
        bool got = false;
        while (tinyusb_cdcacm_read(TINYUSB_CDC_ACM_0, rx, sizeof rx, &n) == ESP_OK && n) {
            xf_parser_push(&parser, rx, n);
            got = true;
        }
        if (!woken && !got)
            xf_parser_timeout(&parser);
    }
}

static void on_rx(int itf, cdcacm_event_t *event)
{
    (void)itf;
    (void)event;
    xTaskNotifyGive(protocol_task_handle);
}

esp_err_t xf_usb_start(void)
{
    xf_parser_init(&parser, on_frame, NULL);
    if (xTaskCreate(protocol_task, "xf_proto", 4096, NULL, 4, &protocol_task_handle) !=
        pdPASS)
        return ESP_ERR_NO_MEM;

    const tinyusb_config_t usb_cfg = TINYUSB_DEFAULT_CONFIG();
    esp_err_t err = tinyusb_driver_install(&usb_cfg);
    if (err != ESP_OK)
        return err;

    const tinyusb_config_cdcacm_t cdc_cfg = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = on_rx,
    };
    return tinyusb_cdcacm_init(&cdc_cfg);
}
