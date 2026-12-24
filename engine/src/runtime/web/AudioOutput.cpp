#include "runtime/web/AudioOutput.hpp"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <stdexcept>
#include <utility>

// clang-format off
EM_JS(int, haylen_js_audio_supported, (), {
    return Module.haylenRuntime.mixer.isSupported() ? 1 : 0;
});

EM_JS(int, haylen_js_audio_route_channels, (), {
    return Module.haylenRuntime.mixer.getRouteChannels();
});

EM_JS(int, haylen_js_audio_route_changes, (), {
    return Module.haylenRuntime.mixer.getRouteChanges();
});

EM_JS(int, haylen_js_audio_interrupted, (), {
    return Module.haylenRuntime.page.audioSession.isInterrupted() ? 1 : 0;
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

namespace haylen::platform::web {

audio::PlaybackClient AudioOutput::open(const audio::OutputClient::Request& request, audio::MixClient mix) {
    if (haylen_js_audio_supported() == 0) {
        throw std::runtime_error(R"(Browsers offer "AudioWorklet" only to pages served over "https" or from "localhost".)");
    }

    const std::uint32_t bufferedFrames = request.sampleRate * kBufferedMilliseconds / 1000;
    const std::uint32_t route = getRouteChannels();
    const std::uint32_t channels = request.channels == 0 ? route : std::min(request.channels, route);
    const audio::PlaybackClient::Format format{.sampleRate = request.sampleRate, .channels = channels, .periodFrames = kBlockFrames, .periods = bufferedFrames / kBlockFrames};
    auto* playback = new PagePlayback(mix, format, bufferedFrames);
    return playback->getClient();
}

std::uint32_t AudioOutput::getRouteChannels() noexcept {
    return static_cast<std::uint32_t>(haylen_js_audio_route_channels());
}

std::uint32_t AudioOutput::getRouteChanges() noexcept {
    return static_cast<std::uint32_t>(haylen_js_audio_route_changes());
}

void AudioOutput::render(void* playback, float* samples, std::uint32_t frames) noexcept {
    static_cast<PagePlayback*>(playback)->render(samples, frames);
}

void AudioOutput::fail(void* playback, std::string reason) {
    static_cast<PagePlayback*>(playback)->fail(std::move(reason));
}

AudioOutput::PagePlayback::PagePlayback(audio::MixClient source, const audio::PlaybackClient::Format& value, std::uint32_t bufferedFrames) : mix(source), format(value) {
    haylen_js_audio_open(this, static_cast<int>(format.channels), static_cast<int>(format.sampleRate), static_cast<int>(format.periodFrames), static_cast<int>(bufferedFrames));
}

AudioOutput::PagePlayback::~PagePlayback() {
    haylen_js_audio_close(this);
}

void AudioOutput::PagePlayback::start() noexcept {
    haylen_js_audio_start(this);
}

void AudioOutput::PagePlayback::stop() noexcept {
    haylen_js_audio_stop(this);
}

bool AudioOutput::PagePlayback::isLocked() noexcept {
    return haylen_js_audio_locked(this) != 0;
}

bool AudioOutput::PagePlayback::isInterrupted() noexcept {
    return haylen_js_audio_interrupted() != 0;
}

void AudioOutput::PagePlayback::release() noexcept {
    delete this;
}

// The page asks for one block at a time, the period of the playback, which the mix renders whole.
void AudioOutput::PagePlayback::render(float* samples, std::uint32_t frames) noexcept {
    const std::span<const std::byte> mixed = mix.render(frames);
    std::memcpy(samples, mixed.data(), mixed.size());
}

} // namespace haylen::platform::web
