#import "runtime/apple/HaylenViews+Runtime.h"

#include <stdexcept>
#include <string>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/HaylenConnection+Runtime.h"
#import "runtime/apple/NativeViews.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::Process;
using haylen::platform::apple::NativeViews;

@implementation HaylenViews {
    NSString* plugin;
}

- (instancetype)initWithPlugin:(NSString*)value {
    self = [super init];
    plugin = [value copy];
    return self;
}

// The connection removes the factory that the views kept, on the main thread, so a later factory of the same name outlives the end of an earlier connection.
- (HaylenConnection*)add:(NSString*)name factory:(HaylenViewFactory)factory {
    NSString* owner = plugin;
    // clang-format off
    HaylenViewFactory kept = BoundaryGuard::run(__func__, nil, [&]() -> HaylenViewFactory {
        if (name.length == 0) {
            throw std::invalid_argument("A native view of the plugin \"" + std::string(owner.UTF8String) + "\" needs a name.");
        }

        return Process::getCurrent().getCapabilities().get<NativeViews>().addFactory(owner, name, factory);
    });
    dispatch_block_t remove = ^{
        BoundaryGuard::run("the end of a native view of a plugin", [&] {
            Process::getCurrent().getCapabilities().get<NativeViews>().removeFactory(owner, name, kept);
        });
    };
    return [[HaylenConnection alloc] initWithAction:^{
        if (NSThread.isMainThread) {
            remove();
            return;
        }

        dispatch_async(dispatch_get_main_queue(), remove);
    }];
    // clang-format on
}

@end
