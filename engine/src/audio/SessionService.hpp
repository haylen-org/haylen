#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/audio/SessionProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::core {
class Engine;
} // namespace haylen::core

namespace haylen::audio {

// The provider of `haylen.audio.Session`, which the audio plugin owns: it combines the request of the app, which the session of `haylen.json` sets and which lasts while a voice that holds the session plays, with the requests of other owners, applies the session to `haylen.platform.AudioSession` where the platform has one, makes the mixer of the app yield and play its output as the speech of a call as the session asks, and publishes `AudioSessionChanged` whenever the session changes.
class SessionService final : public SessionProvider {
  public:
    // Takes the request of the app, applies the session that holds no request before the output opens, and registers the event that it publishes.
    void start(core::Engine& engine, const core::Owners& kernelOwners, Audio& chosen, platform::AudioSessionClient value);

    // Ends the requests of other owners, which the end of the engine ends with them.
    void stop() noexcept;

    // Adds or ends the request of the app as a voice that holds the session starts or stops, in every frame.
    void update();

    // Applies the session to the system again, which the end of an interruption deactivated.
    void reapply();

    HaylenHandle addRequest(const SessionClient::Request& request, HaylenOwner owner) override;
    void removeRequest(HaylenHandle request) override;
    [[nodiscard]] Session::State getState() noexcept override;
    [[nodiscard]] Session::Yield getYield() noexcept override;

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
    Session::State state{.active = false, .category = Session::Category::Ambient, .record = false, .voice = false, .mixWithOthers = true};
    Session::Yield yield = Session::Yield::None;
};

} // namespace haylen::audio
