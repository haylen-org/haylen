#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/audio/SessionProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/platform/AudioSessionClient.hpp"
#include "haylen/platform/SystemAnswer.hpp"

namespace haylen::core {
class Engine;
} // namespace haylen::core

namespace haylen::audio {

// The provider of `haylen.audio.Session`, which the audio plugin owns: it combines the request of the app, which the session of `haylen.json` sets and which lasts while a voice that holds the session plays, with the requests of other owners, applies the session to `haylen.platform.AudioSession` where the platform has one, makes the mixer of the app yield and play its output as the speech of a call as the session asks, asks the system for the sound that an interruption took when a person wants to hear the app, and publishes `AudioSessionChanged` whenever the session changes.
class SessionService final : public SessionProvider {
  public:
    // Takes the request of the app and how the audio plugin ends an interruption, applies the session that holds no request before the output opens, and registers the event that it publishes.
    void start(core::Engine& engine, const core::Owners& kernelOwners, Audio& chosen, platform::AudioSessionClient value, std::function<void()> endOfInterruption);

    // Ends the requests of other owners, which the end of the engine ends with them, and drops the asks for the sound that wait for the system.
    void stop() noexcept;

    // Adds or ends the request of the app as a voice that holds the session starts or stops, in every frame. While an interruption lasts the request keeps its value, whatever the app does with its voices, since a session that let go of the sound then would end the interruption by itself and take the sound back from the app that has it.
    void update();

    // Applies the session to the system again, which the end of an interruption deactivated.
    void reapply();

    HaylenHandle addRequest(const SessionClient::Request& request, HaylenOwner owner) override;
    void removeRequest(HaylenHandle request) override;
    [[nodiscard]] Session::State getState() noexcept override;
    [[nodiscard]] Session::Yield getYield() noexcept override;
    void endInterruption(HaylenCallback answer) override;

  private:
    struct Entry {
        HaylenHandle handle = 0;
        Session::Request request;
        core::Connection owner;
    };

    // Combines the requests, and applies and publishes the session when it changed.
    void change();
    void apply();
    void publish();

    // Ends the interruption once the system gave the sound, and then answers every ask that waited for it.
    void receive(const platform::SystemAnswer& answer);

    std::optional<core::Owners> owners;
    Audio* audio = nullptr;
    MixerClient mixer;
    platform::AudioSessionClient system;
    core::EventsClient events;
    std::uint32_t changedType = 0;
    Session::Request appRequest;
    bool appHolding = false;
    std::vector<Entry> entries;

    // The requests that `change` combines, which keeps its storage between changes.
    std::vector<Session::Request> combined;
    HaylenHandle next = 1;

    // The asks for the sound that wait for the one answer of the system, which reaches only a service that still runs.
    std::vector<core::ContractCallback> asks;
    core::LifetimeSource lifetime;
    std::function<void()> finishInterruption;
    Session::State state{.active = false, .category = Session::Category::Ambient, .record = false, .voice = false, .mixWithOthers = true};
    Session::Yield yield = Session::Yield::None;
};

} // namespace haylen::audio
