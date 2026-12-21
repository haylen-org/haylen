#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/ScreenRequest.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform::web {

// The platform bridge of the web, which hands the calls of the app and the screens of plugins to the web modules of plugins through the page side of `Module.haylenRuntime.page`, and hears their answers, events and the ends of their screens through the bridge relay and the screen relay. The page keeps the handlers and every call it has not answered, so the bridge holds nothing of its own. Byte buffers cross as a table of an address and a size in wasm memory for each, which the reader of the table copies while the call runs.
class Bridge final {
  public:
    static constexpr int kRetain = 1;
    static constexpr int kBatched = 2;

    // The plugins with a web part, which are the ones whose context the page created.
    [[nodiscard]] static std::vector<std::string> getNativeParts();

    // The page acquires its own reference to every view while the dispatch runs, since the bridge holds the views until it returns.
    static void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);
    static void cancel(std::uint64_t id);

    // The page opens the screen before the call returns, one frame after the request, so a popup opens while the tap that asked for it still counts as an activation of the user.
    static void openScreen(const ScreenRequest& request);
    static void cancelScreen(std::uint64_t id);
    static void reportError(std::string_view report);

    // Hands an event of the engine that a web module listens to, with its fields as JSON, to the listeners of the page.
    static void deliver(std::string_view event, std::string_view payloadJson);

    // Answers of page handlers and events of the page. The flags of an event are the bits `kRetain` and `kBatched`, which `haylen-page.js` sets.
    static void resolve(double call, bool ok, const char* json, const std::uint32_t* buffers, int count);
    static void emit(const char* event, const char* json, const std::uint32_t* buffers, int count, int flags);

    // Ends of the screens of plugins: a screen that the page opened, and a screen that a redirect left before the page loaded again, with the state that the page kept for it.
    static void finishScreen(double id, bool ok, const char* json, const std::uint32_t* buffers, int count);
    static void restoreScreen(const char* plugin, const char* screen, const char* state, bool ok, const char* json, const std::uint32_t* buffers, int count);

    // Copies the buffers that a table of the page names, and writes the table of buffers that the page reads while a call into it runs.
    [[nodiscard]] static std::vector<std::vector<std::byte>> readBuffers(const std::uint32_t* table, int count);
    [[nodiscard]] static std::vector<std::uint32_t> describeBuffers(std::span<const std::vector<std::byte>> buffers);
};

} // namespace haylen::platform::web
