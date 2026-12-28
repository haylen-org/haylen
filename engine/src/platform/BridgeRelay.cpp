#include "platform/BridgeRelay.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "varn/dataview/DataViewJson.h"

namespace haylen::platform {

BridgeRelay::App BridgeRelay::getApp(const core::Engine& engine) noexcept {
    return engine.isLaunched() ? App::Launched : App::Installed;
}

void BridgeRelay::attach(Bridge& value, App app) {
    const std::scoped_lock lock(mutex);
    bridge = &value;
    attached = app;

    std::vector<KeptEvents::Event> events;
    if (app == App::Installed) {
        events = unheard.take();
    }

    std::ranges::move(kept.take(), std::back_inserter(events));
    for (KeptEvents::Event& event : events) {
        bridge->emit(event.name, event.json, std::move(event.buffers), event.options);
    }
}

void BridgeRelay::detach(Bridge& value) {
    const std::scoped_lock lock(mutex);
    if (bridge != &value) {
        return;
    }

    bridge = nullptr;
    if (attached == App::Launched) {
        return;
    }

    for (Bridge::NativeEvent& event : value.takeUnheard()) {
        unheard.keep({.name = std::move(event.name), .json = event.payload.json.dump(), .buffers = std::move(event.payload.buffers), .views = std::move(event.payload.views), .options = event.options});
    }
}

void BridgeRelay::resolve(std::uint64_t id, bool ok, std::string_view resultJson, std::vector<std::vector<std::byte>> buffers) {
    const std::scoped_lock lock(mutex);
    if (bridge != nullptr) {
        bridge->resolve(id, ok, resultJson, std::move(buffers));
    }
}

void BridgeRelay::emit(std::string_view event, std::string_view payloadJson, std::vector<std::vector<std::byte>> buffers, const Bridge::EmitOptions& options) {
    const std::scoped_lock lock(mutex);
    if (bridge != nullptr) {
        bridge->emit(event, payloadJson, std::move(buffers), options);
    }
}

// A kept event holds its own references to the data views that its JSON names, since the library may let them go before the next app starts.
void BridgeRelay::emitOrKeep(KeptEvents::Event event) {
    const std::scoped_lock lock(mutex);
    if (bridge != nullptr) {
        bridge->emit(event.name, event.json, std::move(event.buffers), event.options);
        return;
    }

    const core::Json payload = core::Json::parse(event.json, nullptr, false);
    if (!payload.is_discarded()) {
        event.views = varn::dataview::DataViewJson::acquire(payload);
    }

    kept.keep(std::move(event));
}

std::uint64_t BridgeRelay::takeCallId() noexcept {
    return nextCallId.fetch_add(1);
}

std::string BridgeRelay::describeUnanswered(std::string_view method) {
    return std::format(R"(Nothing answers "{}" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right.)", method);
}

} // namespace haylen::platform
