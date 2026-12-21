#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// What a plugin added to the engine, such as the handler of a method or the opener of a screen, which lasts until `disconnect` or until a later addition under the same name replaces it.
NS_SWIFT_SENDABLE
@interface HaylenConnection : NSObject

@property(nonatomic, readonly, getter=isConnected) BOOL connected;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Removes what the connection added, once, from any thread.
- (void)disconnect;

@end

NS_ASSUME_NONNULL_END
