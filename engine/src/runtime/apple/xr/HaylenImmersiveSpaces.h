#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// What the runtime of visionOS asks of the Swift class `HaylenImmersiveSpace` of the Swift helpers of the SDK, which opens the immersive spaces of the engine as SwiftUI scenes of the app.
@protocol HaylenImmersiveSpaces <NSObject>

// The kinds of immersive sessions whose spaces the app holds, `immersiveVr` and `immersiveAr`, which `xr.modes` of `haylen.json` names.
@property(class, nonatomic, readonly) NSArray<NSString*>* modes;

// Opens the space of an identifier, `haylen.immersiveVr` or `haylen.immersiveAr`, or calls `failure` with the reason why the system did not.
+ (void)openSpace:(NSString*)identifier failure:(void (^)(NSError* error))failure;

@end

NS_ASSUME_NONNULL_END
