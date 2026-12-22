// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xfproto.h"

struct seen {
    int count;
    uint32_t seq, length;
    uint8_t command;
    uint16_t flags;
    uint8_t payload[XF_MAX_PAYLOAD];
};

static void on_frame(const struct xf_frame *f, void *ctx)
{
    struct seen *s = ctx;
    s->count++;
    s->seq = f->seq;
    s->length = f->length;
    s->command = f->command;
    s->flags = f->flags;
    memcpy(s->payload, f->payload, f->length);
}

static struct xf_parser p;
static struct seen s;

static void reset(void)
{
    memset(&s, 0, sizeof s);
    xf_parser_init(&p, on_frame, &s);
}

static size_t unhex(const char *h, uint8_t *out)
{
    size_t n = 0;
    unsigned v;
    if (strcmp(h, "-") == 0)
        return 0;
    for (; h[0] && h[1]; h += 2) {
        assert(sscanf(h, "%2x", &v) == 1);
        out[n++] = (uint8_t)v;
    }
    return n;
}

static void test_vectors(const char *path)
{
    FILE *f = fopen(path, "r");
    assert(f);
    char name[32], ph[256], fh[512];
    unsigned cmd, flags, seq, total = 0;
    while (fscanf(f, "%31s %u %u %u %255s %511s", name, &cmd, &flags, &seq, ph, fh) ==
           6) {
        uint8_t payload[128], frame[256], out[256];
        size_t pn = unhex(ph, payload), fn = unhex(fh, frame);
        assert(xf_encode(out, sizeof out, (uint8_t)cmd, (uint16_t)flags, seq, payload,
                         pn) == fn);
        assert(memcmp(out, frame, fn) == 0);
        reset();
        xf_parser_push(&p, frame, fn);
        assert(s.count == 1 && s.command == cmd && s.flags == flags && s.seq == seq);
        assert(s.length == pn && memcmp(s.payload, payload, pn) == 0);
        total++;
    }
    fclose(f);
    assert(total == 4);
}

static void test_errors(void)
{
    static uint8_t big[XF_MAX_PAYLOAD], frame[XF_MAX_FRAME];
    memset(big, 'X', sizeof big);

    size_t n = xf_encode(frame, sizeof frame, XF_CMD_PING, 0, 7, big, sizeof big);
    assert(n == XF_MAX_FRAME);
    reset();
    xf_parser_push(&p, frame, n);
    assert(s.count == 1 && s.length == XF_MAX_PAYLOAD);
    assert(xf_encode(frame, sizeof frame, 1, 0, 0, big, XF_MAX_PAYLOAD + 1) == 0);
    assert(xf_encode(frame, 19, 1, 0, 0, NULL, 0) == 0);

    /* Every single-bit corruption is rejected, and the next frame survives. */
    uint8_t good[64], bad[64];
    n = xf_encode(good, sizeof good, XF_CMD_PING, 0, 9, (const uint8_t *)"abc", 3);
    for (size_t bit = 0; bit < n * 8; bit++) {
        memcpy(bad, good, n);
        bad[bit / 8] ^= (uint8_t)(1u << (bit % 8));
        reset();
        xf_parser_push(&p, bad, n);
        xf_parser_timeout(&p);
        assert(s.count == 0);
        xf_parser_push(&p, good, n);
        assert(s.count == 1 && s.seq == 9);
    }

    /* A truncated frame must not swallow the following one for good. */
    reset();
    xf_parser_push(&p, good, n - 2);
    xf_parser_push(&p, good, n);
    xf_parser_timeout(&p);
    assert(s.count == 1);
}

static void test_random(void)
{
    uint8_t good[32], noise[300];
    size_t n = xf_encode(good, sizeof good, XF_CMD_STATUS, 0, 3, NULL, 0);
    srand(1);
    for (int i = 0; i < 20000; i++) {
        size_t len = (size_t)rand() % sizeof noise;
        for (size_t j = 0; j < len; j++)
            noise[j] = (rand() & 1) ? good[(size_t)rand() % n] : (uint8_t)rand();
        reset();
        xf_parser_push(&p, noise, len);
        xf_parser_timeout(&p);
        int before = s.count;
        xf_parser_push(&p, good, n);
        assert(s.count == before + 1);
    }
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    test_vectors(argv[1]);
    test_errors();
    test_random();
    puts("C protocol tests: OK");
    return 0;
}
