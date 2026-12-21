#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#import "haylen/platform/apple/HaylenRequirement.h"

NS_ASSUME_NONNULL_BEGIN

// Tells what the app holds: the keys of its `Info.plist`, the classes it links and, on macOS and Mac Catalyst, the entitlements it signs with. An app may leave out what a plugin needs, so a plugin checks what it needs before it calls a system API that needs it, and a missing requirement logs once what is missing and how to add it and fails the call with the code `unsupported` instead of crashing the app. Every method works from any thread.
NS_SWIFT_SENDABLE
@interface HaylenRequirements : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

- (BOOL)hasInfoPlistKey:(NSString*)key;

// Whether the `Info.plist` gives the key a text.
- (BOOL)hasUsageDescription:(NSString*)key;

- (BOOL)hasBackgroundMode:(NSString*)mode;

// Whether a scheme of `CFBundleURLTypes` matches, ignoring case.
- (BOOL)hasURLScheme:(NSString*)scheme;

// Whether the app links the class, which its framework or SDK brings.
- (BOOL)hasClass:(NSString*)name;

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
// Whether the app signs with the entitlement and its value is not `false`.
- (BOOL)hasEntitlement:(NSString*)key;
#endif

// The requirements that the app lacks, in their order.
- (NSArray<HaylenRequirement*>*)missing:(NSArray<HaylenRequirement*>*)requirements;

// Returns `NO` with an error when the app lacks any of the requirements, after it logged each missing one once. The user info of the error holds the failure that a handler replies with, `message`, the code `unsupported` and `data`, whose `missing` lists each missing requirement as `{kind, name, file, snippet}`, so `reply(NO, error.userInfo)` fails the call.
- (BOOL)require:(NSArray<HaylenRequirement*>*)requirements error:(NSError**)error;

@end

NS_ASSUME_NONNULL_END
