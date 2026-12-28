// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fa71ede2324123843640e5fffd5b183e0a426256b534a9e1e077f63f0c53b391`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/platform/AudioStreamClient.hpp"
#include "haylen/platform/VideoStreamClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Streams`, which calls the table of its provider. The video and audio streams of plugins, such as the frames of a camera or the samples of a microphone, which the app draws and plays by the id of the plugin and the name of the stream. A stream lives as long as the process, so it outlives the apps that restart under it. The plugin of the runtime provides it.
class StreamsClient final {
  public:
    // The pixel formats of video streams, four bytes per pixel.
    enum class PixelFormat : std::uint32_t {
        Rgba8,
        Bgra8,
    };

    // The sample formats of audio streams.
    enum class SampleFormat : std::uint32_t {
        Float32,
        Int16,
    };

    // The video stream to open.
    struct VideoOptions {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Streams.VideoOptions";

        std::string_view plugin{};
        std::string_view name{};
        StreamsClient::PixelFormat format{};
        std::uint32_t width{};
        std::uint32_t height{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformStreamsVideoOptions toC(const VideoOptions& value) noexcept {
            HaylenPlatformStreamsVideoOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.format = static_cast<std::uint32_t>(value.format);
            result.width = value.width;
            result.height = value.height;
            return result;
        }
        [[nodiscard]] static VideoOptions fromC(const HaylenPlatformStreamsVideoOptions& value) noexcept {
            VideoOptions result;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.format = static_cast<StreamsClient::PixelFormat>(value.format);
            result.width = value.width;
            result.height = value.height;
            result.next = value.header.next;
            return result;
        }
    };

    // The audio stream to open.
    struct AudioOptions {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Streams.AudioOptions";

        std::string_view plugin{};
        std::string_view name{};
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        StreamsClient::SampleFormat format{};
        std::uint32_t capacity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformStreamsAudioOptions toC(const AudioOptions& value) noexcept {
            HaylenPlatformStreamsAudioOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.format = static_cast<std::uint32_t>(value.format);
            result.capacity = value.capacity;
            return result;
        }
        [[nodiscard]] static AudioOptions fromC(const HaylenPlatformStreamsAudioOptions& value) noexcept {
            AudioOptions result;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.format = static_cast<StreamsClient::SampleFormat>(value.format);
            result.capacity = value.capacity;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Streams";

    StreamsClient() = default;
    explicit StreamsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformStreamsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] VideoStreamClient openVideo(const StreamsClient::VideoOptions& options) const {
        const HaylenPlatformStreamsVideoOptions optionsValue = StreamsClient::VideoOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openVideo(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openVideo");
        failure.requireWhole<VideoStreamClient>(result, kName, "openVideo");
        return VideoStreamClient(result);
    }

    [[nodiscard]] AudioStreamClient openAudio(const StreamsClient::AudioOptions& options) const {
        const HaylenPlatformStreamsAudioOptions optionsValue = StreamsClient::AudioOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openAudio(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openAudio");
        failure.requireWhole<AudioStreamClient>(result, kName, "openAudio");
        return AudioStreamClient(result);
    }

  private:
    const HaylenPlatformStreamsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::StreamsClient::PixelFormat> : EnumTable<haylen::platform::StreamsClient::PixelFormat> {
    static constexpr std::array<Entry, 2> kNames{{{"rgba8", Value::Rgba8}, {"bgra8", Value::Bgra8}}};
};

template <> struct EnumNames<haylen::platform::StreamsClient::SampleFormat> : EnumTable<haylen::platform::StreamsClient::SampleFormat> {
    static constexpr std::array<Entry, 2> kNames{{{"float32", Value::Float32}, {"int16", Value::Int16}}};
};

} // namespace haylen::core
