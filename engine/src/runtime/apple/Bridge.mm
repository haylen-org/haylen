#import "runtime/apple/Bridge.hpp"

#import "VarnDataView.h"

#include <memory>
#include <utility>

#include "haylen/core/JsonBytes.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/BridgeRelay.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

HaylenHandler Bridge::addHandler(NSString* method, HaylenHandler handler) {
    HaylenHandler kept = [handler copy];
    @synchronized(handlers) {
        handlers[method] = kept;
    }

    return kept;
}

void Bridge::removeHandler(NSString* method, HaylenHandler handler) {
    @synchronized(handlers) {
        if (handlers[method] == handler) {
            [handlers removeObjectForKey:method];
        }
    }
}

// The call is pending from here on, so a cancel that arrives before the handler runs keeps it from running, and the cancel block the handler returns is kept only while the call still waits. The blocks keep the bridge, since a handler may answer after the process let it go.
void Bridge::dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView>) {
    NSString* name = Strings::toNSString(method);
    NSNumber* key = @(call);
    HaylenHandler handler = nil;
    @synchronized(handlers) {
        handler = handlers[name];
        if (handler != nil) {
            calls[key] = NSNull.null;
        }
    }

    if (handler == nil) {
        fail(call, @{@"message" : [NSString stringWithFormat:@"No native handler is registered for \"%@\".", name], @"code" : @"noHandler"});
        return;
    }

    id parsed = decode(paramsJson, buffers);
    id params = parsed != nil ? parsed : @{};
    const std::shared_ptr<Bridge> bridge = shared_from_this();
    dispatch_async(dispatch_get_main_queue(), ^{
      @synchronized(bridge->handlers) {
          if (bridge->calls[key] == nil) {
              return;
          }
      }

      HaylenCancel cancel = handler(params, ^(BOOL ok, id _Nullable result) { BoundaryGuard::run("the reply of a native handler", [&] { bridge->answer(call, name, ok, result); }); });
      if (cancel == nil) {
          return;
      }

      @synchronized(bridge->handlers) {
          if (bridge->calls[key] != nil) {
              bridge->calls[key] = [cancel copy];
          }
      }
    });
}

void Bridge::cancel(std::uint64_t call) {
    id entry = nil;
    @synchronized(handlers) {
        entry = calls[@(call)];
        [calls removeObjectForKey:@(call)];
    }

    if (entry != nil && entry != NSNull.null) {
        HaylenCancel cancel = entry;
        dispatch_async(dispatch_get_main_queue(), cancel);
    }
}

std::uint64_t Bridge::addListener(NSString* event, HaylenListener listener) {
    const std::uint64_t id = Process::getCurrent().getNativeReplies().getNativeEvents().add(event.UTF8String);
    @synchronized(handlers) {
        listeners.emplace(id, Listener{.event = event.UTF8String, .block = [listener copy]});
    }

    return id;
}

void Bridge::removeListener(std::uint64_t listener) {
    @synchronized(handlers) {
        listeners.erase(listener);
    }

    Process::getCurrent().getNativeReplies().getNativeEvents().remove(listener);
}

// The listeners run in a later turn of the main queue, so no code of a plugin runs while the engine delivers the event.
void Bridge::deliver(std::string_view event, std::string_view payloadJson) {
    NSMutableArray<HaylenListener>* heard = [NSMutableArray array];
    @synchronized(handlers) {
        for (const auto& [id, listener] : listeners) {
            if (listener.event == event) {
                [heard addObject:listener.block];
            }
        }
    }

    if (heard.count == 0) {
        return;
    }

    id parsed = fromJson(payloadJson);
    NSDictionary<NSString*, id>* fields = [parsed isKindOfClass:NSDictionary.class] ? parsed : @{};
    dispatch_async(dispatch_get_main_queue(), ^{
      for (HaylenListener listener in heard) {
          listener(fields);
      }
    });
}

void Bridge::emit(NSString* event, id payload, const platform::Bridge::EmitOptions& options) {
    std::optional<Encoded> encoded = encode(payload);
    if (!encoded) {
        core::Log::error("The native event \"{}\" carried a payload that is not JSON and was dropped.", event.UTF8String);
        return;
    }

    Process::getCurrent().getNativeReplies().getBridgeRelay().emitOrKeep({.name = event.UTF8String, .json = std::move(encoded->json), .buffers = std::move(encoded->buffers), .views = std::move(encoded->views), .options = options});
}

std::optional<Bridge::Encoded> Bridge::encode(id value) {
    if (value == nil) {
        return Encoded{.json = "null", .buffers = {}, .views = {}};
    }

    Encoded encoded;
    id prepared = prepare(value, encoded);
    @try {
        NSData* data = [NSJSONSerialization dataWithJSONObject:prepared options:NSJSONWritingFragmentsAllowed error:nil];
        if (data == nil) {
            return std::nullopt;
        }

        encoded.json.assign(static_cast<const char*>(data.bytes), data.length);
        return encoded;
    } @catch (NSException*) {
        return std::nullopt;
    }
}

id Bridge::prepare(id value, Encoded& encoded) {
    if ([value isKindOfClass:NSData.class]) {
        NSData* data = value;
        const auto* bytes = static_cast<const std::byte*>(data.bytes);
        encoded.buffers.emplace_back(bytes, bytes + data.length);
        return @{@(core::JsonBytes::kKey) : @(encoded.buffers.size() - 1)};
    }

    if ([value isKindOfClass:VarnDataView.class]) {
        VarnDataView* view = value;
        encoded.views.push_back(varn::dataview::DataView::share(view.handle));
        return view.token;
    }

    if ([value isKindOfClass:NSDictionary.class]) {
        NSDictionary* source = value;
        NSMutableDictionary* object = [NSMutableDictionary dictionaryWithCapacity:source.count];
        for (id key in source) {
            object[key] = prepare(source[key], encoded);
        }

        return object;
    }

    if ([value isKindOfClass:NSArray.class]) {
        NSArray* source = value;
        NSMutableArray* array = [NSMutableArray arrayWithCapacity:source.count];
        for (id element in source) {
            [array addObject:prepare(element, encoded)];
        }

        return array;
    }

    return value;
}

// A reference is an object whose only key is $bytes with an integer, never a boolean or a fraction. A token reaches its view while the sender keeps the view alive, which the bridge guarantees for the parameters of a dispatch and of a screen.
id Bridge::restore(id value, NSArray<NSData*>* buffers) {
    if ([value isKindOfClass:NSArray.class]) {
        NSMutableArray* array = [NSMutableArray arrayWithCapacity:[value count]];
        for (id element in value) {
            [array addObject:restore(element, buffers)];
        }

        return array;
    }

    if (![value isKindOfClass:NSDictionary.class]) {
        return value;
    }

    if ([VarnDataView isToken:value]) {
        VarnDataView* view = [VarnDataView viewWithToken:value];
        if (view == nil) {
            core::Log::error("A data view of the parameters was gone before native code received it.");
            return NSNull.null;
        }

        return view;
    }

    NSDictionary* source = value;
    id index = source.count == 1 ? source[@(core::JsonBytes::kKey)] : nil;
    if (index != nil && CFGetTypeID((__bridge CFTypeRef)index) == CFNumberGetTypeID() && !CFNumberIsFloatType((__bridge CFNumberRef)index) && [index longLongValue] >= 0 && [index unsignedLongLongValue] < buffers.count) {
        return buffers[[index unsignedIntegerValue]];
    }

    NSMutableDictionary* object = [NSMutableDictionary dictionaryWithCapacity:source.count];
    for (id key in source) {
        object[key] = restore(source[key], buffers);
    }

    return object;
}

id Bridge::fromJson(std::string_view text) {
    NSData* data = [NSData dataWithBytes:text.data() length:text.size()];
    return [NSJSONSerialization JSONObjectWithData:data options:NSJSONReadingFragmentsAllowed error:nil];
}

id Bridge::decode(std::string_view json, std::span<const std::vector<std::byte>> buffers) {
    id parsed = fromJson(json);
    if (parsed == nil) {
        return nil;
    }

    NSMutableArray<NSData*>* datas = [NSMutableArray arrayWithCapacity:buffers.size()];
    for (const std::vector<std::byte>& buffer : buffers) {
        [datas addObject:[NSData dataWithBytes:buffer.data() length:buffer.size()]];
    }

    return restore(parsed, datas);
}

// A failure whose code or data JSON cannot hold fails with its message alone.
void Bridge::fail(std::uint64_t call, NSDictionary* failure) {
    const std::optional<Encoded> encoded = encode(failure);
    Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(call, false, encoded ? encoded->json : encode(@{@"message" : failure[@"message"]})->json);
}

// A call answers once, and not after it was cancelled. Failures reach the bridge as an object with a message and the code and data of the handler, and a success value that JSON cannot hold fails the call instead of answering with garbage.
void Bridge::answer(std::uint64_t call, NSString* method, BOOL ok, id result) {
    @synchronized(handlers) {
        if (calls[@(call)] == nil) {
            return;
        }

        [calls removeObjectForKey:@(call)];
    }

    if (!ok) {
        if ([result isKindOfClass:NSString.class]) {
            fail(call, @{@"message" : result});
            return;
        }

        NSMutableDictionary* failure = [result isKindOfClass:NSDictionary.class] ? [result mutableCopy] : [NSMutableDictionary dictionary];
        if (![failure[@"message"] isKindOfClass:NSString.class]) {
            failure[@"message"] = [NSString stringWithFormat:@"The native handler for \"%@\" failed.", method];
        }

        fail(call, failure);
        return;
    }

    std::optional<Encoded> encoded = encode(result);
    if (!encoded) {
        fail(call, @{@"message" : [NSString stringWithFormat:@"The native handler for \"%@\" returned a value that is not JSON.", method]});
        return;
    }

    Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(call, true, encoded->json, std::move(encoded->buffers));
}

} // namespace haylen::platform::apple
