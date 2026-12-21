#import "haylen/platform/apple/HaylenBridge.h"

#include "platform/BoundaryGuard.hpp"
#include "runtime/apple/Bridge.hpp"

using haylen::platform::BoundaryGuard;

@implementation HaylenBridge

// The block takes the handler outside the guard, since a block made inside a lambda would keep the reference of the lambda to the parameter, which is gone once the method returns.
+ (void)registerHandler:(NSString*)method handler:(HaylenHandler)handler {
    HaylenCancellableHandler cancellable = ^HaylenCancel(id params, HaylenReply reply) {
      handler(params, reply);
      return nil;
    };
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::setHandler(method, cancellable); });
}

+ (void)registerCancellableHandler:(NSString*)method handler:(HaylenCancellableHandler)handler {
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::setHandler(method, handler); });
}

+ (void)removeHandler:(NSString*)method {
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::removeHandler(method); });
}

+ (void)emit:(NSString*)event payload:(nullable id)payload {
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::emit(event, payload, {}); });
}

+ (void)emit:(NSString*)event payload:(nullable id)payload retain:(BOOL)retain {
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::emit(event, payload, {.retain = retain == YES}); });
}

+ (void)emit:(NSString*)event payload:(nullable id)payload retain:(BOOL)retain batched:(BOOL)batched {
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::emit(event, payload, {.retain = retain == YES, .batched = batched == YES}); });
}

@end
