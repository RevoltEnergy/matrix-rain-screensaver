#import <CoreText/CoreText.h>
#import <ScreenSaver/ScreenSaver.h>
#import <string.h>

#include "../common/glyphs.h"

enum { LayerCount = 3, ShadeCount = 9, MaxTrail = 30 };

static const CGFloat FontSizes[LayerCount] = {12, 19, 28};
static const CGFloat RowHeights[LayerCount] = {15, 23, 32};
static const CGFloat Speeds[LayerCount] = {60, 105, 165};
static const CGFloat ColumnWidths[LayerCount] = {15, 23, 33};
static const UInt8 HeadColors[LayerCount][3] = {
    {117, 207, 133}, {177, 246, 185}, {232, 255, 235}
};
static const UInt8 TrailColors[LayerCount][3] = {
    {35, 144, 48}, {60, 209, 31}, {100, 255, 31}
};

typedef struct {
    CGFloat x, y, speed;
    NSUInteger layer, length;
    RainGlyph glyphs[MaxTrail];
} RainStream;

static CGFloat RandomUnit(void) {
    return arc4random_uniform(10000) / 10000.0;
}

static RainGlyph RandomGlyph(void) {
    return rain_glyph_from_random(arc4random_uniform(RAIN_GLYPH_COUNT * 4));
}

static void ResetStream(RainStream *stream, CGFloat y) {
    stream->y = y;
    stream->speed = Speeds[stream->layer] * (0.72 + RandomUnit() * 0.58);
    stream->length = 12 + arc4random_uniform(MaxTrail - 11);
    for (NSUInteger index = 0; index < stream->length; index++) {
        stream->glyphs[index] = RandomGlyph();
    }
}

@interface MatrixRainView : ScreenSaverView {
    NSMutableData *_streams;
    NSSize _layoutSize;
    CTLineRef _lines[LayerCount][ShadeCount][RAIN_GLYPH_COUNT];
    CGFloat _lineWidths[LayerCount][RAIN_GLYPH_COUNT];
    CGFloat _baselines[LayerCount];
    NSTimeInterval _lastFrame;
    CGFloat _scale;
    BOOL _running;
}
@end

@implementation MatrixRainView

- (instancetype)initWithFrame:(NSRect)frame isPreview:(BOOL)preview {
    self = [super initWithFrame:frame isPreview:preview];
    if (!self) return nil;

    self.animationTimeInterval = 1.0 / 30.0;
    _streams = [NSMutableData data];
    _scale = preview ? 0.8 : 1;
    _layoutSize = NSMakeSize(-1, -1);
    [self prepareGlyphs];
    if (!preview) {
        [[NSDistributedNotificationCenter defaultCenter] addObserver:self
            selector:@selector(screenSaverWillStop:) name:@"com.apple.screensaver.willstop" object:nil];
    }
    return self;
}

- (void)prepareGlyphs {
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    for (NSUInteger layer = 0; layer < LayerCount; layer++) {
        CTFontRef font = CTFontCreateWithName(CFSTR("HiraginoSans-W6"), FontSizes[layer] * _scale, NULL);
        _baselines[layer] = (CTFontGetDescent(font) - CTFontGetAscent(font)) * 0.5;
        for (NSUInteger shade = 0; shade < ShadeCount; shade++) {
            const UInt8 *rgb = shade == 0 ? HeadColors[layer] : TrailColors[layer];
            CGFloat remaining = (ShadeCount - shade) / (CGFloat)(ShadeCount - 1);
            CGFloat brightness = shade == 0 ? 1 : remaining * remaining;
            CGFloat components[] = {
                rgb[0] * brightness / 255, rgb[1] * brightness / 255,
                rgb[2] * brightness / 255, 1
            };
            CGColorRef color = CGColorCreate(colorSpace, components);
            NSDictionary *attributes = @{
                (__bridge NSString *)kCTFontAttributeName: (__bridge id)font,
                (__bridge NSString *)kCTForegroundColorAttributeName: (__bridge id)color
            };
            for (NSUInteger glyph = 0; glyph < RAIN_GLYPH_COUNT; glyph++) {
                unichar character = rain_alphabet[glyph];
                NSString *text = [NSString stringWithCharacters:&character length:1];
                NSAttributedString *label = [[NSAttributedString alloc] initWithString:text attributes:attributes];
                CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)label);
                _lines[layer][shade][glyph] = line;
                if (shade == 0) _lineWidths[layer][glyph] = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
            }
            CGColorRelease(color);
        }
        CFRelease(font);
    }
    CGColorSpaceRelease(colorSpace);
}

- (void)dealloc {
    [[NSDistributedNotificationCenter defaultCenter] removeObserver:self];
    for (NSUInteger layer = 0; layer < LayerCount; layer++) {
        for (NSUInteger shade = 0; shade < ShadeCount; shade++) {
            for (NSUInteger glyph = 0; glyph < RAIN_GLYPH_COUNT; glyph++) {
                CTLineRef line = _lines[layer][shade][glyph];
                if (line) CFRelease(line);
            }
        }
    }
}

- (BOOL)isOpaque { return YES; }

- (void)layoutStreams {
    NSSize size = self.bounds.size;
    if (NSEqualSizes(size, _layoutSize)) return;

    _layoutSize = size;
    [_streams setLength:0];
    CGFloat left = 3;
    while (left < size.width) {
        NSUInteger layer = arc4random_uniform(LayerCount);
        CGFloat width = ColumnWidths[layer] * _scale;
        RainStream stream = { .x = left + width * 0.5, .layer = layer };
        ResetStream(&stream, size.height * (1.15 * RandomUnit() - 0.15));
        [_streams appendBytes:&stream length:sizeof(stream)];
        left += width + _scale * (1 + 8 * RandomUnit());
    }
}

- (void)startAnimation {
    [super startAnimation];
    _running = YES;
    _lastFrame = NSProcessInfo.processInfo.systemUptime;
    [self setNeedsDisplay:YES];
}

- (void)screenSaverWillStop:(NSNotification *)notification {
    (void)notification;
    if (_running) [self stopAnimation];
}

- (void)stopAnimation {
    _running = NO;
    [super stopAnimation];
}

- (void)animateOneFrame {
    if (!_running) return;
    [self layoutStreams];
    NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
    CGFloat elapsed = MIN(now - _lastFrame, 0.08);
    _lastFrame = now;

    RainStream *streams = _streams.mutableBytes;
    for (NSUInteger index = 0; index < _streams.length / sizeof(RainStream); index++) {
        RainStream *stream = &streams[index];
        CGFloat step = RowHeights[stream->layer] * _scale;
        CGFloat previousY = stream->y;
        stream->y += elapsed * stream->speed * _scale;
        NSInteger rows = (NSInteger)(floor(stream->y / step) - floor(previousY / step));
        for (NSInteger row = 0; row < rows; row++) {
            memmove(stream->glyphs + 1, stream->glyphs,
                (stream->length - 1) * sizeof(*stream->glyphs));
            stream->glyphs[0] = RandomGlyph();
        }
        if (arc4random_uniform(6) == 0) {
            stream->glyphs[arc4random_uniform((uint32_t)stream->length)] = RandomGlyph();
        }
        if (stream->y - step * stream->length > _layoutSize.height) {
            ResetStream(stream, -step * (2 + 14 * RandomUnit()));
        }
    }
    [self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirtyRect {
    [self layoutStreams];
    CGContextRef context = NSGraphicsContext.currentContext.CGContext;
    CGContextSetRGBFillColor(context, 0, 0, 0, 1);
    CGContextFillRect(context, dirtyRect);
    CGContextSetTextMatrix(context, CGAffineTransformIdentity);

    const RainStream *streams = _streams.bytes;
    for (NSUInteger index = 0; index < _streams.length / sizeof(RainStream); index++) {
        const RainStream *stream = &streams[index];
        NSUInteger layer = stream->layer;
        CGFloat step = RowHeights[layer] * _scale;
        CGFloat headY = _layoutSize.height - step * floor(stream->y / step);
        for (NSUInteger age = 0; age < stream->length; age++) {
            CGFloat y = headY + age * step;
            if (y < -step || y > _layoutSize.height + step) continue;

            NSUInteger shade = age == 0 ? 0 : 1 + age * (ShadeCount - 1) / stream->length;
            RainGlyph glyph = stream->glyphs[age];
            CGFloat x = stream->x - _lineWidths[layer][glyph.index] * 0.5;
            if (glyph.mirrored) {
                CGContextSaveGState(context);
                CGContextTranslateCTM(context, 2 * stream->x, 0);
                CGContextScaleCTM(context, -1, 1);
            }
            CGContextSetTextPosition(context, x, y + _baselines[layer]);
            CTLineDraw(_lines[layer][shade][glyph.index], context);
            if (glyph.mirrored) CGContextRestoreGState(context);
        }
    }
}

@end
