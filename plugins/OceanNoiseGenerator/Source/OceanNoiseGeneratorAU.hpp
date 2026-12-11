#import <AudioUnit/AUAudioUnit.h>

#import "OceanNoiseGeneratorDSP.hpp"

extern CFStringRef _Nonnull kOceanParameter_Mode;
extern CFStringRef _Nonnull kOceanParameter_CoreMix;
extern CFStringRef _Nonnull kOceanParameter_FarMix;
extern CFStringRef _Nonnull kOceanParameter_CloseMix;
extern CFStringRef _Nonnull kOceanParameter_AirMix;
extern CFStringRef _Nonnull kOceanParameter_LFORate;
extern CFStringRef _Nonnull kOceanParameter_LFODepth;
extern CFStringRef _Nonnull kOceanParameter_CloseLPFCutoff;

NS_ASSUME_NONNULL_BEGIN

@interface OceanNoiseGeneratorAU : AUAudioUnit

@property (nonatomic, readonly) OceanDSPKernel *dspKernel;

@property (nonatomic, readonly, strong) AUParameter *modeParam;
@property (nonatomic, readonly, strong) AUParameter *coreMixParam;
@property (nonatomic, readonly, strong) AUParameter *farMixParam;
@property (nonatomic, readonly, strong) AUParameter *closeMixParam;
@property (nonatomic, readonly, strong) AUParameter *airMixParam;
@property (nonatomic, readonly, strong) AUParameter *lfoRateParam;
@property (nonatomic, readonly, strong) AUParameter *lfoDepthParam;
@property (nonatomic, readonly, strong) AUParameter *closeCutoffParam;

+ (instancetype)audioUnitWithComponentDescription:(AudioComponentDescription)desc
                                           options:(AudioComponentInstantiationOptions)options
                                     completionHandler:(void (^ _Nullable)(OceanNoiseGeneratorAU * _Nullable, NSError * _Nullable))completionHandler;

@end

NS_ASSUME_NONNULL_END
