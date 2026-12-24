#include "runtime/web/Streams.hpp"

#include <emscripten/em_js.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/Call.hpp"

// The JavaScript of the page goes into the module as it is written.
// clang-format off
EM_JS(void, haylen_js_close_video_frame, (std::uint32_t frame), {
    Module.haylenRuntime.videoFrames.close(frame);
});
// clang-format on

namespace haylen::platform::web {

void* Streams::openVideoStream(const char* plugin, const char* name) {
    try {
        return Process::getCurrent().getPluginStreams().openVideo(plugin, name, VideoStream::Format::Rgba8, 0, 0).get();
    } catch (const std::exception& error) {
        lastError = Call::describe("failed", core::ExceptionText::describe(error));
        return nullptr;
    }
}

int Streams::pushVideoFrame(void* stream, const std::uint8_t* pixels, int width, int height, double timestamp) {
    // clang-format off
    return Call::answer(lastError, [&] {
        static_cast<VideoStream*>(stream)->push(reinterpret_cast<const std::byte*>(pixels), width, height, static_cast<std::size_t>(width) * 4, timestamp);
        return 1;
    });
    // clang-format on
}

int Streams::pushGpuVideoFrame(void* stream, std::uint32_t frame, int width, int height, double timestamp) {
    gpu::Device::ExternalFrame buffer{.kind = gpu::FrameKind::VideoFrame, .handle = frame, .width = width, .height = height, .release = [frame] { closeVideoFrame(frame); }, .label = "Video frame of a plugin"};

    // clang-format off
    return Call::answer(lastError, [&] {
        static_cast<VideoStream*>(stream)->push(std::move(buffer), timestamp);
        return 1;
    });
    // clang-format on
}

int Streams::takesVideoFrames(void* stream) noexcept {
    const VideoStream& target = *static_cast<VideoStream*>(stream);
    return target.getExternalTexture()->importsFrames(gpu::FrameKind::VideoFrame, gpu::FrameFormat::Rgba8) ? 1 : 0;
}

void Streams::closeVideoFrame(std::uint32_t frame) noexcept {
    haylen_js_close_video_frame(frame);
}

void* Streams::openAudioStream(const char* plugin, const char* name, int sampleRate, int channels, int capacityFrames) {
    try {
        if (sampleRate <= 0 || channels <= 0 || capacityFrames <= 0) {
            throw std::invalid_argument("An audio stream needs a sample rate, channels and room for at least one frame.");
        }

        return Process::getCurrent().getPluginStreams().openAudio(plugin, name, static_cast<std::uint32_t>(sampleRate), static_cast<std::uint32_t>(channels), AudioStream::Format::Float32, static_cast<std::size_t>(capacityFrames)).get();
    } catch (const std::exception& error) {
        lastError = Call::describe("failed", core::ExceptionText::describe(error));
        return nullptr;
    }
}

int Streams::pushAudioFrames(void* stream, const float* samples, int frames) {
    // clang-format off
    return Call::answer(lastError, [&] {
        AudioStream& target = *static_cast<AudioStream*>(stream);
        return static_cast<int>(target.push(std::span(samples, static_cast<std::size_t>(frames) * target.getChannels())));
    });
    // clang-format on
}

int Streams::getAudioStreamRoom(void* stream) noexcept {
    const AudioStream& target = *static_cast<AudioStream*>(stream);
    return static_cast<int>(target.getCapacity() - target.getBufferedFrames());
}

const char* Streams::getLastError() const noexcept {
    return lastError.c_str();
}

} // namespace haylen::platform::web
