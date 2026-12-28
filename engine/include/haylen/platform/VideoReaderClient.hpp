// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a78dc043b5fce1b8ba83dcd5a66423aaf5e9c64da89ee781bfe36caf7f6bc973`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.VideoReader`, which calls the table of its provider. A reader of the frames and the sound of one video file, which a decoder of video files opens and which the video of the engine reads. Most readers decode ahead of the playback on a worker of the task pool, one call at a time, and the video presents each frame at its time on its own clock. A reader with a clock of its own, such as the video element of a browser, plays by itself on the frame thread instead: the video tells it to play and to pause, follows its time and shows the newest frame it decoded. Such a reader may learn its size and its length after it opens, and answers a width of 0 until it knows them, while its reads of frames report its errors. A file may store its pictures turned, as phones record them. A reader hands them over as the file stores them, with their stored size, and tells in `turn` and `mirrored` how they show upright, and the engine turns them, so the size of the video and its texture are always upright. A reader whose platform turns the pictures itself, such as the video element of a browser, hands them over upright and leaves both fields as they start, so no picture turns twice. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
class VideoReaderClient final {
  public:
    // What a read of a frame found.
    enum class Read : std::uint32_t {
        Frame,
        Waiting,
        End,
    };

    // How far a stored picture turns clockwise until it shows upright.
    enum class Turn : std::uint32_t {
        None,
        Quarter,
        Half,
        ThreeQuarters,
    };

    // What the reader knows of its video.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_VIDEO_READER_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.VideoReader.Info";

        double duration{};
        std::int32_t width{};
        std::int32_t height{};
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        bool clocked{};
        VideoReaderClient::Turn turn{};
        bool mirrored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoReaderInfo toC(const Info& value) noexcept {
            HaylenPlatformVideoReaderInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.duration = value.duration;
            result.width = value.width;
            result.height = value.height;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.clocked = value.clocked;
            result.turn = static_cast<std::uint32_t>(value.turn);
            result.mirrored = value.mirrored;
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
            result.turn = static_cast<VideoReaderClient::Turn>(value.turn);
            result.mirrored = value.mirrored;
            result.next = value.header.next;
            return result;
        }
    };

    // What a read of a frame found.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_VIDEO_READER_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.VideoReader.Frame";

        VideoReaderClient::Read read{};
        std::span<const std::byte> pixels{};
        std::int32_t width{};
        std::int32_t height{};
        double time{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoReaderFrame toC(const Frame& value) noexcept {
            HaylenPlatformVideoReaderFrame result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_VIDEO_READER_AUDIO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.VideoReader.Audio";

        std::span<const float> samples{};
        bool ended{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoReaderAudio toC(const Audio& value) noexcept {
            HaylenPlatformVideoReaderAudio result{};
            result.header.type = kType;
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getInfo == nullptr) {
            return "the function \"getInfo\"";
        }
        if (table->readFrame == nullptr) {
            return "the function \"readFrame\"";
        }
        if (table->readAudio == nullptr) {
            return "the function \"readAudio\"";
        }
        if (table->seek == nullptr) {
            return "the function \"seek\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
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

    void play(double rate) const {
        if (table->play == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The reader has a clock of its own and no \"play\", so it never plays.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, rate, failure.getError());
        failure.check(code, kName, "play");
    }

    void pause() const {
        if (table->pause == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The reader has a clock of its own and no \"pause\", so it never pauses.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, failure.getError());
        failure.check(code, kName, "pause");
    }

    [[nodiscard]] double getTime() const {
        if (table->getTime == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The reader has a clock of its own and no \"getTime\", so nothing tells its time.");
        }
        double result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTime(self, &result, failure.getError());
        failure.check(code, kName, "getTime");
        return result;
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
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

template <> struct EnumNames<haylen::platform::VideoReaderClient::Turn> : EnumTable<haylen::platform::VideoReaderClient::Turn> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"quarter", Value::Quarter}, {"half", Value::Half}, {"threeQuarters", Value::ThreeQuarters}}};
};

} // namespace haylen::core
