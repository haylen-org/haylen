// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6bbda992e3780111dd65d463062882e69eb8c0fe705cfd3a6ff004980aa1a565`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioOutputClient.hpp"
#include "haylen/platform/AudioPlaybackClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AudioOutput`, whose object fills the table of the contract with the functions of the class.
class AudioOutputProvider {
  public:
    virtual ~AudioOutputProvider() = default;

    AudioOutputProvider(const AudioOutputProvider&) = delete;
    AudioOutputProvider& operator=(const AudioOutputProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AudioOutputClient getClient() noexcept {
        return AudioOutputClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual AudioPlaybackClient open(const AudioOutputClient::Request& request, AudioMixClient mix) = 0;
    [[nodiscard]] virtual std::uint32_t getRouteChannels() noexcept = 0;

  protected:
    AudioOutputProvider() = default;

  private:
    static HaylenResult openEntry(void* self, const HaylenPlatformAudioOutputRequest* request, HaylenObject mix, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, AudioOutputClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_AUDIO_OUTPUT_REQUEST_TYPE, "haylen.platform.AudioOutput.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<AudioOutputProvider*>(self)->getKnownChains(), AudioOutputClient::kName, "open");
            *result = static_cast<AudioOutputProvider*>(self)->open(AudioOutputClient::Request::fromC(*request), AudioMixClient(mix)).getObject();
        });
        // clang-format on
    }

    static uint32_t getRouteChannelsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<AudioOutputProvider*>(self)->getRouteChannels(); });
    }

    [[nodiscard]] static const HaylenPlatformAudioOutputTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioOutputTable table{.open = &AudioOutputProvider::openEntry, .getRouteChannels = &AudioOutputProvider::getRouteChannelsEntry};
        return table;
    }
};

} // namespace haylen::platform
