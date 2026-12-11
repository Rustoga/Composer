#import <AudioUnit/AUAudioUnit.h>
#import <CoreAudioKit/CoreAudioKit.h>
#import <QuartzCore/QuartzCore.h>
#import "OceanNoiseGeneratorDSP.hpp"

@class OceanNoiseGeneratorAU;

NS_ASSUME_NONNULL_BEGIN

@interface OceanNoiseGeneratorViewController : AUViewController

@property (nonatomic, readonly, strong) OceanNoiseGeneratorAU *audioUnit;

+ (OceanNoiseGeneratorAU * _Nullable)createAudioUnitWithComponentDescription:(AudioComponentDescription)desc
                                                                       error:(NSError * _Nullable *)error;

- (void)setAudioUnit:(OceanNoiseGeneratorAU *)au;

@end

NS_ASSUME_NONNULL_END
