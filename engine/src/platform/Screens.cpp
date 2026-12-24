#include "haylen/platform/Screens.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/JsonBytes.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreenOpenersClient.hpp"
#include "platform/ContractBuffers.hpp"
#include "platform/ScreenRelay.hpp"

namespace haylen::platform {

Screens::Screens(ScreensClient platform, const core::Engine& owner, ScreenRelay& screenRelay, Bridge& channel, std::function<core::Engine::AppState()> state) : platformScreens(platform), engine(owner), relay(screenRelay), bridge(channel), appState(std::move(state)) {}

Screens::~Screens() {
    if (requested) {
        relay.forget(requested->id);
    }
}

std::uint64_t Screens::open(std::string plugin, std::string screen, Bridge::Payload params, Options options, Callback callback, core::Lifetime owner) {
    if (plugin.empty() || screen.empty()) {
        throw std::invalid_argument("A screen needs the id of its plugin and its name.");
    }

    core::JsonBytes::validate(params.json, params.buffers.size());

    if (options.timeout && options.timeout->count() <= 0) {
        throw std::invalid_argument("The timeout of a screen is a positive duration.");
    }

    callback = owner.guard(std::move(callback));

    // A screen that cannot open fails at the next pump, like every other answer.
    const std::uint64_t id = relay.takeId();
    if (relay.getShowing() || waiting) {
        failed.emplace_back(std::move(callback), core::Failure{.code = "busy", .message = std::format("The screen \"{}\" of \"{}\" cannot open while another screen shows or waits to show.", screen, plugin)});
        return id;
    }

    const core::Engine::AppState state = appState();
    if (state == core::Engine::AppState::Background) {
        failed.emplace_back(std::move(callback), backgroundFailure(plugin, screen));
        return id;
    }

    Pending entry{.callback = std::move(callback), .plugin = plugin, .screen = screen};
    if (options.timeout) {
        entry.deadline = std::chrono::steady_clock::now() + *options.timeout;
    }

    pending.emplace(id, std::move(entry));
    ScreenRequest request{.id = id, .plugin = std::move(plugin), .screen = std::move(screen), .params = std::move(params), .state = std::move(options.state), .opaque = options.opaque};

    // An app that is inactive in the foreground, such as in the answer of a dialog before its window has the focus again, opens the screen once it is active.
    if (state == core::Engine::AppState::Inactive) {
        waiting = std::move(request);
        return id;
    }

    show(std::move(request));
    return id;
}

core::Failure Screens::backgroundFailure(const std::string& plugin, const std::string& screen) {
    return {.code = "notActive", .message = std::format("The screen \"{}\" of \"{}\" cannot open while the app is in the background.", screen, plugin)};
}

void Screens::show(ScreenRequest request) {
    relay.show({.id = request.id, .plugin = request.plugin, .name = request.screen, .state = request.state, .opaque = request.opaque});
    requested = std::move(request);
}

// The app becomes active between frames or when native UI stops covering it, and the screen then shows from the next frame on, once the cover took hold.
void Screens::openWaiting() {
    if (!waiting) {
        return;
    }

    const core::Engine::AppState state = appState();
    if (state == core::Engine::AppState::Inactive) {
        return;
    }

    ScreenRequest request = std::move(*waiting);
    waiting.reset();

    if (state == core::Engine::AppState::Active) {
        show(std::move(request));
        return;
    }

    const auto found = pending.find(request.id);
    failed.emplace_back(std::move(found->second.callback), backgroundFailure(request.plugin, request.screen));
    pending.erase(found);
}

// The openers that the engine parts of plugins add open the screens they added, and the platform opens every other screen. A screen whose opener fails ends with that failure, so it never leaves the app covered.
void Screens::present() {
    if (!requested) {
        return;
    }

    const ScreenRequest request = std::move(*requested);
    requested.reset();

    const std::string params = request.params.json.dump();
    const std::string state = request.state.dump();
    const std::vector<HaylenBytes> buffers = ContractBuffers::toC(request.params.buffers);
    const std::vector<varn_dataview*> views = ContractBuffers::toC(request.params.views);
    const ScreensClient::Request opened{.id = request.id, .plugin = request.plugin, .screen = request.screen, .params = params, .buffers = buffers, .views = views, .state = state, .opaque = request.opaque};
    const ScreenOpenerClient opener = engine.findClient<ScreenOpenersClient>().find(request.plugin, request.screen);
    try {
        if (opener.isPresent()) {
            opener.open(opened);
            return;
        }

        if (platformScreens.isPresent()) {
            platformScreens.open(opened);
            return;
        }
    } catch (const std::exception& error) {
        relay.finish(request.id, false, core::Json{{"message", std::format("The screen \"{}\" of \"{}\" did not open. {}", request.screen, request.plugin, core::ExceptionText::describe(error))}, {"code", "exception"}}.dump(-1, ' ', false, core::Json::error_handler_t::replace));
        return;
    }

    relay.finish(request.id, false, core::Json{{"message", std::format("No native screen is registered for \"{}.{}\".", request.plugin, request.screen)}, {"code", "noHandler"}}.dump());
}

bool Screens::cancel(std::uint64_t id) {
    const auto found = pending.find(id);
    if (found == pending.end()) {
        return false;
    }

    Pending entry = std::move(found->second);
    pending.erase(found);

    giveUp(id, entry);
    failed.emplace_back(std::move(entry.callback), core::Failure{.code = "cancelled", .message = std::format("The screen \"{}\" of \"{}\" was cancelled.", entry.screen, entry.plugin)});
    return true;
}

// A screen that waits or that the platform never received ends at once, while one that shows keeps the app covered until the platform reports it gone.
void Screens::giveUp(std::uint64_t id, const Pending& entry) {
    if (waiting && waiting->id == id) {
        waiting.reset();
        return;
    }

    if (requested && requested->id == id) {
        requested.reset();
        relay.forget(id);
        return;
    }

    relay.abandon(id);

    const ScreenOpenerClient opener = engine.findClient<ScreenOpenersClient>().find(entry.plugin, entry.screen);
    if (opener.isPresent()) {
        opener.cancel(id);
        return;
    }

    if (platformScreens.isPresent()) {
        platformScreens.cancel(id);
    }
}

bool Screens::isShowing() const {
    return relay.getShowing().has_value();
}

bool Screens::pump() {
    std::vector<ScreenRelay::Ending> endings = relay.take();
    const bool delivered = !endings.empty() || !failed.empty();
    for (ScreenRelay::Ending& ending : endings) {
        const auto found = pending.find(ending.screen.id);
        if (found != pending.end()) {
            Callback callback = std::move(found->second.callback);
            pending.erase(found);

            if (callback) {
                callback(std::move(ending.result));
            }

            continue;
        }

        if (ending.screen.abandoned) {
            continue;
        }

        // The call of the screen is gone with the app that opened it, so the end waits for the first listener of the next app, with the state that app gave.
        const ScreenRelay::Screen& screen = ending.screen;
        core::Json payload{{"screen", screen.name}, {"state", screen.state}};
        // The result keeps its data views alive until the bridge took references of its own.
        Bridge::Payload value;
        if (ending.result.isOk()) {
            value = std::move(ending.result).getValue();
            payload["result"] = std::move(value.json);
        } else {
            const core::Failure& failure = ending.result.getFailure();
            payload["error"] = {{"message", failure.message}, {"code", failure.code}, {"data", failure.data}};
        }

        bridge.emit(screen.plugin + ".screenRestored", payload.dump(), std::move(value.buffers), {.retain = true});
    }

    openWaiting();

    for (auto& [callback, result] : std::exchange(failed, {})) {
        if (callback) {
            callback(std::move(result));
        }
    }

    return expire() || delivered;
}

std::size_t Screens::getPendingCount() const noexcept {
    return pending.size() + failed.size();
}

bool Screens::expire() {
    const auto now = std::chrono::steady_clock::now();
    std::vector<std::uint64_t> overdue;
    for (const auto& [id, entry] : pending) {
        if (entry.deadline && *entry.deadline <= now) {
            overdue.push_back(id);
        }
    }

    for (const std::uint64_t id : overdue) {
        const auto found = pending.find(id);
        if (found == pending.end()) {
            continue;
        }

        Pending entry = std::move(found->second);
        pending.erase(found);
        giveUp(id, entry);

        if (entry.callback) {
            entry.callback(core::Failure{.code = "timeout", .message = std::format("The screen \"{}\" of \"{}\" timed out.", entry.screen, entry.plugin)});
        }
    }

    return !overdue.empty();
}

} // namespace haylen::platform
