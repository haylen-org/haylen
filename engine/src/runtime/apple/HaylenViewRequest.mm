#import "runtime/apple/HaylenViewRequest+Runtime.h"

#include <string>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "runtime/NativeWindow.hpp"
#import "runtime/apple/HaylenNativeViewHost.h"

using haylen::platform::BoundaryGuard;
using haylen::platform::NativeViewsClient;
using haylen::platform::NativeWindow;

@implementation HaylenViewRequest {
    __weak HaylenNativeViewHost* host;
}

- (instancetype)initWithHost:(HaylenNativeViewHost*)value viewId:(std::uint64_t)viewId params:(NSDictionary<NSString*, id>*)params mode:(NSString*)mode interaction:(NSString*)interaction focusable:(BOOL)focusable {
    self = [super init];
    host = value;
    _viewId = viewId;
    _params = [params copy];
    _mode = [mode copy];
    _interaction = [interaction copy];
    _focusable = focusable;
    return self;
}

- (void)detach {
    host = nil;
}

// The data travels as the JSON of the event, which a value that JSON cannot hold fails with the reason instead.
- (void)send:(NSString*)event data:(id)data {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        HaylenNativeViewHost* target = host;
        if (target == nil) {
            return;
        }

        id value = data != nil ? data : NSNull.null;
        if (![NSJSONSerialization isValidJSONObject:@[value]]) {
            [target fail:[NSString stringWithFormat:@"The native view sent the event \"%@\" with data that JSON cannot hold.", event]];
            return;
        }

        NSData* encoded = [NSJSONSerialization dataWithJSONObject:value options:NSJSONWritingFragmentsAllowed error:nil];
        const std::string name = event.UTF8String;
        const std::string text(static_cast<const char*>(encoded.bytes), encoded.length);
        [target report:NativeViewsClient::Event{.kind = NativeViewsClient::EventKind::Plugin, .name = name, .data = text}];
    });
    // clang-format on
}

- (void)setPreferredSize:(CGSize)size {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const float scale = NativeWindow::getScale();
        [host report:NativeViewsClient::Event{.kind = NativeViewsClient::EventKind::PreferredSize, .size = {static_cast<float>(size.width) * scale, static_cast<float>(size.height) * scale}}];
    });
    // clang-format on
}

- (void)showStream:(NSString*)name {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (![_mode isEqualToString:@"stream"]) {
            [host fail:@"A native view of the \"layered\" mode shows its view, so it names no video stream."];
            return;
        }

        const std::string stream = name.UTF8String;
        [host report:NativeViewsClient::Event{.kind = NativeViewsClient::EventKind::Ready, .name = stream}];
    });
    // clang-format on
}

- (void)fail:(NSString*)message {
    BoundaryGuard::run(__func__, [&] { [host fail:message]; });
}

@end
