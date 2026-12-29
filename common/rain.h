#ifndef MATRIX_RAIN_H
#define MATRIX_RAIN_H

#include <stddef.h>
#include "glyphs.h"

enum { RAIN_LAYERS = 3, RAIN_SHADES = 9, RAIN_MAX_TRAIL = 30 };

typedef struct {
    int x;
    double y, speed;
    unsigned layer, length;
    RainGlyph glyphs[RAIN_MAX_TRAIL];
} RainStream;

typedef struct {
    RainStream *streams;
    size_t count;
    int width, height;
    uint32_t random;
} Rain;

typedef void (*RainDraw)(void *context, int x, int y, unsigned layer,
                         unsigned shade, RainGlyph glyph);

extern const int rain_font_sizes[RAIN_LAYERS];
int rain_resize(Rain *rain, int width, int height);
void rain_advance(Rain *rain, double elapsed);
void rain_draw(const Rain *rain, RainDraw draw, void *context);
void rain_color(unsigned layer, unsigned shade, unsigned char rgb[3]);

#endif
