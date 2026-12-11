#import "OceanNoiseGeneratorAU.hpp"
#import "OceanNoiseGeneratorViewController.hpp"
#import <AudioToolbox/AUAudioUnitImplementation.h>

extern "C" AudioComponentPlugInInterface * _Nullable OceanNoiseGeneratorAUFactory(const AudioComponentDescription * _Nonnull inDesc) {
    NSError *error = nil;
    OceanNoiseGeneratorAU *au = [[OceanNoiseGeneratorAU alloc] initWithComponentDescription:*inDesc options:0 error:&error];
    if (!au) return nil;
    return (AudioComponentPlugInInterface *)(__bridge void *)au;
}

CFStringRef _Nonnull kOceanParameter_Mode = CFSTR("mode");
CFStringRef _Nonnull kOceanParameter_CoreMix = CFSTR("coreMix");
CFStringRef _Nonnull kOceanParameter_FarMix = CFSTR("farMix");
CFStringRef _Nonnull kOceanParameter_CloseMix = CFSTR("closeMix");
CFStringRef _Nonnull kOceanParameter_AirMix = CFSTR("airMix");
CFStringRef _Nonnull kOceanParameter_LFORate = CFSTR("lfoRate");
CFStringRef _Nonnull kOceanParameter_LFODepth = CFSTR("lfoDepth");
CFStringRef _Nonnull kOceanParameter_CloseLPFCutoff = CFSTR("closeLPFCutoff");

@interface OceanNoiseGeneratorAU ()

@property (nonatomic, readwrite, copy) AUInternalRenderBlock internalRenderBlock;

@end

@implementation OceanNoiseGeneratorAU
{
    AUParameter *_modeParam;
    AUParameter *_coreMixParam;
    AUParameter *_farMixParam;
    AUParameter *_closeMixParam;
    AUParameter *_airMixParam;
    AUParameter *_lfoRateParam;
    AUParameter *_lfoDepthParam;
    AUParameter *_closeCutoffParam;
}

+ (instancetype)audioUnitWithComponentDescription:(AudioComponentDescription)desc
                                           options:(AudioComponentInstantiationOptions)options
                                     completionHandler:(void ( ^ _Nullable)(OceanNoiseGeneratorAU * __nullable, NSError * __nullable))completionHandler
{
    OceanNoiseGeneratorAU *au = [[OceanNoiseGeneratorAU alloc] initWithComponentDescription:desc options:options error:nil];
    if (au) {
        [au setupParameterTree];
        [au setupRenderBlock];
    }
    completionHandler(au, nil);
    return au;
}

- (instancetype)initWithComponentDescription:(AudioComponentDescription)desc
                                      options:(AudioComponentInstantiationOptions)options
                                        error:(NSError * __nullable *)outError
{
    self = [super initWithComponentDescription:desc options:options error:outError];
    if (self) {
        _dspKernel = new OceanDSPKernel();
    }
    return self;
}

- (void)dealloc
{
    delete _dspKernel;
    _dspKernel = nullptr;
}

- (void)setupParameterTree
{
    NSArray *names = @[ @"Mode", @"Core Mix", @"Far Waves", @"Close Waves", @"Air", @"LFO Rate", @"LFO Depth", @"Close LPF" ];
    float defaults[] = { 0.0f, 0.5f, 0.4f, 0.3f, 0.2f, 0.6f, 0.8f, 4000.0f };
    float mins[] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 0.0f, 200.0f };
    float maxs[] = { 4.0f, 1.0f, 1.0f, 1.0f, 1.0f, 8.0f, 1.0f, 8000.0f };

    NSMutableArray *params = [NSMutableArray array];
    for (NSUInteger i = 0; i < OceanParameterCount; ++i) {
        AudioUnitParameterUnit unit = kAudioUnitParameterUnit_LinearGain;
        if (i == OceanParameterMode) {
            unit = kAudioUnitParameterUnit_Indexed;
        } else if (i == OceanParameterLFORate || i == OceanParameterCloseLPFCutoff) {
            unit = kAudioUnitParameterUnit_Hertz;
        } else if (i == OceanParameterLFODepth) {
            unit = kAudioUnitParameterUnit_Generic;
        }

        NSArray *valueStrings = nil;
        if (i == OceanParameterMode) {
            valueStrings = @[ @"Ocean", @"Rain", @"Wind", @"White Noise", @"Pink Noise" ];
        }

        AUParameter *param = [AUParameterTree createParameterWithIdentifier:[NSString stringWithFormat:@"param%lu", (unsigned long)i]
                                                               name:names[i]
                                                             address:(AUParameterAddress)i
                                                                 min:mins[i]
                                                                 max:maxs[i]
                                                                 unit:unit
                                                           unitName:nil
                                                             flags:kAudioUnitParameterFlag_ValuesHaveStrings
                                                     valueStrings:valueStrings
                                            dependentParameters:nil];
        [param setValue:defaults[i]];
        [params addObject:param];
    }

    self.parameterTree = [AUParameterTree createTreeWithChildren:params];

    _modeParam          = [self.parameterTree parameterWithAddress:OceanParameterMode];
    _coreMixParam       = [self.parameterTree parameterWithAddress:OceanParameterCoreMix];
    _farMixParam        = [self.parameterTree parameterWithAddress:OceanParameterFarMix];
    _closeMixParam      = [self.parameterTree parameterWithAddress:OceanParameterCloseMix];
    _airMixParam        = [self.parameterTree parameterWithAddress:OceanParameterAirMix];
    _lfoRateParam       = [self.parameterTree parameterWithAddress:OceanParameterLFORate];
    _lfoDepthParam      = [self.parameterTree parameterWithAddress:OceanParameterLFODepth];
    _closeCutoffParam   = [self.parameterTree parameterWithAddress:OceanParameterCloseLPFCutoff];
}

- (void)setupRenderBlock
{
    __weak OceanNoiseGeneratorAU *weakSelf = self;
    self.internalRenderBlock = ^AUAudioUnitStatus(AudioUnitRenderActionFlags * __unused actionFlags,
                                                  const AudioTimeStamp * __unused timestamp,
                                                  AUAudioFrameCount frameCount,
                                                  NSInteger __unused outputBusNumber,
                                                  AudioBufferList *outputData,
                                                  const AURenderEvent * __unused realtimeEventListHead,
                                                  AURenderPullInputBlock __unused pullInputBlock) {
        OceanNoiseGeneratorAU *au = weakSelf;
        if (!au) return -1;
        au->_dspKernel->setParameter(OceanParameterMode,          au->_modeParam.value);
        au->_dspKernel->setParameter(OceanParameterCoreMix,       au->_coreMixParam.value);
        au->_dspKernel->setParameter(OceanParameterFarMix,        au->_farMixParam.value);
        au->_dspKernel->setParameter(OceanParameterCloseMix,      au->_closeMixParam.value);
        au->_dspKernel->setParameter(OceanParameterAirMix,        au->_airMixParam.value);
        au->_dspKernel->setParameter(OceanParameterLFORate,       au->_lfoRateParam.value);
        au->_dspKernel->setParameter(OceanParameterLFODepth,      au->_lfoDepthParam.value);
        au->_dspKernel->setParameter(OceanParameterCloseLPFCutoff, au->_closeCutoffParam.value);

        if (outputData->mNumberBuffers < 2) return -1;
        float *destL = (float *)outputData->mBuffers[0].mData;
        float *destR = (float *)outputData->mBuffers[1].mData;
        if (!destL || !destR) return -1;

        au->_dspKernel->render(frameCount, nullptr, nullptr, destL, destR);
        return noErr;
    };
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError
{
    BOOL ok = [super allocateRenderResourcesAndReturnError:outError];
    if (ok) {
        double sr = 44100.0;
        if (self.outputBusses.count > 0) {
            sr = self.outputBusses[0].format.sampleRate;
        }
        _dspKernel->init(sr);
        _dspKernel->reset();
    }
    return ok;
}

- (void)deallocateRenderResources
{
    [super deallocateRenderResources];
}

@end
