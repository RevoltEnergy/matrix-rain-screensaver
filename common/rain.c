#include "rain.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <uchar.h>

const int rain_font_sizes[RAIN_LAYERS] = {12, 19, 28};
static const int row_heights[RAIN_LAYERS] = {15, 23, 32};
static const int column_widths[RAIN_LAYERS] = {15, 23, 33};
static const int speeds[RAIN_LAYERS] = {60, 105, 165};
static const unsigned char heads[RAIN_LAYERS][3] = {
    {117, 207, 133}, {177, 246, 185}, {232, 255, 235}
};
static const unsigned char trails[RAIN_LAYERS][3] = {
    {35, 144, 48}, {60, 209, 31}, {100, 255, 31}
};
static const char16_t alphabet[] =
    u"アイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤ0123456789";

static uint32_t random_next(Rain *rain) {
    uint32_t value = rain->random;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    return rain->random = value;
}

static double random_unit(Rain *rain) {
    return (random_next(rain) % 10000) / 10000.0;
}

static uint16_t random_glyph(Rain *rain) {
    return alphabet[random_next(rain) % (sizeof(alphabet) / sizeof(*alphabet) - 1)];
}

static void reset_stream(Rain *rain, RainStream *stream, double y) {
    stream->y = y;
    stream->speed = speeds[stream->layer] * (0.72 + random_unit(rain) * 0.58);
    stream->length = 12 + random_next(rain) % (RAIN_MAX_TRAIL - 11);
    for (unsigned i = 0; i < stream->length; ++i) {
        stream->glyphs[i] = random_glyph(rain);
    }
}

int rain_resize(Rain *rain, int width, int height) {
    if (width == rain->width && height == rain->height) return 1;
    RainStream *streams = calloc((size_t)(width / column_widths[0] + 2), sizeof(*streams));
    if (!streams) return 0;
    free(rain->streams);
    rain->streams = streams;
    rain->count = 0;
    rain->width = width;
    rain->height = height;
    if (!rain->random) {
        rain->random = (uint32_t)time(NULL) ^ (uint32_t)(uintptr_t)rain;
        if (!rain->random) rain->random = 1;
    }
    for (int left = 3; left < width;) {
        RainStream *stream = &streams[rain->count++];
        stream->layer = random_next(rain) % RAIN_LAYERS;
        int column = column_widths[stream->layer];
        stream->x = left + column / 2;
        reset_stream(rain, stream, height * (1.15 * random_unit(rain) - 0.15));
        left += column + 1 + (int)(random_next(rain) % 8);
    }
    return 1;
}

void rain_advance(Rain *rain, double elapsed) {
    if (elapsed > 0.08) elapsed = 0.08;
    for (size_t i = 0; i < rain->count; ++i) {
        RainStream *stream = &rain->streams[i];
        int step = row_heights[stream->layer];
        int previous = (int)floor(stream->y / step);
        stream->y += elapsed * stream->speed;
        int current = (int)floor(stream->y / step);
        if (current > previous) {
            memmove(stream->glyphs + 1, stream->glyphs,
                    (stream->length - 1) * sizeof(*stream->glyphs));
            stream->glyphs[0] = random_glyph(rain);
        }
        if (random_next(rain) % 6 == 0) {
            unsigned index = random_next(rain) % stream->length;
            stream->glyphs[index] = random_glyph(rain);
        }
        if (stream->y - step * (double)stream->length > rain->height) {
            reset_stream(rain, stream, -step * (2 + 14 * random_unit(rain)));
        }
    }
}

void rain_draw(const Rain *rain, RainDraw draw, void *context) {
    for (size_t i = 0; i < rain->count; ++i) {
        const RainStream *stream = &rain->streams[i];
        int step = row_heights[stream->layer];
        int head = step * (int)floor(stream->y / step);
        for (unsigned age = 0; age < stream->length; ++age) {
            int y = head - (int)age * step;
            if (y < -step || y > rain->height + step) continue;
            unsigned shade = age ? 1 + age * (RAIN_SHADES - 1) / stream->length : 0;
            draw(context, stream->x, y, stream->layer, shade, stream->glyphs[age]);
        }
    }
}

void rain_color(unsigned layer, unsigned shade, unsigned char rgb[3]) {
    const unsigned char *color = shade ? trails[layer] : heads[layer];
    unsigned remaining = shade ? RAIN_SHADES - shade : RAIN_SHADES - 1;
    for (unsigned channel = 0; channel < 3; ++channel) {
        rgb[channel] = color[channel] * remaining * remaining /
                       ((RAIN_SHADES - 1) * (RAIN_SHADES - 1));
    }
}
