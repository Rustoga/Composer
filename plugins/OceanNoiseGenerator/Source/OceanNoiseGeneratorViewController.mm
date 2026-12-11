#import "OceanNoiseGeneratorViewController.hpp"
#import "OceanNoiseGeneratorAU.hpp"

@interface LevelMeterView : NSView
@property (nonatomic) float levelL;
@property (nonatomic) float levelR;
@end

@implementation LevelMeterView
- (void)drawRect:(NSRect)dirtyRect
{
    [super drawRect:dirtyRect];
    NSRect bounds = [self bounds];
    CGFloat h = bounds.size.height;
    CGFloat mid = h / 2.0f;
    CGFloat meterW = (bounds.size.width - 20.0f) / 2.0f;

    // Background
    [[NSColor lightGrayColor] setFill];
    NSRectFill(bounds);

    // Center line
    [[NSColor darkGrayColor] set];
    NSBezierPath *line = [NSBezierPath bezierPath];
    [line moveToPoint:NSMakePoint(0, mid)];
    [line lineToPoint:NSMakePoint(bounds.size.width, mid)];
    [line setLineWidth:1.0];
    [line stroke];

    // Left meter (goes up from center)
    CGFloat lh = _levelL * mid;
    NSRect lrect = NSMakeRect(10, mid - lh, meterW, lh);
    [[NSColor blueColor] setFill];
    NSRectFill(lrect);

    // Right meter (goes down from center)
    CGFloat rh = _levelR * mid;
    NSRect rrect = NSMakeRect(10 + meterW + 10, mid, meterW, rh);
    [[NSColor greenColor] setFill];
    NSRectFill(rrect);
}

- (instancetype)initWithFrame:(NSRect)frameRect
{
    self = [super initWithFrame:frameRect];
    if (self) {
        _levelL = 0.0f;
        _levelR = 0.0f;
    }
    return self;
}
@end

@implementation OceanNoiseGeneratorViewController
{
    OceanNoiseGeneratorAU *_au;
    NSMutableArray<NSSlider *> *_sliders;
    NSMutableArray<NSTextField *> *_valueFields;
    NSMutableArray *_observerTokens;
    LevelMeterView *_meterView;
    NSSegmentedControl *_modeControl;
    NSTimer *_meterTimer;
}

- (instancetype)init
{
    self = [super init];
    if (self) {
        _observerTokens = [NSMutableArray array];
    }
    return self;
}

+ (OceanNoiseGeneratorAU * _Nullable)createAudioUnitWithComponentDescription:(AudioComponentDescription)desc
                                                                       error:(NSError * _Nullable *)error
{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wblock-capture-autoreleasing"
    __block OceanNoiseGeneratorAU *result = nil;
    [OceanNoiseGeneratorAU audioUnitWithComponentDescription:desc options:0 completionHandler:^(OceanNoiseGeneratorAU * __nullable au, NSError * __nullable err) {
        result = au;
        if (error && err) *error = err;
    }];
#pragma clang diagnostic pop
    return result;
}

- (void)setAudioUnit:(OceanNoiseGeneratorAU *)au
{
    _au = au;
}

- (OceanNoiseGeneratorAU *)audioUnit
{
    return _au;
}

- (void)loadView
{
    self.view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 380, 520)];
    self.view.wantsLayer = YES;
    self.view.layer.backgroundColor = NSColor.whiteColor.CGColor;

    _sliders = [NSMutableArray array];
    _valueFields = [NSMutableArray array];

    // Mode selector at top
    NSTextField *modeLabel = [[NSTextField alloc] initWithFrame:NSMakeRect(12, 482, 100, 16)];
    modeLabel.editable = NO;
    modeLabel.bezeled = NO;
    modeLabel.drawsBackground = NO;
    modeLabel.textColor = NSColor.blackColor;
    modeLabel.font = [NSFont boldSystemFontOfSize:12];
    modeLabel.stringValue = @"Instrument Mode";
    [self.view addSubview:modeLabel];

    _modeControl = [[NSSegmentedControl alloc] initWithFrame:NSMakeRect(12, 458, 320, 26)];
    _modeControl.segmentCount = OceanModeCount;
    [_modeControl setLabel:@"Ocean" forSegment:OceanModeOcean];
    [_modeControl setLabel:@"Rain" forSegment:OceanModeRain];
    [_modeControl setLabel:@"Wind" forSegment:OceanModeWind];
    [_modeControl setLabel:@"White" forSegment:OceanModeWhiteNoise];
    [_modeControl setLabel:@"Pink" forSegment:OceanModePinkNoise];
    _modeControl.selectedSegment = OceanModeOcean;
    _modeControl.target = self;
    _modeControl.action = @selector(modeChanged:);
    [_modeControl setSegmentStyle:NSSegmentStyleRoundRect];
    [self.view addSubview:_modeControl];

    // Level meters
    _meterView = [[LevelMeterView alloc] initWithFrame:NSMakeRect(12, 400, 320, 40)];
    _meterView.levelL = 0.0f;
    _meterView.levelR = 0.0f;
    [self.view addSubview:_meterView];

    NSTextField *meterLabelL = [[NSTextField alloc] initWithFrame:NSMakeRect(12, 384, 50, 14)];
    meterLabelL.editable = NO;
    meterLabelL.bezeled = NO;
    meterLabelL.drawsBackground = NO;
    meterLabelL.font = [NSFont systemFontOfSize:9];
    meterLabelL.stringValue = @"L";
    [self.view addSubview:meterLabelL];

    NSTextField *meterLabelR = [[NSTextField alloc] initWithFrame:NSMakeRect(282, 384, 50, 14)];
    meterLabelR.editable = NO;
    meterLabelR.bezeled = NO;
    meterLabelR.drawsBackground = NO;
    meterLabelR.font = [NSFont systemFontOfSize:9];
    meterLabelR.stringValue = @"R";
    [self.view addSubview:meterLabelR];

    // Sliders
    struct {
        const char *name;
        float min;
        float max;
        float def;
    } specs[] = {
        { "Core Mix", 0.0f, 1.0f, 0.5f },
        { "Far Waves", 0.0f, 1.0f, 0.4f },
        { "Close Waves", 0.0f, 1.0f, 0.3f },
        { "Air", 0.0f, 1.0f, 0.2f },
        { "LFO Rate (Hz)", 0.05f, 8.0f, 0.6f },
        { "LFO Depth", 0.0f, 1.0f, 0.8f },
        { "Close LPF (Hz)", 200.0f, 8000.0f, 4000.0f },
    };

    CGFloat y = 360.0f;
    for (NSUInteger i = 0; i < 7; ++i) {
        NSTextField *label = [[NSTextField alloc] initWithFrame:NSMakeRect(12, y + 6, 140, 16)];
        label.editable = NO;
        label.bezeled = NO;
        label.drawsBackground = NO;
        label.textColor = NSColor.blackColor;
        label.font = [NSFont systemFontOfSize:12];
        label.stringValue = [NSString stringWithUTF8String:specs[i].name];
        [self.view addSubview:label];

        NSSlider *slider = [[NSSlider alloc] initWithFrame:NSMakeRect(12, y, 260, 22)];
        slider.minValue = specs[i].min;
        slider.maxValue = specs[i].max;
        slider.floatValue = specs[i].def;
        slider.tag = (int)(i + 1);  // +1 because mode is param 0
        slider.target = self;
        slider.action = @selector(sliderChanged:);
        slider.controlSize = NSControlSizeRegular;
        [self.view addSubview:slider];
        [_sliders addObject:slider];

        NSTextField *value = [[NSTextField alloc] initWithFrame:NSMakeRect(280, y + 2, 50, 18)];
        value.editable = NO;
        value.bezeled = NO;
        value.drawsBackground = NO;
        value.font = [NSFont systemFontOfSize:12];
        value.stringValue = [NSString stringWithFormat:@"%.2f", specs[i].def];
        [self.view addSubview:value];
        [_valueFields addObject:value];

        y -= 44.0f;
    }
}

- (void)viewDidAppear
{
    [super viewDidAppear];
    [self wireParameters];
    [self startMeterUpdates];
}

- (void)startMeterUpdates
{
    if (_meterTimer) return;
    _meterTimer = [NSTimer scheduledTimerWithTimeInterval:1.0/30.0 target:self selector:@selector(updateMeters) userInfo:nil repeats:YES];
}

- (void)updateMeters
{
    if (!_au) return;
    float peakL = _au.dspKernel->getPeakLevelL();
    float peakR = _au.dspKernel->getPeakLevelR();
    _meterView.levelL = peakL;
    _meterView.levelR = peakR;
    _meterView.needsDisplay = YES;
}

- (void)wireParameters
{
    if (!_au) return;

    AUParameter *params[] = { _au.modeParam, _au.coreMixParam, _au.farMixParam, _au.closeMixParam,
                              _au.airMixParam, _au.lfoRateParam, _au.lfoDepthParam,
                              _au.closeCutoffParam };

    // Set mode selector
    _modeControl.selectedSegment = (int)_au.modeParam.value;

    for (NSUInteger i = 0; i < OceanParameterCount; ++i) {
        AUParameter *param = params[i];
        if (!param) continue;

        if (i == OceanParameterMode) continue; // handled by segmented control

        NSSlider *slider = _sliders[i - 1];
        NSTextField *field = _valueFields[i - 1];

        slider.floatValue = param.value;
        field.stringValue = [NSString stringWithFormat:@"%.2f", param.value];

        __weak typeof(self) weakSelf = self;
        AUParameterObserverToken token = [param tokenByAddingParameterObserver:^(AUParameterAddress address, AUValue value) {
            OceanNoiseGeneratorViewController *vc = weakSelf;
            if (!vc) return;
            NSUInteger idx = (NSUInteger)address;
            if (idx == OceanParameterMode) {
                vc->_modeControl.selectedSegment = (int)value;
            } else if (idx >= 1 && idx < vc->_sliders.count + 1) {
                NSUInteger si = idx - 1;
                vc->_sliders[si].floatValue = value;
                vc->_valueFields[si].stringValue = [NSString stringWithFormat:@"%.2f", value];
            }
        }];
        [_observerTokens addObject:[NSValue valueWithPointer:token]];
    }
}

- (void)modeChanged:(NSSegmentedControl *)control
{
    if (!_au) return;
    [_au.modeParam setValue:(float)control.selectedSegment originator:nil];
}

- (void)sliderChanged:(NSSlider *)slider
{
    if (!_au) return;

    NSUInteger idx = (NSUInteger)slider.tag;
    AUParameter *param = nil;
    switch (idx) {
        case OceanParameterCoreMix: param = _au.coreMixParam; break;
        case OceanParameterFarMix: param = _au.farMixParam; break;
        case OceanParameterCloseMix: param = _au.closeMixParam; break;
        case OceanParameterAirMix: param = _au.airMixParam; break;
        case OceanParameterLFORate: param = _au.lfoRateParam; break;
        case OceanParameterLFODepth: param = _au.lfoDepthParam; break;
        case OceanParameterCloseLPFCutoff: param = _au.closeCutoffParam; break;
        default: break;
    }
    if (param) {
        [param setValue:slider.floatValue originator:nil];
        NSUInteger si = idx - 1;
        if (si < _valueFields.count) {
            _valueFields[si].stringValue = [NSString stringWithFormat:@"%.2f", slider.floatValue];
        }
    }
}

@end
