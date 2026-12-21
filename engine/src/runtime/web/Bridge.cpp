#include "runtime/web/Bridge.hpp"

#include <emscripten/emscripten.h>

#include <cstdint>
#include <cstdlib>
#include <string>

#include "haylen/core/Json.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/ScreenRelay.hpp"
#include "runtime/Process.hpp"

// clang-format off
EM_JS(void, haylen_js_dispatch, (double call, const char* method, const char* params, const uint32_t* buffers, int count), {
    Module.haylenRuntime.page.dispatch(call, UTF8ToString(method), UTF8ToString(params), HaylenEngineCalls.readBuffers(buffers, count));
});

EM_JS(void, haylen_js_cancel, (double call), {
    Module.haylenRuntime.page.cancel(call);
});

EM_JS(void, haylen_js_open_screen, (double id, const char* plugin, const char* screen, const char* params, const uint32_t* buffers, int count, const char* state), {
    Module.haylenRuntime.page.openScreen(id, UTF8ToString(plugin), UTF8ToString(screen), UTF8ToString(params), HaylenEngineCalls.readBuffers(buffers, count), UTF8ToString(state));
});

EM_JS(void, haylen_js_cancel_screen, (double id), {
    Module.haylenRuntime.page.cancelScreen(id);
});

EM_JS(void, haylen_js_error, (const char* json), {
    Module.haylenRuntime.page.reportError(JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_deliver, (const char* event, const char* payload), {
    Module.haylenRuntime.page.deliver(UTF8ToString(event), UTF8ToString(payload));
});

EM_JS(char*, haylen_js_native_plugins, (), {
    return stringToNewUTF8(JSON.stringify(Module.haylenRuntime.page.nativePlugins()));
});
// clang-format on

namespace haylen::platform::web {

std::vector<std::string> Bridge::getNativeParts() {
    char* json = haylen_js_native_plugins();
    const core::Json ids = core::Json::parse(json);
    std::free(json);
    return ids.get<std::vector<std::string>>();
}

void Bridge::dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView>) {
    const std::vector<std::uint32_t> table = describeBuffers(buffers);
    haylen_js_dispatch(static_cast<double>(id), std::string(method).c_str(), std::string(paramsJson).c_str(), table.data(), static_cast<int>(buffers.size()));
}

void Bridge::cancel(std::uint64_t id) {
    haylen_js_cancel(static_cast<double>(id));
}

void Bridge::openScreen(const ScreenRequest& request) {
    const std::vector<std::uint32_t> table = describeBuffers(request.params.buffers);
    haylen_js_open_screen(static_cast<double>(request.id), request.plugin.c_str(), request.screen.c_str(), request.params.json.dump().c_str(), table.data(), static_cast<int>(request.params.buffers.size()), request.state.dump().c_str());
}

void Bridge::cancelScreen(std::uint64_t id) {
    haylen_js_cancel_screen(static_cast<double>(id));
}

void Bridge::reportError(std::string_view report) {
    haylen_js_error(std::string(report).c_str());
}

void Bridge::deliver(std::string_view event, std::string_view payloadJson) {
    haylen_js_deliver(std::string(event).c_str(), std::string(payloadJson).c_str());
}

std::vector<std::vector<std::byte>> Bridge::readBuffers(const std::uint32_t* table, int count) {
    std::vector<std::vector<std::byte>> buffers;
    buffers.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) {
        const auto* bytes = reinterpret_cast<const std::byte*>(static_cast<std::uintptr_t>(table[index * 2]));
        buffers.emplace_back(bytes, bytes + table[index * 2 + 1]);
    }

    return buffers;
}

void Bridge::resolve(double call, bool ok, const char* json, const std::uint32_t* buffers, int count) {
    Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(static_cast<std::uint64_t>(call), ok, json, readBuffers(buffers, count));
}

void Bridge::emit(const char* event, const char* json, const std::uint32_t* buffers, int count, int flags) {
    const platform::Bridge::EmitOptions options{.retain = (flags & kRetain) != 0, .batched = (flags & kBatched) != 0};
    Process::getCurrent().getNativeReplies().getBridgeRelay().emitOrKeep({.name = event, .json = json, .buffers = readBuffers(buffers, count), .options = options});
}

void Bridge::finishScreen(double id, bool ok, const char* json, const std::uint32_t* buffers, int count) {
    Process::getCurrent().getNativeReplies().getScreenRelay().finish(static_cast<std::uint64_t>(id), ok, json, readBuffers(buffers, count));
}

void Bridge::restoreScreen(const char* plugin, const char* screen, const char* state, bool ok, const char* json, const std::uint32_t* buffers, int count) {
    Process::getCurrent().getNativeReplies().getScreenRelay().restore(plugin, screen, state, ok, json, readBuffers(buffers, count));
}

std::vector<std::uint32_t> Bridge::describeBuffers(std::span<const std::vector<std::byte>> buffers) {
    std::vector<std::uint32_t> table;
    table.reserve(buffers.size() * 2);
    for (const std::vector<std::byte>& buffer : buffers) {
        table.push_back(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buffer.data())));
        table.push_back(static_cast<std::uint32_t>(buffer.size()));
    }

    return table;
}

} // namespace haylen::platform::web
