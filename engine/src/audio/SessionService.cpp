#include "audio/SessionService.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypesClient.hpp"

namespace haylen::audio {

void SessionService::start(core::Engine& engine, core::LifetimesService& owners, Audio& chosen, platform::AudioSessionClient value) {
    lifetimes = &owners;
    audio = &chosen;
    system = value;
    appRequest = engine.getConfig().audioSession;
    mixer = MixerClient(engine.findObject(core::Names::intern(MixerClient::kName)));
    events = core::EventsClient(engine.findObject(core::Names::intern(core::EventsClient::kName)));
    changedType = SessionClient::AudioSessionChanged::addType(core::TypesClient(engine.findObject(core::Names::intern(core::TypesClient::kName))));
    apply();
}

void SessionService::stop() noexcept {
    for (Entry& entry : entries) {
        entry.owner.disconnect();
    }

    entries.clear();
    appHolding = false;
    audio = nullptr;
}

void SessionService::update() {
    const bool holding = mixer.isPresent() && mixer.isHoldingSession();
    if (holding != appHolding) {
        appHolding = holding;
        change();
    }
}

void SessionService::reapply() {
    apply();
}

HaylenHandle SessionService::addRequest(const SessionClient::Request& request, HaylenOwner owner) {
    try {
        Session::require(request);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const HaylenHandle handle = next++;
    Entry& entry = entries.emplace_back(Entry{.handle = handle, .request = request, .owner = {}});
    if (owner != 0) {
        // clang-format off
        entry.owner = lifetime.onEnd([this, handle] {
            std::erase_if(entries, [handle](const Entry& found) { return found.handle == handle; });
            change();
        });
        // clang-format on
    }

    change();
    return handle;
}

void SessionService::removeRequest(HaylenHandle request) {
    const auto found = std::ranges::find(entries, request, &Entry::handle);
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The request {} of the audio session was removed or never added.", request));
    }

    found->owner.disconnect();
    entries.erase(found);
    change();
}

Session::State SessionService::getState() noexcept {
    return state;
}

Session::Yield SessionService::getYield() noexcept {
    return yield;
}

// The request of the app counts only while a voice that holds the session plays, so an app that plays nothing lets the sound of other apps play.
void SessionService::change() {
    combined.clear();
    if (appHolding) {
        combined.push_back(appRequest);
    }

    for (const Entry& entry : entries) {
        combined.push_back(entry.request);
    }

    const Session::State combinedState = Session::combine(combined);
    const Session::Yield combinedYield = Session::combineYield(combined);
    const bool moved = !Session::isSame(combinedState, state);
    if (!moved && combinedYield == yield) {
        return;
    }

    state = combinedState;
    yield = combinedYield;
    if (moved) {
        apply();
    }

    if (audio != nullptr) {
        Mixer& target = audio->getMixer();
        target.setYield(yield);
        target.setVoiceOutput(state.voice);
    }

    publish();
}

// A system that refuses the session leaves the app with the session it had, which the log says once for each change.
void SessionService::apply() {
    if (!system.isPresent()) {
        return;
    }

    try {
        system.apply(state);
    } catch (const std::exception& failure) {
        core::Log::warning("The system did not take the audio session that the app asks for, so the sound of the app shares the speakers as it did before. {}", core::ExceptionText::describe(failure));
    }
}

void SessionService::publish() {
    if (!events.isPresent()) {
        return;
    }

    const std::string_view category = core::EnumNames<Session::Category>::name(state.category);
    const std::string_view yieldName = core::EnumNames<Session::Yield>::name(yield);
    static_cast<void>(SessionClient::AudioSessionChanged::emit(events, changedType, {.active = state.active, .category = category, .record = state.record, .voice = state.voice, .mixWithOthers = state.mixWithOthers, .yield = yieldName}, ""));
}

} // namespace haylen::audio
