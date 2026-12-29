// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3118628b496a1beeff4142ed550f322708597c1e1ca40f55e8ea1cf0726f6b8b`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AudioStreamClient.hpp"
#include "haylen/platform/StreamsClient.hpp"
#include "haylen/platform/VideoStreamClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Streams`, whose object fills the table of the contract with the functions of the class.
class StreamsProvider {
  public:
    virtual ~StreamsProvider() = default;

    StreamsProvider(const StreamsProvider&) = delete;
    StreamsProvider& operator=(const StreamsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StreamsClient getClient() noexcept {
        return StreamsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StreamsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StreamsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StreamsClient getInner() const noexcept {
        return StreamsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual VideoStreamClient openVideo(const StreamsClient::VideoOptions& options) = 0;
    [[nodiscard]] virtual AudioStreamClient openAudio(const StreamsClient::AudioOptions& options) = 0;

  protected:
    StreamsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openVideoEntry(void* self, const HaylenPlatformStreamsVideoOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, StreamsClient::kName, "openVideo", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE, "haylen.platform.Streams.VideoOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<StreamsProvider*>(self)->getKnownChains(), StreamsClient::kName, "openVideo");
            *result = static_cast<StreamsProvider*>(self)->openVideo(StreamsClient::VideoOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult openAudioEntry(void* self, const HaylenPlatformStreamsAudioOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, StreamsClient::kName, "openAudio", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE, "haylen.platform.Streams.AudioOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<StreamsProvider*>(self)->getKnownChains(), StreamsClient::kName, "openAudio");
            *result = static_cast<StreamsProvider*>(self)->openAudio(StreamsClient::AudioOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformStreamsTable& getTable() noexcept {
        static constexpr HaylenPlatformStreamsTable table{.openVideo = &StreamsProvider::openVideoEntry, .openAudio = &StreamsProvider::openAudioEntry};
        return table;
    }
};

} // namespace haylen::platform
