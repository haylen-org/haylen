// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b38467661af5b28226e6bae8c86fd133d24d87dd0f5123d61972a09b3e8d12aa`.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.VideoDecoder`, which calls the table of its provider. A decoder of one video file, which the video of the engine reads. Most decoders decode ahead of the playback on a worker of the task pool, one call at a time, and the video presents each frame at its time on its own clock. A decoder with a clock of its own, such as the video element of a browser, plays by itself on the frame thread instead: the video tells it to play and to pause, follows its time and shows the newest frame it decoded. Such a decoder may learn its size and its length after it opens, and answers a width of 0 until it knows them, while its reads of frames report its errors. The one who receives a decoder lets it go once with `release`, and no call reaches it after that.
class VideoDecoderClient final {
  public:
    // What a read of a frame found.
    enum class Read : std::uint32_t {
        Frame,
        Waiting,
        End,
    };

    // What the decoder knows of its video.
    struct Info {
        double duration{};
        std::int32_t width{};
        std::int32_t height{};
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        bool clocked{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoDecoderInfo toC(const Info& value) noexcept {
            HaylenPlatformVideoDecoderInfo result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_DECODER_INFO_TYPE;
            result.header.next = value.next;
            result.duration = value.duration;
            result.width = value.width;
            result.height = value.height;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.clocked = value.clocked;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenPlatformVideoDecoderInfo& value) noexcept {
            Info result;
            result.duration = value.duration;
            result.width = value.width;
            result.height = value.height;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.clocked = value.clocked;
            result.next = value.header.next;
            return result;
        }
    };

    // What a read of a frame found.
    struct Frame {
        VideoDecoderClient::Read read{};
        std::span<const std::byte> pixels{};
        std::int32_t width{};
        std::int32_t height{};
        double time{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoDecoderFrame toC(const Frame& value) noexcept {
            HaylenPlatformVideoDecoderFrame result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_DECODER_FRAME_TYPE;
            result.header.next = value.next;
            result.read = static_cast<std::uint32_t>(value.read);
            result.pixels = core::ContractValues::toC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.time = value.time;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformVideoDecoderFrame& value) noexcept {
            Frame result;
            result.read = static_cast<VideoDecoderClient::Read>(value.read);
            result.pixels = core::ContractValues::fromC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.time = value.time;
            result.next = value.header.next;
            return result;
        }
    };

    // The audio that a read of audio decoded.
    struct Audio {
        std::span<const float> samples{};
        bool ended{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoDecoderAudio toC(const Audio& value) noexcept {
            HaylenPlatformVideoDecoderAudio result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_DECODER_AUDIO_TYPE;
            result.header.next = value.next;
            result.samples = value.samples.data();
            result.samplesCount = value.samples.size();
            result.ended = value.ended;
            return result;
        }
        [[nodiscard]] static Audio fromC(const HaylenPlatformVideoDecoderAudio& value) noexcept {
            Audio result;
            result.samples = value.samplesCount == 0 ? std::span<const float>() : std::span<const float>(value.samples, value.samplesCount);
            result.ended = value.ended;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.VideoDecoder";

    VideoDecoderClient() = default;
    explicit VideoDecoderClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformVideoDecoderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] VideoDecoderClient::Info getInfo() const noexcept {
        HaylenPlatformVideoDecoderInfo result{};
        table->getInfo(self, &result);
        return VideoDecoderClient::Info::fromC(result);
    }

    [[nodiscard]] VideoDecoderClient::Frame readFrame() const {
        HaylenPlatformVideoDecoderFrame result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFrame(self, &result, failure.getError());
        failure.check(code, kName, "readFrame");
        return VideoDecoderClient::Frame::fromC(result);
    }

    [[nodiscard]] VideoDecoderClient::Audio readAudio(double until) const {
        HaylenPlatformVideoDecoderAudio result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->readAudio(self, until, &result, failure.getError());
        failure.check(code, kName, "readAudio");
        return VideoDecoderClient::Audio::fromC(result);
    }

    void seek(double seconds) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->seek(self, seconds, failure.getError());
        failure.check(code, kName, "seek");
    }

    void play(double rate) const noexcept {
        table->play(self, rate);
    }

    void pause() const noexcept {
        table->pause(self);
    }

    [[nodiscard]] double getTime() const noexcept {
        return table->getTime(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformVideoDecoderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::VideoDecoderClient::Read> {
    using Value = haylen::platform::VideoDecoderClient::Read;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"frame", Value::Frame}, {"waiting", Value::Waiting}, {"end", Value::End}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
