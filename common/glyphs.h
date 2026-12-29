#ifndef MATRIX_RAIN_GLYPHS_H
#define MATRIX_RAIN_GLYPHS_H

#include <stdbool.h>
#include <stdint.h>

static const uint_least16_t rain_alphabet[] =
    u"アイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤ"
    u"0123456789AEJKNRSTXYZ*+:-=<>[]{}|_/\\\"";

enum { RAIN_GLYPH_COUNT = sizeof(rain_alphabet) / sizeof(*rain_alphabet) - 1 };

typedef struct {
    uint16_t index;
    bool mirrored;
} RainGlyph;

static inline RainGlyph rain_glyph_from_random(uint32_t sample) {
    return (RainGlyph){
        .index = sample % RAIN_GLYPH_COUNT,
        .mirrored = (sample / RAIN_GLYPH_COUNT) % 4 == 0
    };
}

#endif
