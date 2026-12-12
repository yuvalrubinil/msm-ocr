// Lets JavaScript use the Swift SDK, in src/sdk/ios.
#import <MathOcrSpec/MathOcrSpec.h>
#import <React/RCTUtils.h>
#import <UIKit/UIKit.h>
#if __has_include(<MathOcr/MathOcr-Swift.h>)
#import <MathOcr/MathOcr-Swift.h>
#else
#import "MathOcr-Swift.h"
#endif

@interface RCTMathOcr : NSObject <NativeMathOcrSpec>
@end

@implementation RCTMathOcr {
    BOOL _scanning;  // only on the main thread
}

+ (NSString *)moduleName {
    return @"MathOcr";
}

// Every iPhone that runs iOS 15 is 64-bit, and the xcframework is in the app.
- (NSNumber *)isSupported {
    return @YES;
}

- (void)scanMath:(NSDictionary *)labels resolve:(RCTPromiseResolveBlock)resolve reject:(RCTPromiseRejectBlock)reject {
    dispatch_async(dispatch_get_main_queue(), ^{
        UIViewController *controller = RCTPresentedViewController();
        if (!controller) return reject(@"NO_ACTIVITY", @"The app isn't on the screen", nil);
        if (self->_scanning) return reject(@"SCANNER_BUSY", @"The scanner is already open", nil);
        self->_scanning = YES;
        [MathOcrBridge scanFrom:controller
                         labels:labels
                           done:^(NSArray<NSDictionary<NSString *, id> *> *exercises) {
                             self->_scanning = NO;
                             resolve(exercises);
                           }];
    });
}

- (void)readMath:(NSString *)uri resolve:(RCTPromiseResolveBlock)resolve reject:(RCTPromiseRejectBlock)reject {
    [MathOcrBridge read:uri
                   done:^(NSString *page, NSString *code) {
                     if (page) return resolve(page);
                     reject(code, [code isEqual:@"MODEL_FAILED"] ? @"Can't load the model" : @"Can't read the photo", nil);
                   }];
}

- (std::shared_ptr<facebook::react::TurboModule>)getTurboModule:(const facebook::react::ObjCTurboModule::InitParams &)params {
    return std::make_shared<facebook::react::NativeMathOcrSpecJSI>(params);
}

@end
