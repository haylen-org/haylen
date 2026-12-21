// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `13b2a961a3db146df46be3c65c94c09df20d594e862e98a8ae4c98e4df381427`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AudioOutputProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AudioOutputProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual AudioPlaybackClient open(const AudioOutputClient::Request& request, AudioMixClient mix) = 0;
    [[nodiscard]] virtual std::uint32_t getRouteChannels() noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getRouteChanges() noexcept = 0;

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

    static uint32_t getRouteChangesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<AudioOutputProvider*>(self)->getRouteChanges(); });
    }

    [[nodiscard]] static const HaylenPlatformAudioOutputTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioOutputTable table{.open = &AudioOutputProvider::openEntry, .getRouteChannels = &AudioOutputProvider::getRouteChannelsEntry, .getRouteChanges = &AudioOutputProvider::getRouteChangesEntry};
        return table;
    }
};

} // namespace haylen::platform
