#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Something that a feature needs from the app, with the file that adds it and the snippet that the file takes.
NS_SWIFT_SENDABLE
@interface HaylenRequirement : NSObject

// One of `infoPlistKey`, `usageDescription`, `backgroundMode`, `urlScheme`, `class` and `entitlement`.
@property(nonatomic, readonly, copy) NSString* kind;

// The key, the mode, the scheme, the class or the entitlement.
@property(nonatomic, readonly, copy) NSString* name;

// The file that adds the requirement: `haylen.json` of the app, whose section of the platform under `platforms` takes the keys of the `Info.plist` and the entitlements, or `plugin.json` of the plugin for a framework, which only a plugin links.
@property(nonatomic, readonly, copy) NSString* file;

@property(nonatomic, readonly, copy) NSString* snippet;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// A key of the `Info.plist` with the text it takes, such as the app id of an SDK.
+ (instancetype)infoPlistKey:(NSString*)key value:(NSString*)value;

// The text of a permission prompt, such as `NSCameraUsageDescription`, without which the system ends the app at the call that asks for the permission.
+ (instancetype)usageDescription:(NSString*)key;

// A mode of `UIBackgroundModes`, such as `remote-notification`.
+ (instancetype)backgroundMode:(NSString*)mode;

// A scheme of `CFBundleURLTypes`, whose links open the app.
+ (instancetype)urlScheme:(NSString*)scheme;

// A class that a framework or a library brings, such as `CLLocationManager` of `CoreLocation.framework`, which the `apple.framework` contribution of a plugin links into the app.
+ (instancetype)className:(NSString*)name framework:(NSString*)framework;

// A boolean entitlement that the app signs with. Only macOS and Mac Catalyst tell an app its entitlements, so on iOS and tvOS the requirement never counts as missing, and the error of the API that needs it tells instead.
+ (instancetype)entitlement:(NSString*)key;

@end

NS_ASSUME_NONNULL_END
