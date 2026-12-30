#define _POSIX_C_SOURCE 200809L
#include <X11/Xft/Xft.h>
#include <X11/Xatom.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../common/rain.h"

typedef struct {
    Display *display;
    Window window;
    XWindowAttributes attributes;
    GC gc;
    Pixmap buffer;
    XftDraw *draw;
    XftFont *fonts[RAIN_LAYERS][2];
    XftColor colors[RAIN_LAYERS][RAIN_SHADES];
    unsigned colors_allocated;
    Rain rain;
} View;

static double now_seconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

static void paint_glyph(void *context, int x, int y, unsigned layer,
                        unsigned shade, RainGlyph glyph) {
    View *view = context;
    XftFont *font = view->fonts[layer][glyph.mirrored];
    FcChar16 text = rain_alphabet[glyph.index];
    XGlyphInfo metrics;
    XftTextExtents16(view->display, font, &text, 1, &metrics);
    XftDrawString16(view->draw, &view->colors[layer][shade], font,
                    x - metrics.xOff / 2, y + (font->ascent - font->descent) / 2, &text, 1);
}

static int resize_view(View *view, int width, int height) {
    if (!rain_resize(&view->rain, width, height)) return 0;
    if (view->draw) {
        XftDrawDestroy(view->draw);
        view->draw = NULL;
    }
    if (view->buffer) XFreePixmap(view->display, view->buffer);
    view->buffer = XCreatePixmap(view->display, view->window, (unsigned)width,
                                 (unsigned)height, (unsigned)view->attributes.depth);
    view->draw = XftDrawCreate(view->display, view->buffer, view->attributes.visual,
                               view->attributes.colormap);
    return view->draw != NULL;
}

static int init_view(View *view) {
    Display *display = view->display;
    if (!XGetWindowAttributes(display, view->window, &view->attributes)) return 0;
    view->gc = XCreateGC(display, view->window, 0, NULL);
    if (!view->gc) return 0;
    for (unsigned layer = 0; layer < RAIN_LAYERS; ++layer) {
        for (unsigned mirrored = 0; mirrored < 2; ++mirrored) {
            FcMatrix matrix = {mirrored ? -1 : 1, 0, 0, 1};
            XftFont **font = &view->fonts[layer][mirrored];
            *font = XftFontOpen(display, XScreenNumberOfScreen(view->attributes.screen),
                FC_FAMILY, FcTypeString, "Noto Sans CJK JP", FC_LANG, FcTypeString, "ja",
                FC_PIXEL_SIZE, FcTypeDouble, (double)rain_font_sizes[layer],
                FC_WEIGHT, FcTypeInteger, FC_WEIGHT_BOLD, FC_MATRIX, FcTypeMatrix, &matrix, NULL);
            if (!*font || !XftCharExists(display, *font, 0x30AB)) {
                fprintf(stderr, "Install Noto Sans CJK or another Japanese font.\n");
                return 0;
            }
        }
        for (unsigned shade = 0; shade < RAIN_SHADES; ++shade) {
            unsigned char rgb[3];
            rain_color(view->rain.settings, layer, shade, rgb);
            XRenderColor color = {rgb[0] * 257u, rgb[1] * 257u, rgb[2] * 257u, 65535};
            if (!XftColorAllocValue(display, view->attributes.visual, view->attributes.colormap,
                                    &color, &view->colors[layer][shade])) return 0;
            ++view->colors_allocated;
        }
    }
    return resize_view(view, view->attributes.width, view->attributes.height);
}

static void release_view(View *view) {
    for (unsigned index = 0; index < view->colors_allocated; ++index) {
        XftColorFree(view->display, view->attributes.visual, view->attributes.colormap,
                     &view->colors[index / RAIN_SHADES][index % RAIN_SHADES]);
    }
    for (unsigned layer = 0; layer < RAIN_LAYERS; ++layer) {
        for (unsigned mirrored = 0; mirrored < 2; ++mirrored) {
            XftFont *font = view->fonts[layer][mirrored];
            if (font) XftFontClose(view->display, font);
        }
    }
    if (view->draw) XftDrawDestroy(view->draw);
    if (view->buffer) XFreePixmap(view->display, view->buffer);
    if (view->gc) XFreeGC(view->display, view->gc);
    free(view->rain.streams);
    XCloseDisplay(view->display);
}

static void render(View *view) {
    Display *display = view->display;
    XSetForeground(display, view->gc, BlackPixelOfScreen(view->attributes.screen));
    XFillRectangle(display, view->buffer, view->gc, 0, 0, view->rain.width, view->rain.height);
    rain_draw(&view->rain, paint_glyph, view);
    XCopyArea(display, view->buffer, view->window, view->gc, 0, 0,
              view->rain.width, view->rain.height, 0, 0);
    XFlush(display);
}

static Window parse_window(const char *text) {
    if (!text || !*text || *text == '-') return None;
    char *end;
    errno = 0;
    unsigned long id = strtoul(text, &end, 0);
    return errno || *end ? None : (Window)id;
}

static unsigned parse_percent(const char *text, unsigned minimum, unsigned maximum) {
    if (!*text || text[strspn(text, "0123456789")]) return 0;
    errno = 0;
    unsigned long number = strtoul(text, NULL, 10);
    return !errno && number >= minimum && number <= maximum ? (unsigned)number : 0;
}

static int parse_color(const char *text, uint32_t *color) {
    if (*text == '#') ++text;
    if (strlen(text) != 6 || strspn(text, "0123456789abcdefABCDEF") != 6) return 0;
    *color = (uint32_t)strtoul(text, NULL, 16);
    return 1;
}

static void usage(FILE *stream, const char *name) {
    fprintf(stream, "Usage: %s [--fullscreen | -root | -window-id XID] "
        "[--speed %d-%d] [--density %d-%d] [--color RRGGBB]\n",
        name, RAIN_MIN_SPEED, RAIN_MAX_SPEED, RAIN_MIN_DENSITY, RAIN_MAX_DENSITY);
}

int main(int argc, char **argv) {
    View view = {0};
    view.rain.settings = rain_default_settings();
    const char *target = getenv("XSCREENSAVER_WINDOW");
    int fullscreen = 0, embedded = target && *target;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help")) {
            usage(stdout, argv[0]);
            return 0;
        } else if (!strcmp(argv[i], "--speed") && i + 1 < argc) {
            view.rain.settings.speed = parse_percent(argv[++i], RAIN_MIN_SPEED, RAIN_MAX_SPEED);
            if (!view.rain.settings.speed) {
                usage(stderr, argv[0]);
                return 1;
            }
        } else if (!strcmp(argv[i], "--density") && i + 1 < argc) {
            view.rain.settings.density = parse_percent(argv[++i], RAIN_MIN_DENSITY, RAIN_MAX_DENSITY);
            if (!view.rain.settings.density) {
                usage(stderr, argv[0]);
                return 1;
            }
        } else if (!strcmp(argv[i], "--color") && i + 1 < argc) {
            if (!parse_color(argv[++i], &view.rain.settings.color)) {
                usage(stderr, argv[0]);
                return 1;
            }
        } else if (!strcmp(argv[i], "--fullscreen")) {
            fullscreen = 1;
        } else if (!strcmp(argv[i], "-root")) {
            embedded = 1;
        } else if ((!strcmp(argv[i], "-window-id") || !strcmp(argv[i], "--window-id")) && i + 1 < argc) {
            embedded = 1;
            target = argv[++i];
        } else {
            usage(stderr, argv[0]);
            return 1;
        }
    }

    if (embedded) {
        view.window = parse_window(target);
        if (!view.window) {
            fprintf(stderr, "An XScreenSaver window ID is required for embedded mode.\n");
            return 1;
        }
    }
    view.display = XOpenDisplay(NULL);
    if (!view.display) {
        fprintf(stderr, "Matrix Rain requires an X11 display (or XWayland for standalone use).\n");
        return 1;
    }

    Display *display = view.display;
    Atom close_message = XInternAtom(display, "WM_DELETE_WINDOW", False);
    if (embedded) {
        XSelectInput(display, view.window, StructureNotifyMask);
    } else {
        int screen = DefaultScreen(display);
        view.window = XCreateSimpleWindow(display, RootWindow(display, screen), 0, 0,
            fullscreen ? DisplayWidth(display, screen) : 900,
            fullscreen ? DisplayHeight(display, screen) : 560,
            0, BlackPixel(display, screen), BlackPixel(display, screen));
        XStoreName(display, view.window, "Matrix Rain");
        XSetWMProtocols(display, view.window, &close_message, 1);
        XSelectInput(display, view.window, StructureNotifyMask | KeyPressMask | ButtonPressMask);
        if (fullscreen) {
            Atom state = XInternAtom(display, "_NET_WM_STATE", False);
            Atom full = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
            XChangeProperty(display, view.window, state, XA_ATOM, 32, PropModeReplace,
                            (unsigned char *)&full, 1);
        }
        XMapWindow(display, view.window);
    }

    if (!init_view(&view)) {
        fprintf(stderr, "Could not initialize Matrix Rain on this X11 display.\n");
        release_view(&view);
        return 1;
    }

    int running = 1, result = 0;
    double last_frame = now_seconds();
    while (running) {
        while (running && XPending(display)) {
            XEvent event;
            XNextEvent(display, &event);
            if (event.type == DestroyNotify || event.type == KeyPress ||
                event.type == ButtonPress ||
                (event.type == ClientMessage && (Atom)event.xclient.data.l[0] == close_message)) {
                running = 0;
            } else if (event.type == ConfigureNotify &&
                       (event.xconfigure.width != view.rain.width ||
                        event.xconfigure.height != view.rain.height) &&
                       !resize_view(&view, event.xconfigure.width, event.xconfigure.height)) {
                running = 0;
                result = 1;
            }
        }
        if (!running) break;
        double frame_start = now_seconds();
        rain_advance(&view.rain, frame_start - last_frame);
        last_frame = frame_start;
        render(&view);
        double remaining = 1.0 / 30.0 - (now_seconds() - frame_start);
        if (remaining > 0) {
            struct timespec delay = {0, (long)(remaining * 1e9)};
            nanosleep(&delay, NULL);
        }
    }
    release_view(&view);
    return result;
}
