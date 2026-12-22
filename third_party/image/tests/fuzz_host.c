/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Deterministic mutation fuzzing for the image plugin decoders under
 * ASan/UBSan (no external fuzzer needed). Seed images come from
 * image/make-test-images.py; build/run via image/tests/run-fuzz.sh.
 * Each mutated input is probed and, when it still parses, decoded through
 * the real ImgView sink. A sanitizer finding aborts the process. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "img_decoders.h"
#include "img_view.h"

#define MAX_INPUT (256u * 1024u)
#define MAX_SEEDS 64

static uint8_t input[MAX_INPUT];
static uint16_t fb[IMG_SCREEN_W * IMG_SCREEN_H];
static ImgView view;

static uint32_t rng_state = 0x9E3779B9u;

static uint32_t rnd(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static int sink(void *ctx, int src_x, int src_y, const uint16_t *px, int count)
{
    return img_view_segment(ctx, src_x, src_y, px, count);
}

static void decode(const uint8_t *data, uint32_t size)
{
    ImgReader reader;
    ImgInfo info;
    img_reader_init_mem(&reader, data, size);
    if (img_probe(&reader, &info) != IMG_OK) return;
    if (info.w <= 0 || info.h <= 0 ||
        info.w > IMG_MAX_DIM || info.h > IMG_MAX_DIM) return;
    img_view_layout(&view, info.w, info.h, (int)(rnd() & 1u), (int)(rnd() % 3u),
                    0, 0, fb, 0);
    (void)img_seek(&reader, 0);
    (void)img_decode(&reader, sink, &view, &info);
}

static uint8_t *read_file(const char *path, uint32_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    long length = ftell(file);
    if (length <= 0 || (unsigned long)length > MAX_INPUT ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    uint8_t *data = malloc((size_t)length);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size = (uint32_t)length;
    return data;
}

int main(int argc, char **argv)
{
    uint8_t *seeds[MAX_SEEDS];
    uint32_t seed_sizes[MAX_SEEDS];
    int seed_count = 0;
    for (int i = 1; i < argc && seed_count < MAX_SEEDS; ++i) {
        seeds[seed_count] = read_file(argv[i], &seed_sizes[seed_count]);
        if (seeds[seed_count]) ++seed_count;
    }
    if (!seed_count) {
        fputs("usage: fuzz_host <seed-image>...\n", stderr);
        return 2;
    }
    const char *text = getenv("FUZZ_ITERATIONS");
    unsigned long iterations = text && *text ? strtoul(text, NULL, 10) : 2000ul;
    if (getenv("FUZZ_SEED")) rng_state = (uint32_t)strtoul(getenv("FUZZ_SEED"), NULL, 0);
    for (unsigned long iteration = 0; iteration < iterations; ++iteration) {
        int which = (int)(rnd() % (uint32_t)seed_count);
        uint32_t size = seed_sizes[which];
        memcpy(input, seeds[which], size);
        unsigned ops = 1u + rnd() % 8u;
        for (unsigned op = 0; op < ops; ++op) {
            switch (rnd() % 5u) {
            case 0: /* flip one byte */
                if (size) input[rnd() % size] ^= (uint8_t)(1u << (rnd() % 8u));
                break;
            case 1: /* overwrite one byte with an edge value */
                if (size) {
                    static const uint8_t edges[] = {0, 1, 0x7F, 0x80, 0xFE, 0xFF};
                    input[rnd() % size] = edges[rnd() % sizeof(edges)];
                }
                break;
            case 2: /* truncate */
                size = rnd() % (size + 1u);
                break;
            case 3: /* append random bytes */
                for (unsigned n = rnd() % 64u; n-- && size < MAX_INPUT;)
                    input[size++] = (uint8_t)rnd();
                break;
            default: /* splice a run from another seed */
                if (size >= 8) {
                    uint32_t at = rnd() % size;
                    int other = (int)(rnd() % (uint32_t)seed_count);
                    uint32_t run = rnd() % 64u;
                    if (run > seed_sizes[other]) run = seed_sizes[other];
                    if (at + run > size) run = size - at;
                    memcpy(input + at, seeds[other], run);
                }
                break;
            }
        }
        /* Half the time keep the original magic so the format decoders
         * (not just the magic dispatch) are exercised. */
        if ((rnd() & 1u) && size >= 8) {
            uint32_t keep = seed_sizes[which] < 8 ? seed_sizes[which] : 8;
            if (keep > size) keep = size;
            memcpy(input, seeds[which], keep);
        }
        decode(input, size);
    }
    printf("image decoder fuzz: %lu mutations from %d seeds, no sanitizer failures\n",
           iterations, seed_count);
    for (int i = 0; i < seed_count; ++i) free(seeds[i]);
    return 0;
}
