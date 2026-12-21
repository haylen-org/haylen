#include "platform/web/WebStreams.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <stdexcept>

#include "haylen/platform/PluginStreams.hpp"
#include "platform/Process.hpp"
#include "platform/web/WebCall.hpp"

namespace haylen::platform {

void* WebStreams::openVideoStream(const char* plugin, const char* name) {
    try {
        return Process::getCurrent().getPluginStreams().openVideo(plugin, name, VideoStream::Format::Rgba8, 0, 0).get();
    } catch (const std::exception& error) {
        lastError = WebCall::describe("failed", error.what());
        return nullptr;
    }
}

int WebStreams::pushVideoFrame(void* stream, const std::uint8_t* pixels, int width, int height, double timestamp) {
    // clang-format off
    return WebCall::answer(lastError, [&] {
        static_cast<VideoStream*>(stream)->push(reinterpret_cast<const std::byte*>(pixels), width, height, static_cast<std::size_t>(width) * 4, timestamp);
        return 1;
    });
    // clang-format on
}

void* WebStreams::openAudioStream(const char* plugin, const char* name, int sampleRate, int channels, int capacityFrames) {
    try {
        if (sampleRate <= 0 || channels <= 0 || capacityFrames <= 0) {
            throw std::invalid_argument("An audio stream needs a sample rate, channels and room for at least one frame.");
        }

        return Process::getCurrent().getPluginStreams().openAudio(plugin, name, static_cast<std::uint32_t>(sampleRate), static_cast<std::uint32_t>(channels), AudioStream::Format::Float32, static_cast<std::size_t>(capacityFrames)).get();
    } catch (const std::exception& error) {
        lastError = WebCall::describe("failed", error.what());
        return nullptr;
    }
}

int WebStreams::pushAudioFrames(void* stream, const float* samples, int frames) {
    // clang-format off
    return WebCall::answer(lastError, [&] {
        AudioStream& target = *static_cast<AudioStream*>(stream);
        return static_cast<int>(target.push(std::span(samples, static_cast<std::size_t>(frames) * target.getChannels())));
    });
    // clang-format on
}

int WebStreams::getAudioStreamRoom(void* stream) noexcept {
    const AudioStream& target = *static_cast<AudioStream*>(stream);
    return static_cast<int>(target.getCapacity() - target.getBufferedFrames());
}

const char* WebStreams::getLastError() const noexcept {
    return lastError.c_str();
}

} // namespace haylen::platform
