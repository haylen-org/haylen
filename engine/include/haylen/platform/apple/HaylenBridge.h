#pragma once

#import <Foundation/Foundation.h>

#import "haylen/platform/apple/HaylenHandler.h"

NS_ASSUME_NONNULL_BEGIN

// Native side of the platform bridge on Apple platforms. Handlers may be registered at any time, even before the app starts. They run on the main queue and may reply later from any thread. Bytes that the app sends arrive as NSData values in the parameters, and data views as VarnDataView values that share the memory of the app.
@interface HaylenBridge : NSObject

+ (void)registerHandler:(NSString*)method handler:(HaylenHandler)handler;
+ (void)removeHandler:(NSString*)method;

// Sends an event to the app from any thread, with NSData values that cross as byte buffers and VarnDataView values that cross as data views. A retained event waits for the first listener of its name, the batched events of a name that arrive in one frame reach the app as one list in order, and events sent while the app launches reach the first app once it starts.
+ (void)emit:(NSString*)event payload:(nullable id)payload;
+ (void)emit:(NSString*)event payload:(nullable id)payload retain:(BOOL)retain;
+ (void)emit:(NSString*)event payload:(nullable id)payload retain:(BOOL)retain batched:(BOOL)batched;

@end

NS_ASSUME_NONNULL_END
