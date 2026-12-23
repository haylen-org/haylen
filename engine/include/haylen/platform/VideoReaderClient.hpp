// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `56de763df3579b08ecca3e9e9f4f405136952bcb23a8e48c2940a85eb3c617ff`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.VideoReader`, which calls the table of its provider. A reader of the frames and the sound of one video file, which a decoder of video files opens and which the video of the engine reads. Most readers decode ahead of the playback on a worker of the task pool, one call at a time, and the video presents each frame at its time on its own clock. A reader with a clock of its own, such as the video element of a browser, plays by itself on the frame thread instead: the video tells it to play and to pause, follows its time and shows the newest frame it decoded. Such a reader may learn its size and its length after it opens, and answers a width of 0 until it knows them, while its reads of frames report its errors. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
class VideoReaderClient final {
  public:
    // What a read of a frame found.
    enum class Read : std::uint32_t {
        Frame,
        Waiting,
        End,
    };

    // What the reader knows of its video.
    struct Info {
        double duration{};
        std::int32_t width{};
        std::int32_t height{};
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        bool clocked{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoReaderInfo toC(const Info& value) noexcept {
            HaylenPlatformVideoReaderInfo result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_READER_INFO_TYPE;
            result.header.next = value.next;
            result.duration = value.duration;
            result.width = value.width;
            result.height = value.height;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.clocked = value.clocked;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenPlatformVideoReaderInfo& value) noexcept {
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
        VideoReaderClient::Read read{};
        std::span<const std::byte> pixels{};
        std::int32_t width{};
        std::int32_t height{};
        double time{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoReaderFrame toC(const Frame& value) noexcept {
            HaylenPlatformVideoReaderFrame result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_READER_FRAME_TYPE;
            result.header.next = value.next;
            result.read = static_cast<std::uint32_t>(value.read);
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.time = value.time;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformVideoReaderFrame& value) noexcept {
            Frame result;
            result.read = static_cast<VideoReaderClient::Read>(value.read);
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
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

        [[nodiscard]] static HaylenPlatformVideoReaderAudio toC(const Audio& value) noexcept {
            HaylenPlatformVideoReaderAudio result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_READER_AUDIO_TYPE;
            result.header.next = value.next;
            result.samples = value.samples.data();
            result.samplesCount = value.samples.size();
            result.ended = value.ended;
            return result;
        }
        [[nodiscard]] static Audio fromC(const HaylenPlatformVideoReaderAudio& value) noexcept {
            Audio result;
            result.samples = value.samplesCount == 0 ? std::span<const float>() : std::span<const float>(value.samples, value.samplesCount);
            result.ended = value.ended;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.VideoReader";

    VideoReaderClient() = default;
    explicit VideoReaderClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformVideoReaderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] VideoReaderClient::Info getInfo() const noexcept {
        HaylenPlatformVideoReaderInfo result{};
        table->getInfo(self, &result);
        return VideoReaderClient::Info::fromC(result);
    }

    [[nodiscard]] VideoReaderClient::Frame readFrame() const {
        HaylenPlatformVideoReaderFrame result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFrame(self, &result, failure.getError());
        failure.check(code, kName, "readFrame");
        return VideoReaderClient::Frame::fromC(result);
    }

    [[nodiscard]] VideoReaderClient::Audio readAudio(double until) const {
        HaylenPlatformVideoReaderAudio result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readAudio(self, until, &result, failure.getError());
        failure.check(code, kName, "readAudio");
        return VideoReaderClient::Audio::fromC(result);
    }

    void seek(double seconds) const {
        haylen::core::ContractGuard::Collector failure;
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
    const HaylenPlatformVideoReaderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::VideoReaderClient::Read> : EnumTable<haylen::platform::VideoReaderClient::Read> {
    static constexpr std::array<Entry, 3> kNames{{{"frame", Value::Frame}, {"waiting", Value::Waiting}, {"end", Value::End}}};
};

} // namespace haylen::core
