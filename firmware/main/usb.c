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
#include "picoflasher.h"
#include "xbox.h"
#include "xfproto.h"

#define RX_TIMEOUT_MS 500
#define TX_TIMEOUT_MS 1000

static const char *TAG = "xf_usb";
static TaskHandle_t protocol_task_handle;

/* Static: too large for a task stack. */
static struct xf_parser parser;
static uint8_t tx[XF_MAX_FRAME];
static uint8_t rx[64];
static struct pf pico;
static volatile bool host_gone;

/* PicoFlasher's IDs, so that existing PC tools find the device. */
static const tusb_desc_device_t device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x600D,
    .idProduct = 0x7001,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

static bool send_all(const uint8_t *data, size_t len)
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
            return false;
        } else {
            vTaskDelay(1);
        }
    }
    tinyusb_cdcacm_write_flush(TINYUSB_CDC_ACM_0, pdMS_TO_TICKS(TX_TIMEOUT_MS));
    return true;
}

static bool pf_send(const uint8_t *data, size_t len, void *ctx)
{
    (void)ctx;
    return send_all(data, len);
}

/* XFL frames start with 'X', which is not a PicoFlasher command. */
static void dispatch(uint8_t byte)
{
    if (!pico.len && (parser.len || byte == 'X'))
        xf_parser_push(&parser, &byte, 1);
    else
        pf_push(&pico, byte);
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
        const TickType_t wait = pico.streaming ? 0 : pdMS_TO_TICKS(RX_TIMEOUT_MS);
        bool woken = ulTaskNotifyTake(pdTRUE, wait) != 0;
        size_t n = 0;
        bool got = false;

        if (host_gone) {
            host_gone = false;
            pico.streaming = false;
            pf_reset(&pico);
            xbox_leave(); /* only this task touches the console */
        }
        while (tinyusb_cdcacm_read(TINYUSB_CDC_ACM_0, rx, sizeof rx, &n) == ESP_OK && n) {
            for (size_t i = 0; i < n; i++)
                dispatch(rx[i]);
            got = true;
        }
        if (pico.streaming) {
            pf_stream_step(&pico);
            /* SPI is polled: let the idle task run, or its watchdog fires. */
            if (pico.stream_next % 32 == 0)
                vTaskDelay(1);
        } else if (!woken && !got) {
            xf_parser_timeout(&parser);
            pf_reset(&pico);
        }
    }
}

static void on_usb_event(tinyusb_event_t *event, void *arg)
{
    (void)arg;
    if (event->id == TINYUSB_EVENT_DETACHED || event->id == TINYUSB_EVENT_SUSPENDED) {
        host_gone = true;
        xTaskNotifyGive(protocol_task_handle);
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
    pf_init(&pico, pf_send, NULL);
    if (xTaskCreate(protocol_task, "xf_proto", 4096, NULL, 4, &protocol_task_handle) !=
        pdPASS)
        return ESP_ERR_NO_MEM;

    tinyusb_config_t usb_cfg = TINYUSB_DEFAULT_CONFIG(on_usb_event);
    usb_cfg.descriptor.device = &device_descriptor;
    esp_err_t err = tinyusb_driver_install(&usb_cfg);
    if (err != ESP_OK)
        return err;

    const tinyusb_config_cdcacm_t cdc_cfg = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = on_rx,
    };
    return tinyusb_cdcacm_init(&cdc_cfg);
}
