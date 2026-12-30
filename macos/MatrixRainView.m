#import <CoreText/CoreText.h>
#import <ScreenSaver/ScreenSaver.h>
#import <string.h>

#include "../common/glyphs.h"
#include "../common/settings.h"

enum { LayerCount = RAIN_LAYERS, ShadeCount = RAIN_SHADES };

static const CGFloat FontSizes[LayerCount] = {12, 19, 28};
static const CGFloat RowHeights[LayerCount] = {15, 23, 32};
static const CGFloat Speeds[LayerCount] = {60, 105, 165};
static const CGFloat ColumnWidths[LayerCount] = {15, 23, 33};
typedef struct {
    CGFloat x, y, speed;
    NSUInteger layer, length;
    RainGlyph glyphs[RAIN_MAX_TRAIL];
} RainStream;

static CGFloat RandomUnit(void) {
    return arc4random_uniform(10000) / 10000.0;
}

static RainGlyph RandomGlyph(void) {
    return rain_glyph_from_random(arc4random_uniform(RAIN_GLYPH_COUNT * 4));
}

static void ResetStream(RainStream *stream, CGFloat y, unsigned density) {
    stream->y = y;
    stream->speed = Speeds[stream->layer] * (0.72 + RandomUnit() * 0.58);
    stream->length = rain_trail_length(12 + arc4random_uniform(RAIN_DEFAULT_MAX_TRAIL - 11), density);
    for (NSUInteger index = 0; index < stream->length; index++) {
        stream->glyphs[index] = RandomGlyph();
    }
}

static ScreenSaverDefaults *RainDefaults(void) {
    return [ScreenSaverDefaults defaultsForModuleWithName:@"local.matrix-rain.screensaver"];
}

static RainSettings ReadSettings(void) {
    NSDictionary *saved = [RainDefaults() dictionaryForKey:@"RainSettings"];
    RainSettings settings = rain_default_settings();
    if ([saved[@"speed"] isKindOfClass:NSNumber.class]) settings.speed = [saved[@"speed"] unsignedIntValue];
    if ([saved[@"density"] isKindOfClass:NSNumber.class]) settings.density = [saved[@"density"] unsignedIntValue];
    if ([saved[@"color"] isKindOfClass:NSNumber.class]) settings.color = [saved[@"color"] unsignedIntValue];
    return rain_valid_settings(settings);
}

static NSColor *RainColorWellValue(uint32_t rgb) {
    return [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.0
        green:((rgb >> 8) & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:1];
}

@interface MatrixRainView : ScreenSaverView {
    NSMutableData *_streams;
    NSSize _layoutSize;
    CTLineRef _lines[LayerCount][ShadeCount][RAIN_GLYPH_COUNT];
    CGFloat _lineWidths[LayerCount][RAIN_GLYPH_COUNT];
    CGFloat _baselines[LayerCount];
    NSTimeInterval _lastFrame, _lastSettingsCheck;
    RainSettings _settings;
    NSWindow *_settingsWindow;
    NSSlider *_speedSlider, *_densitySlider;
    NSTextField *_speedValue, *_densityValue;
    NSColorWell *_colorWell;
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
    _settings = ReadSettings();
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
            unsigned char rgb[3];
            rain_color(_settings, (unsigned)layer, (unsigned)shade, rgb);
            CGFloat components[] = {rgb[0] / 255.0, rgb[1] / 255.0, rgb[2] / 255.0, 1};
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
    [self releaseGlyphs];
}

- (void)releaseGlyphs {
    for (NSUInteger layer = 0; layer < LayerCount; layer++) {
        for (NSUInteger shade = 0; shade < ShadeCount; shade++) {
            for (NSUInteger glyph = 0; glyph < RAIN_GLYPH_COUNT; glyph++) {
                CTLineRef line = _lines[layer][shade][glyph];
                if (line) CFRelease(line);
                _lines[layer][shade][glyph] = NULL;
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
        ResetStream(&stream, size.height * (1.15 * RandomUnit() - 0.15), _settings.density);
        [_streams appendBytes:&stream length:sizeof(stream)];
        left += rain_column_spacing(width, _scale * (1 + 8 * RandomUnit()), _settings.density);
    }
}

- (void)startAnimation {
    [super startAnimation];
    _running = YES;
    [self applySettings:ReadSettings()];
    _lastSettingsCheck = _lastFrame = NSProcessInfo.processInfo.systemUptime;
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
    NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
    if (self.isPreview && now - _lastSettingsCheck >= 1) {
        [self applySettings:ReadSettings()];
        _lastSettingsCheck = now;
    }
    [self layoutStreams];
    CGFloat elapsed = MIN(now - _lastFrame, 0.08) * _settings.speed / RAIN_DEFAULT_PERCENT;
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
            ResetStream(stream, -step * (2 + 14 * RandomUnit()), _settings.density);
        }
    }
    [self setNeedsDisplay:YES];
}

- (void)applySettings:(RainSettings)settings {
    BOOL colorChanged = _settings.color != settings.color;
    if (_settings.density != settings.density) _layoutSize = NSMakeSize(-1, -1);
    _settings = settings;
    if (colorChanged) {
        [self releaseGlyphs];
        [self prepareGlyphs];
    }
    [self setNeedsDisplay:YES];
}

- (BOOL)hasConfigureSheet { return YES; }

- (NSWindow *)configureSheet {
    if (!_settingsWindow) {
        _settingsWindow = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 392, 168)
            styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
        _settingsWindow.title = @"Matrix Rain Settings";

        NSView *content = _settingsWindow.contentView;
        NSArray<NSString *> *labels = @[@"Speed", @"Density", @"Rain color"];
        for (NSUInteger index = 0; index < labels.count; index++) {
            NSTextField *label = [NSTextField labelWithString:labels[index]];
            label.frame = NSMakeRect(20, 128 - index * 32, 90, 20);
            [content addSubview:label];
        }

        _speedSlider = [NSSlider sliderWithValue:RAIN_DEFAULT_PERCENT minValue:RAIN_MIN_SPEED
            maxValue:RAIN_MAX_SPEED target:self action:@selector(updateSettingsLabels:)];
        _densitySlider = [NSSlider sliderWithValue:RAIN_DEFAULT_PERCENT minValue:RAIN_MIN_DENSITY
            maxValue:RAIN_MAX_DENSITY target:self action:@selector(updateSettingsLabels:)];
        _speedSlider.frame = NSMakeRect(116, 127, 194, 22);
        _densitySlider.frame = NSMakeRect(116, 95, 194, 22);
        [_speedSlider setAccessibilityLabel:@"Speed"];
        [_densitySlider setAccessibilityLabel:@"Density"];
        [content addSubview:_speedSlider];
        [content addSubview:_densitySlider];

        _speedValue = [NSTextField labelWithString:@""];
        _densityValue = [NSTextField labelWithString:@""];
        _speedValue.frame = NSMakeRect(320, 128, 50, 20);
        _densityValue.frame = NSMakeRect(320, 96, 50, 20);
        _speedValue.alignment = NSTextAlignmentRight;
        _densityValue.alignment = NSTextAlignmentRight;
        [content addSubview:_speedValue];
        [content addSubview:_densityValue];

        _colorWell = [[NSColorWell alloc] initWithFrame:NSMakeRect(116, 63, 62, 24)];
        [_colorWell setAccessibilityLabel:@"Rain color"];
        [content addSubview:_colorWell];

        NSButton *reset = [NSButton buttonWithTitle:@"Reset" target:self action:@selector(resetSettings:)];
        NSButton *cancel = [NSButton buttonWithTitle:@"Cancel" target:self action:@selector(cancelSettings:)];
        NSButton *save = [NSButton buttonWithTitle:@"Save" target:self action:@selector(saveSettings:)];
        reset.frame = NSMakeRect(16, 12, 76, 32);
        cancel.frame = NSMakeRect(208, 12, 84, 32);
        save.frame = NSMakeRect(290, 12, 86, 32);
        cancel.keyEquivalent = @"\e";
        save.keyEquivalent = @"\r";
        [content addSubview:reset];
        [content addSubview:cancel];
        [content addSubview:save];
        _settingsWindow.initialFirstResponder = _speedSlider;
    }
    if (!_settingsWindow.sheetParent) [self populateSettings:ReadSettings()];
    return _settingsWindow;
}

- (void)populateSettings:(RainSettings)settings {
    _speedSlider.integerValue = settings.speed;
    _densitySlider.integerValue = settings.density;
    _colorWell.color = RainColorWellValue(settings.color);
    [self updateSettingsLabels:nil];
}

- (void)updateSettingsLabels:(id)sender {
    (void)sender;
    _speedValue.stringValue = [NSString stringWithFormat:@"%ld%%", (long)_speedSlider.integerValue];
    _densityValue.stringValue = [NSString stringWithFormat:@"%ld%%", (long)_densitySlider.integerValue];
}

- (void)resetSettings:(id)sender {
    (void)sender;
    [self populateSettings:rain_default_settings()];
}

- (void)cancelSettings:(id)sender {
    (void)sender;
    [self closeSettings];
}

- (void)saveSettings:(id)sender {
    (void)sender;
    NSColor *color = [_colorWell.color colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    uint32_t rgb = _settings.color;
    if (color) {
        rgb = (uint32_t)lround(color.redComponent * 255) << 16 |
              (uint32_t)lround(color.greenComponent * 255) << 8 |
              (uint32_t)lround(color.blueComponent * 255);
    }
    RainSettings settings = rain_valid_settings((RainSettings){
        (unsigned)_speedSlider.integerValue, (unsigned)_densitySlider.integerValue, rgb
    });
    ScreenSaverDefaults *defaults = RainDefaults();
    [defaults setObject:@{@"speed": @(settings.speed), @"density": @(settings.density),
        @"color": @(settings.color)} forKey:@"RainSettings"];
    [defaults synchronize];
    [self applySettings:settings];
    [self closeSettings];
}

- (void)closeSettings {
    [_colorWell deactivate];
    if (_settingsWindow.sheetParent) {
        [_settingsWindow.sheetParent endSheet:_settingsWindow];
    } else {
        [_settingsWindow orderOut:nil];
    }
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
