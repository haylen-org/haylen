#pragma once

#import "haylen/platform/apple/HaylenHandler.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/Bridge.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform::apple {

// Native side of the platform bridge on Apple platforms: the handlers of the plugins and the JSON that crosses between them and the engine, with NSData for every byte buffer and VarnDataView for every data view in both directions. Handlers may be registered at any time, even before the app starts.
class Bridge final {
  public:
    // Returns the copy of the handler that the bridge keeps, which names it to `removeHandler`.
    static HaylenHandler setHandler(NSString* method, HaylenHandler handler);
    static void removeHandler(NSString* method);

    // Removes the handler of the method while it is the one that `setHandler` kept, so a later handler of the method stays.
    static void removeHandler(NSString* method, HaylenHandler handler);
    static void clearHandlers();

    // Runs the handler of a call on the main queue with its parameters, in which NSData values stand for the buffers, or fails the call when no handler is registered.
    static void dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers);

    // Runs the cancel block that the handler of a pending call returned, and drops the answer that may still come.
    static void cancel(std::uint64_t call);

    // Sends a native event to the engine through `BridgeRelay::emitOrKeep` of the process, where NSData values anywhere inside the payload cross as byte buffers, and drops a payload that JSON cannot hold. Events sent while no app runs, such as while the app launches or restarts, wait for the next app.
    static void emit(NSString* event, id payload, const platform::Bridge::EmitOptions& options);

    [[nodiscard]] static id fromJson(std::string_view text);

    // JSON text with the byte buffers it refers to and the data views that its tokens name, which it keeps alive until the bridge took its own references.
    struct Encoded {
        std::string json;
        std::vector<std::vector<std::byte>> buffers;
        std::vector<varn::dataview::DataView> views;
    };

    // Returns the JSON of a value with its `NSData` values as buffers and its `VarnDataView` values as tokens, or nothing when JSON cannot hold the value, which `NSJSONSerialization` reports with an exception.
    [[nodiscard]] static std::optional<Encoded> encode(id value);

    // Parses JSON text into Foundation values with an `NSData` for every buffer it refers to and a `VarnDataView` for every live view that a token names, or returns `nil` for text that is not JSON.
    [[nodiscard]] static id decode(std::string_view json, std::span<const std::vector<std::byte>> buffers);

  private:
    // Replaces every NSData with a reference to a buffer and every VarnDataView with its token, and every reference and token with its object on the way back.
    [[nodiscard]] static id prepare(id value, Encoded& encoded);
    [[nodiscard]] static id restore(id value, NSArray<NSData*>* buffers);

    static void fail(std::uint64_t call, NSDictionary* failure);
    static void answer(std::uint64_t call, NSString* method, BOOL ok, id result);

    // Native code registers its handlers before the process starts, from the main function of the app before it calls `haylen_main`, so the handlers live as long as the program.
    static NSMutableDictionary<NSString*, HaylenHandler>* const handlers;

    // The calls that wait for their answer, each with the cancel block its handler returned or NSNull.
    static NSMutableDictionary<NSNumber*, id>* const calls;
};

} // namespace haylen::platform::apple
