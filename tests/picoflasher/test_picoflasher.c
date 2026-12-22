// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "picoflasher.h"

static uint8_t out[4096], written[XF_NAND_PAGE];
static size_t out_len;
static uint32_t read_error, last_lba;

void xbox_enter(void) {}

uint32_t xbox_get_flash_config(void)
{
    return 0x00023010;
}

uint32_t xbox_nand_read_block(uint32_t lba, uint8_t *data, uint8_t *spare)
{
    memset(data, (int)lba + 1, XF_NAND_DATA);
    memset(spare, 0xEE, XF_NAND_SPARE);
    return read_error;
}

uint32_t xbox_nand_write_block(uint32_t lba, const uint8_t *data, const uint8_t *spare)
{
    last_lba = lba;
    memcpy(written, data, XF_NAND_DATA);
    memcpy(written + XF_NAND_DATA, spare, XF_NAND_SPARE);
    return 0;
}

static bool sink(const uint8_t *data, size_t len, void *ctx)
{
    (void)ctx;
    assert(out_len + len <= sizeof out);
    memcpy(out + out_len, data, len);
    out_len += len;
    return true;
}

static void command(struct pf *p, uint8_t cmd, uint32_t lba)
{
    pf_push(p, cmd);
    for (int i = 0; i < 4; i++)
        pf_push(p, (uint8_t)(lba >> (8 * i)));
}

int main(void)
{
    static struct pf p;
    pf_init(&p, sink, NULL);

    command(&p, 0x00, 0);
    assert(out_len == 4 && out[0] == 3);

    out_len = 0;
    command(&p, 0x01, 0);
    assert(out_len == 4 && out[0] == 0x10 && out[1] == 0x30 && out[2] == 0x02);

    out_len = 0;
    command(&p, 0x02, 4);
    assert(out_len == 4 + XF_NAND_PAGE && out[0] == 0 && out[4] == 5);
    assert(out[4 + XF_NAND_DATA] == 0xEE);

    out_len = 0;
    command(&p, 0x03, 0x123);
    for (int i = 0; i < XF_NAND_PAGE; i++) {
        assert(out_len == 0);
        pf_push(&p, (uint8_t)i);
    }
    assert(out_len == 4 && last_lba == 0x123 && written[XF_NAND_PAGE - 1] == 15);

    out_len = 0;
    command(&p, 0x04, 3);
    while (pf_stream_step(&p))
        ;
    assert(out_len == 3 * (4 + XF_NAND_PAGE) && !p.streaming);

    out_len = 0;
    read_error = 0x8001;
    command(&p, 0x04, 3);
    assert(!pf_stream_step(&p) && out_len == 4 && out[1] == 0x80);

    out_len = 0;
    command(&p, 0x50, 0);
    assert(out_len == 1 && out[0] == 0);

    puts("PicoFlasher protocol tests: OK");
    return 0;
}
