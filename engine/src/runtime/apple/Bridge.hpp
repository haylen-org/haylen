#pragma once

#import "haylen/platform/apple/HaylenHandler.h"
#import "haylen/platform/apple/HaylenListener.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/Bridge.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform::apple {

// Native side of the platform bridge on Apple platforms, which the runtime keeps for the process: the handlers that the contexts of plugins add, the calls that wait for their answers and the JSON that crosses between them and the engine, with NSData for every byte buffer and VarnDataView for every data view in both directions.
class Bridge final : public std::enable_shared_from_this<Bridge> {
  public:
    // Returns the copy of the handler that the bridge keeps, which names it to `removeHandler`. A later handler of the method replaces it.
    HaylenHandler addHandler(NSString* method, HaylenHandler handler);

    // Removes the handler of the method while it is the one that `addHandler` kept, so a later handler of the method stays.
    void removeHandler(NSString* method, HaylenHandler handler);

    // Runs the handler of a call on the main queue with its parameters, in which NSData values stand for the buffers, or fails the call when no handler is added. The parameters reach the handler with a VarnDataView of their own for every view, which the decode takes by its token while the bridge still holds the views.
    void dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);

    // Runs the cancel block that the handler of a pending call returned, and drops the answer that may still come.
    void cancel(std::uint64_t call);

    // Adds a listener of the event of the engine that scripts hear by the name to the native events of the process, and returns the id that `removeListener` takes.
    std::uint64_t addListener(NSString* event, HaylenListener listener);
    void removeListener(std::uint64_t listener);

    // Runs the listeners of the event on the main queue with its fields, in the order they were added.
    void deliver(std::string_view event, std::string_view payloadJson);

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
    void answer(std::uint64_t call, NSString* method, BOOL ok, id result);

    struct Listener {
        std::string event;
        HaylenListener block;
    };

    // The handlers by the whole name of their method, whose lock also guards the calls and the listeners, since the contexts add handlers and listeners and the handlers answer from any thread.
    NSMutableDictionary<NSString*, HaylenHandler>* handlers = [NSMutableDictionary dictionary];

    // The calls that wait for their answer, each with the cancel block its handler returned or NSNull.
    NSMutableDictionary<NSNumber*, id>* calls = [NSMutableDictionary dictionary];

    // The listeners by the ids that the native events of the process gave them, which grow in the order they were added.
    std::map<std::uint64_t, Listener> listeners;
};

} // namespace haylen::platform::apple
