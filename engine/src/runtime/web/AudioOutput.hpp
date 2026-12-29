#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"

namespace haylen::platform::web {

// The audio output of the browser, which the web platform provides as `haylen.audio.Output`, since the audio library of the engine knows no output of the system there. The engine mixes on the thread of the module, the page or the worker of the Worker mode, whenever the mixer of `platform/web/haylen-runtime.js` asks for a block, and the mixer posts the blocks through a `MessageChannel` to the `AudioWorkletNode` that `platform/web/haylen-page.js` owns, whose processor in `platform/web/haylen-audio-worklet.js` plays them from a small ring buffer, so the output needs neither shared memory nor threads. The page keeps `kBufferedMilliseconds` of mixed audio ahead of the output, and more while the app has longer frames, as the mixer of the page describes.
class AudioOutput final : public audio::OutputProvider {
  public:
    // Opens an output of the page at the sample rate of the mixer, which the browser converts to the rate of the hardware, with the channels that the mix asks for, at most those of the speakers of the page, or with every speaker of the page for a mix that follows the output. Fails when the browser offers no AudioWorklet, which it offers only to pages served over https or from localhost.
    [[nodiscard]] audio::PlaybackClient open(const audio::OutputClient::Request& request, audio::MixClient mix) override;

    // The speakers of the page, which the destination of its audio context reports, rounded down to the channels of a layout of the mixer, and two until the page made its first audio context.
    [[nodiscard]] std::uint32_t getRouteChannels() noexcept override;

    // The moves of the route of the page that the browser reported after the page learned its first speakers: a new output of its audio context, a change of the media devices of the system and other speakers that its destination reports.
    [[nodiscard]] std::uint32_t getRouteChanges() noexcept override;

    // Mixes the next frames of a playback into interleaved samples, as the mixer of the page asks.
    static void render(void* playback, float* samples, std::uint32_t frames) noexcept;

    // Records that the page could not play a playback, whose audio context or processor the browser refused after it opened, which the mixer of the engine takes at its next update.
    static void fail(void* playback, std::string reason);

  private:
    static constexpr std::uint32_t kBlockFrames = 256;
    static constexpr std::uint32_t kBufferedMilliseconds = 50;

    // One output of the page, which the page knows by its address and keeps the buffered frames ahead of, and which ends once the mixer releases it.
    class PagePlayback final : public audio::PlaybackProvider {
      public:
        PagePlayback(audio::MixClient source, const audio::PlaybackClient::Format& value, std::uint32_t bufferedFrames);
        ~PagePlayback() override;

        PagePlayback(const PagePlayback&) = delete;
        PagePlayback& operator=(const PagePlayback&) = delete;

        [[nodiscard]] audio::PlaybackClient::Format getFormat() noexcept override {
            return format;
        }
        void start() noexcept override;
        void stop() noexcept override;
        [[nodiscard]] bool isLocked() noexcept override;
        // Whether the audio session of the page says that the system holds its sound, such as for a phone call, which only a browser with an audio session tells.
        [[nodiscard]] bool isInterrupted() noexcept override;
        [[nodiscard]] std::string_view getFailure() noexcept override {
            return failure;
        }
        void release() noexcept override;

        void render(float* samples, std::uint32_t frames) noexcept;

        void fail(std::string reason) {
            failure = std::move(reason);
        }

      private:
        audio::MixClient mix;
        audio::PlaybackClient::Format format;
        std::string failure;
    };
};

} // namespace haylen::platform::web
