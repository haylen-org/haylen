#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <span>

#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/audio/SoundStreamProvider.hpp"

namespace haylen::platform {

// The sound of an embedded app, which plays through a voice of the mixer of the app around it. The embedded app opens `haylen.audio.Output` as it opens any output, and the mixer of the host reads its mix as a live stream, so no thread of its own and no copy stand between them. A stopped playback reads as silence.
class EmbeddedAudio final {
  public:
    static constexpr std::uint32_t kSampleRate = 48000;
    static constexpr std::uint32_t kChannels = 2;
    static constexpr std::uint32_t kPeriodFrames = 512;

    EmbeddedAudio();

    // The audio output that the embedded app plays through.
    [[nodiscard]] HaylenObject getOutput() noexcept {
        return output.getObject();
    }

    // Lends the mixer of the host the stream of the mix of the embedded app, which the mixer releases once its voice ends.
    [[nodiscard]] audio::SoundStreamClient lendStream() const;

  private:
    // The mix of the playback that runs, which the thread of the mixer of the host reads while a stop waits for its read to end.
    struct Feed {
        std::atomic<bool> active{false};
        std::atomic<int> readers{0};
        audio::MixClient mix;
    };

    class Playback final : public audio::PlaybackProvider {
      public:
        Playback(std::shared_ptr<Feed> shared, audio::MixClient value) noexcept : feed(std::move(shared)), mix(value) {}

        [[nodiscard]] audio::PlaybackClient::Format getFormat() noexcept override;
        void start() noexcept override;
        void stop() noexcept override;
        [[nodiscard]] bool isLocked() noexcept override;
        [[nodiscard]] std::string_view getFailure() noexcept override;
        void release() noexcept override;

      private:
        std::shared_ptr<Feed> feed;
        audio::MixClient mix;
    };

    class Output final : public audio::OutputProvider {
      public:
        explicit Output(std::shared_ptr<Feed> shared) noexcept : feed(std::move(shared)) {}

        [[nodiscard]] audio::PlaybackClient open(const audio::OutputClient::Request& request, audio::MixClient mix) override;
        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override;
        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override;

      private:
        std::shared_ptr<Feed> feed;
    };

    class Stream final : public audio::SoundStreamProvider {
      public:
        explicit Stream(std::shared_ptr<Feed> shared) noexcept : feed(std::move(shared)) {}

        [[nodiscard]] audio::SoundStreamClient::Format getFormat() noexcept override;
        [[nodiscard]] std::uint64_t read(varn_dataview* target) override;
        void seek(std::uint64_t frame) override;
        void release() noexcept override;

      private:
        [[nodiscard]] std::uint64_t render(std::span<float> samples) const noexcept;

        std::shared_ptr<Feed> feed;
    };

    std::shared_ptr<Feed> feed;
    Output output;
};

} // namespace haylen::platform
