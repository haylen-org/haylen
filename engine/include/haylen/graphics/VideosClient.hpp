// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `0e1aede870d3dea176c2b89baab1ebfd01f9ad9beeed4e714003ba6e0c74a6d2`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/ProcessMode.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.Videos`, which calls the table of its provider. The videos of the app, each a file that plays into a texture with its sound through the mixer. A decoder of `haylen.graphics.VideoDecoders` or of the platform reads the file on the workers, so neither opening nor decoding holds a frame up.
class VideosClient final {
  public:
    // How far a video got.
    enum class Status : std::uint32_t {
        Loading,
        Ready,
        Failed,
    };

    // What a video tells.
    enum class EventKind : std::uint32_t {
        Ready,
        Complete,
        Failed,
    };

    // How a video plays, which may change while it does. Every field counts as it is, so a caller that wants the video as its file has it fills `volume` and `speed` with 1.
    struct Playback {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VIDEOS_PLAYBACK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Videos.Playback";

        float volume{};
        float speed{};
        bool muted{};
        bool loop{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVideosPlayback toC(const Playback& value) noexcept {
            HaylenGraphicsVideosPlayback result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.volume = value.volume;
            result.speed = value.speed;
            result.muted = value.muted;
            result.loop = value.loop;
            return result;
        }
        [[nodiscard]] static Playback fromC(const HaylenGraphicsVideosPlayback& value) noexcept {
            Playback result;
            result.volume = value.volume;
            result.speed = value.speed;
            result.muted = value.muted;
            result.loop = value.loop;
            result.next = value.header.next;
            return result;
        }
    };

    // How a video opens.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VIDEOS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Videos.Options";

        std::string_view bus{};
        VideosClient::Playback playback{};
        bool autoplay{};
        haylen::core::ProcessMode processMode{};
        HaylenHandle target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVideosOptions toC(const Options& value) noexcept {
            HaylenGraphicsVideosOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bus = haylen::core::ContractValues::toC(value.bus);
            result.playback = VideosClient::Playback::toC(value.playback);
            result.autoplay = value.autoplay;
            result.processMode = static_cast<std::uint32_t>(value.processMode);
            result.target = value.target;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphicsVideosOptions& value) noexcept {
            Options result;
            result.bus = haylen::core::ContractValues::fromC(value.bus);
            result.playback = VideosClient::Playback::fromC(value.playback);
            result.autoplay = value.autoplay;
            result.processMode = static_cast<haylen::core::ProcessMode>(value.processMode);
            result.target = value.target;
            result.next = value.header.next;
            return result;
        }
    };

    // What a video tells, valid while the listener runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VIDEOS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Videos.Event";

        VideosClient::EventKind kind{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVideosEvent toC(const Event& value) noexcept {
            HaylenGraphicsVideosEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenGraphicsVideosEvent& value) noexcept {
            Event result;
            result.kind = static_cast<VideosClient::EventKind>(value.kind);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // What a video is now. Its text is valid until the next call.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VIDEOS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Videos.State";

        VideosClient::Status status{};
        bool playing{};
        bool completed{};
        bool seeking{};
        double time{};
        double duration{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint64_t frameCount{};
        VideosClient::Playback playback{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVideosState toC(const State& value) noexcept {
            HaylenGraphicsVideosState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.status = static_cast<std::uint32_t>(value.status);
            result.playing = value.playing;
            result.completed = value.completed;
            result.seeking = value.seeking;
            result.time = value.time;
            result.duration = value.duration;
            result.width = value.width;
            result.height = value.height;
            result.frameCount = value.frameCount;
            result.playback = VideosClient::Playback::toC(value.playback);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenGraphicsVideosState& value) noexcept {
            State result;
            result.status = static_cast<VideosClient::Status>(value.status);
            result.playing = value.playing;
            result.completed = value.completed;
            result.seeking = value.seeking;
            result.time = value.time;
            result.duration = value.duration;
            result.width = value.width;
            result.height = value.height;
            result.frameCount = value.frameCount;
            result.playback = VideosClient::Playback::fromC(value.playback);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.Videos";

    VideosClient() = default;
    explicit VideosClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsVideosTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle open(std::string_view path, const VideosClient::Options& options, HaylenCallback listener, HaylenOwner owner) const {
        const HaylenGraphicsVideosOptions optionsValue = VideosClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(path), &optionsValue, listener, owner, &result, failure.getError());
        failure.check(code, kName, "open");
        return result;
    }

    void play(HaylenHandle video) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, video, failure.getError());
        failure.check(code, kName, "play");
    }

    void pause(HaylenHandle video) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, video, failure.getError());
        failure.check(code, kName, "pause");
    }

    void setTime(HaylenHandle video, double seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTime(self, video, seconds, failure.getError());
        failure.check(code, kName, "setTime");
    }

    void follow(HaylenHandle video, double seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->follow(self, video, seconds, failure.getError());
        failure.check(code, kName, "follow");
    }

    void setPlayback(HaylenHandle video, const VideosClient::Playback& playback) const {
        const HaylenGraphicsVideosPlayback playbackValue = VideosClient::Playback::toC(playback);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPlayback(self, video, &playbackValue, failure.getError());
        failure.check(code, kName, "setPlayback");
    }

    [[nodiscard]] VideosClient::State getState(HaylenHandle video) const {
        HaylenGraphicsVideosState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, video, &result, failure.getError());
        failure.check(code, kName, "getState");
        return VideosClient::State::fromC(result);
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle video, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTexture(self, video, owner, &result, failure.getError());
        failure.check(code, kName, "getTexture");
        return result;
    }

    void close(HaylenHandle video) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->close(self, video, failure.getError());
        failure.check(code, kName, "close");
    }

  private:
    const HaylenGraphicsVideosTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::VideosClient::Status> : EnumTable<haylen::graphics::VideosClient::Status> {
    static constexpr std::array<Entry, 3> kNames{{{"loading", Value::Loading}, {"ready", Value::Ready}, {"failed", Value::Failed}}};
};

template <> struct EnumNames<haylen::graphics::VideosClient::EventKind> : EnumTable<haylen::graphics::VideosClient::EventKind> {
    static constexpr std::array<Entry, 3> kNames{{{"ready", Value::Ready}, {"complete", Value::Complete}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
