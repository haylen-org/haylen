#pragma once

#include <TargetConditionals.h>

#import "haylen/platform/apple/HaylenRequirements.h"

NS_ASSUME_NONNULL_BEGIN

// What the runtime reaches in the requirements of a plugin beyond their public API.
@interface HaylenRequirements ()

// The owner names what needs the requirements at the start of a sentence, such as `The plugin "share-sheet"`.
- (instancetype)initWithOwner:(NSString*)owner;

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
// The value of an entitlement that the app is signed with, or `nil`.
+ (nullable id)valueOfEntitlement:(NSString*)key;
#endif

@end

NS_ASSUME_NONNULL_END
