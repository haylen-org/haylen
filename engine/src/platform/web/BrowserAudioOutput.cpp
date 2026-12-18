#include "platform/web/BrowserAudioOutput.hpp"

#include <emscripten/emscripten.h>

#include <cstddef>
#include <cstring>
#include <span>
#include <stdexcept>
#include <utility>

#include "platform/BoundaryGuard.hpp"

// clang-format off
EM_JS(int, haylen_js_audio_supported, (), {
    return Module.haylenRuntime.mixer.isSupported() ? 1 : 0;
});

EM_JS(void, haylen_js_audio_open, (void* device, int channels, int sampleRate, int blockFrames, int bufferedFrames), {
    Module.haylenRuntime.mixer.open(device, channels, sampleRate, blockFrames, bufferedFrames);
});

EM_JS(void, haylen_js_audio_start, (void* device), {
    Module.haylenRuntime.mixer.start(device);
});

EM_JS(void, haylen_js_audio_stop, (void* device), {
    Module.haylenRuntime.mixer.stop(device);
});

EM_JS(int, haylen_js_audio_locked, (const void* device), {
    return Module.haylenRuntime.mixer.isLocked(device) ? 1 : 0;
});

EM_JS(void, haylen_js_audio_close, (void* device), {
    Module.haylenRuntime.mixer.close(device);
});
// clang-format on

namespace haylen::audio {

platform::AudioPlaybackClient BrowserAudioOutput::open(const platform::AudioOutputClient::Request& request, platform::AudioMixClient mix) {
    if (haylen_js_audio_supported() == 0) {
        throw std::runtime_error(R"(Browsers offer "AudioWorklet" only to pages served over "https" or from "localhost".)");
    }

    const std::uint32_t bufferedFrames = request.sampleRate * kBufferedMilliseconds / 1000;
    const platform::AudioPlaybackClient::Format format{.sampleRate = request.sampleRate, .channels = request.channels, .periodFrames = kBlockFrames, .periods = bufferedFrames / kBlockFrames};
    auto* playback = new PagePlayback(mix, format, bufferedFrames);
    return playback->getClient();
}

void BrowserAudioOutput::render(void* playback, float* samples, std::uint32_t frames) noexcept {
    static_cast<PagePlayback*>(playback)->render(samples, frames);
}

void BrowserAudioOutput::fail(void* playback, std::string reason) {
    static_cast<PagePlayback*>(playback)->fail(std::move(reason));
}

BrowserAudioOutput::PagePlayback::PagePlayback(platform::AudioMixClient source, const platform::AudioPlaybackClient::Format& value, std::uint32_t bufferedFrames) : mix(source), format(value) {
    haylen_js_audio_open(this, static_cast<int>(format.channels), static_cast<int>(format.sampleRate), static_cast<int>(format.periodFrames), static_cast<int>(bufferedFrames));
}

BrowserAudioOutput::PagePlayback::~PagePlayback() {
    haylen_js_audio_close(this);
}

void BrowserAudioOutput::PagePlayback::start() noexcept {
    haylen_js_audio_start(this);
}

void BrowserAudioOutput::PagePlayback::stop() noexcept {
    haylen_js_audio_stop(this);
}

bool BrowserAudioOutput::PagePlayback::isLocked() noexcept {
    return haylen_js_audio_locked(this) != 0;
}

void BrowserAudioOutput::PagePlayback::release() noexcept {
    delete this;
}

// The page asks for one block at a time, the period of the playback, which the mix renders whole.
void BrowserAudioOutput::PagePlayback::render(float* samples, std::uint32_t frames) noexcept {
    const std::span<const std::byte> mixed = mix.render(frames);
    std::memcpy(samples, mixed.data(), mixed.size());
}

} // namespace haylen::audio

// Entry point for the mixer of the audio output, called by the `HaylenMixer` of `platform/web/haylen-runtime.js`.
extern "C" {

EMSCRIPTEN_KEEPALIVE void haylen_web_audio_render(void* playback, float* samples, int frames) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::audio::BrowserAudioOutput::render(playback, samples, static_cast<std::uint32_t>(frames)); });
}

// The page reports an output whose audio context or processor the browser refused, with the reason.
EMSCRIPTEN_KEEPALIVE void haylen_web_audio_failed(void* playback, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::audio::BrowserAudioOutput::fail(playback, reason); });
}
}
