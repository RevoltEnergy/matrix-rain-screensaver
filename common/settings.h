#ifndef MATRIX_RAIN_SETTINGS_H
#define MATRIX_RAIN_SETTINGS_H

#include <stdint.h>

enum {
    RAIN_LAYERS = 3, RAIN_SHADES = 9, RAIN_DEFAULT_MAX_TRAIL = 30, RAIN_MAX_TRAIL = 45,
    RAIN_MIN_SPEED = 25, RAIN_MAX_SPEED = 300,
    RAIN_MIN_DENSITY = 25, RAIN_MAX_DENSITY = 150,
    RAIN_DEFAULT_PERCENT = 100, RAIN_DEFAULT_COLOR = 0x64FF1F
};

typedef struct {
    unsigned speed, density;
    uint32_t color;
} RainSettings;

static inline RainSettings rain_default_settings(void) {
    return (RainSettings){RAIN_DEFAULT_PERCENT, RAIN_DEFAULT_PERCENT, RAIN_DEFAULT_COLOR};
}

static inline RainSettings rain_valid_settings(RainSettings settings) {
    if (settings.speed < RAIN_MIN_SPEED || settings.speed > RAIN_MAX_SPEED)
        settings.speed = RAIN_DEFAULT_PERCENT;
    if (settings.density < RAIN_MIN_DENSITY || settings.density > RAIN_MAX_DENSITY)
        settings.density = RAIN_DEFAULT_PERCENT;
    if (settings.color > 0xFFFFFF)
        settings.color = RAIN_DEFAULT_COLOR;
    return settings;
}

static inline double rain_column_spacing(double column, double gap, unsigned density) {
    double spacing = (column + gap) * RAIN_DEFAULT_PERCENT / density;
    return spacing > column + 1 ? spacing : column + 1;
}

static inline unsigned rain_trail_length(unsigned length, unsigned density) {
    unsigned scaled = length * density / RAIN_DEFAULT_PERCENT;
    return scaled >= 5 ? scaled : 5;
}

static inline void rain_color(RainSettings settings, unsigned layer,
                              unsigned shade, unsigned char rgb[3]) {
    static const unsigned char heads[RAIN_LAYERS][3] = {
        {117, 207, 133}, {177, 246, 185}, {232, 255, 235}
    };
    static const unsigned char trails[RAIN_LAYERS][3] = {
        {35, 144, 48}, {60, 209, 31}, {100, 255, 31}
    };
    static const unsigned white_mix[RAIN_LAYERS] = {135, 180, 225};
    const unsigned char *palette = shade ? trails[layer] : heads[layer];
    unsigned remaining = shade ? RAIN_SHADES - shade : RAIN_SHADES - 1;
    for (unsigned channel = 0; channel < 3; ++channel) {
        unsigned value = palette[channel];
        if (settings.color != RAIN_DEFAULT_COLOR) {
            unsigned tint = (settings.color >> (16 - 8 * channel)) & 255;
            if (!shade) tint += (255 - tint) * white_mix[layer] / 255;
            value = tint * palette[1] / 255;
        }
        rgb[channel] = value * remaining * remaining / ((RAIN_SHADES - 1) * (RAIN_SHADES - 1));
    }
}

#endif
