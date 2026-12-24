#include "platform/BridgeService.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/Screens.hpp"
#include "platform/ContractBuffers.hpp"

namespace haylen::platform {

BridgeService::BridgeService() : calls([this](const std::shared_ptr<Pending>& pending) { giveUp(*pending); }), listeners([](const std::shared_ptr<Listener>& listener) { listener->connection.disconnect(); }) {}

void BridgeService::start(Bridge& channel, Screens& pluginScreens, core::LifetimesService& owners) {
    bridge = &channel;
    screens = &pluginScreens;
    lifetimes = &owners;
}

void BridgeService::stop() noexcept {
    calls.clear();
    listeners.clear();
    alive.end();
    bridge = nullptr;
    screens = nullptr;
    lifetimes = nullptr;
}

HaylenHandle BridgeService::call(const BridgeClient::Call& call, HaylenCallback answer) {
    // clang-format off
    return begin(false, answer, call.owner, [&](Bridge::Callback done) {
        const Bridge::Payload params{.json = parse(call.params, "The parameters of a call to a plugin"), .buffers = ContractBuffers::copy(call.buffers)};
        return bridge->call(call.method, params, std::move(done), readTimeout(call.timeout), alive.getLifetime());
    });
    // clang-format on
}

HaylenHandle BridgeService::openScreen(const BridgeClient::Screen& screen, HaylenCallback answer) {
    // clang-format off
    return begin(true, answer, screen.owner, [&](Bridge::Callback done) {
        Bridge::Payload params{.json = parse(screen.params, "The parameters of the screen of a plugin"), .buffers = ContractBuffers::copy(screen.buffers)};
        Screens::Options options{.state = parse(screen.state, "The state of the screen of a plugin"), .opaque = !screen.translucent, .timeout = readTimeout(screen.timeout)};
        return screens->open(std::string(screen.plugin), std::string(screen.screen), std::move(params), std::move(options), std::move(done), alive.getLifetime());
    });
    // clang-format on
}

void BridgeService::cancel(HaylenHandle call) {
    const std::string subject = std::format("The call {} to a plugin", call);
    if (calls.find(call) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, subject + " ended already.");
    }

    calls.remove(call, subject);
}

HaylenHandle BridgeService::listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) {
    const auto entry = std::make_shared<Listener>(core::ContractCallback(listener));
    const core::Lifetime lifetime = requireOwners().toLifetime(owner);
    if (event.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener to the events of a plugin needs the name of the event.");
    }

    // clang-format off
    entry->connection = bridge->on(std::string(event), [entry = std::weak_ptr<Listener>(entry)](const Bridge::Payload& payload) {
        // The listener may remove itself while it runs.
        if (const std::shared_ptr<Listener> hearing = entry.lock()) {
            const std::string json = payload.json.dump();
            const std::vector<HaylenBytes> buffers = ContractBuffers::toC(payload.buffers);
            const std::vector<varn_dataview*> views = ContractBuffers::toC(payload.views);
            hearing->callback.invoke(BridgeClient::Event::toC({.payload = json, .buffers = buffers, .views = views}).header);
        }
    }, alive.getLifetime());
    // clang-format on

    return listeners.add(entry, lifetime);
}

void BridgeService::removeListener(HaylenHandle listener) {
    listeners.remove(listener, std::format("The listener {} to the events of a plugin", listener));
}

core::Json BridgeService::parse(std::string_view text, std::string_view subject) {
    if (text.empty()) {
        return nullptr;
    }

    try {
        return core::Json::parse(text);
    } catch (const core::Json::exception& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, core::JsonValidator::describe(failure, text, subject));
    }
}

BridgeService::Timeout BridgeService::readTimeout(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The timeout of a call to a plugin is a positive number of seconds, or 0 for a call without one.");
    }

    if (seconds == 0.0) {
        return std::nullopt;
    }

    return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds));
}

std::string BridgeService::describe(const Bridge::Error& error) {
    return core::Json{{"message", error.message}, {"code", error.code}, {"data", error.data}}.dump();
}

void BridgeService::send(const core::ContractCallback& answer, const Bridge::Result& result) {
    const std::string value = result.ok ? result.value.json.dump() : describe(result.error);
    const std::vector<HaylenBytes> buffers = ContractBuffers::toC(result.value.buffers);
    const std::vector<varn_dataview*> views = ContractBuffers::toC(result.value.views);
    answer.invoke(BridgeClient::Answer::toC({.ok = result.ok, .value = value, .buffers = buffers, .views = views}).header);
}

// The answer comes in a later pump of the bridge or of the screens, never while the call starts, so the entry knows its number by then.
template <typename Start> HaylenHandle BridgeService::begin(bool screen, HaylenCallback answer, HaylenOwner owner, const Start& start) {
    const auto pending = std::make_shared<Pending>(Pending{.answer = core::ContractCallback(answer), .screen = screen});
    const core::Lifetime lifetime = requireOwners().toLifetime(owner);
    const HaylenHandle handle = calls.add(pending, lifetime);

    try {
        pending->number = start([this, handle](Bridge::Result result) { settle(handle, result); });
    } catch (const std::invalid_argument& failure) {
        pending->settled = true;
        calls.remove(handle, "The call to a plugin");
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    } catch (...) {
        pending->settled = true;
        calls.remove(handle, "The call to a plugin");
        throw;
    }

    return handle;
}

// The entry leaves before the plugin hears the answer, which may call again or end the owner.
void BridgeService::settle(HaylenHandle handle, const Bridge::Result& result) {
    const std::shared_ptr<Pending>* found = calls.find(handle);
    if (found == nullptr) {
        return;
    }

    const std::shared_ptr<Pending> pending = *found;
    pending->settled = true;
    calls.remove(handle, "The call to a plugin");
    if (pending->answer.isPresent()) {
        send(pending->answer, result);
    }
}

void BridgeService::giveUp(const Pending& pending) {
    if (pending.settled) {
        return;
    }

    if (pending.screen) {
        static_cast<void>(screens->cancel(pending.number));
        return;
    }

    static_cast<void>(bridge->cancel(pending.number));
}

core::LifetimesService& BridgeService::requireOwners() const {
    if (lifetimes == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The app stopped, so no plugin of it answers calls anymore.");
    }

    return *lifetimes;
}

} // namespace haylen::platform
