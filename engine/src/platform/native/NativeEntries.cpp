#include "platform/native/NativeEntries.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <stdexcept>

#include "haylen/core/Log.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/native/NativeApi.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/Process.hpp"
#include "platform/ScreenRelay.hpp"
#include "varn/varn.h"

namespace haylen::platform {

const HaylenNativeApi NativeEntries::kTable{.version = HAYLEN_NATIVE_API_VERSION, .emit = &emit, .resolve = &resolve, .registerHandler = &registerHandler, .log = &log, .registerPlugin = &registerPlugin, .registerErrorHandler = &registerErrorHandler, .openVideoStream = &openVideoStream, .pushVideoFrame = &pushVideoFrame, .openAudioStream = &openAudioStream, .pushAudioFrames = &pushAudioFrames, .registerScreen = &registerScreen, .finishScreen = &finishScreen, .getWindow = &getWindow, .coverApp = &coverApp, .uncoverApp = &uncoverApp, .newView = &varn_dataview_new, .wrapView = &varn_dataview_wrap, .acquireView = &varn_dataview_acquire, .retainView = &varn_dataview_retain, .releaseView = &varn_dataview_release, .viewData = &varn_dataview_data, .viewSize = &varn_dataview_size, .viewToken = &varn_dataview_token};

std::vector<std::vector<std::byte>> NativeEntries::copyBuffers(const HaylenNativeBuffer* buffers, std::size_t count) {
    std::vector<std::vector<std::byte>> copies;
    copies.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        const auto* bytes = static_cast<const std::byte*>(buffers[index].data);
        copies.emplace_back(bytes, bytes + buffers[index].size);
    }

    return copies;
}

const char* NativeEntries::orEmpty(const char* text) noexcept {
    return text != nullptr ? text : "";
}

void NativeEntries::emit(const char* event, const char* payloadJson, const HaylenNativeBuffer* buffers, std::size_t bufferCount, int flags) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (event == nullptr || *event == '\0') {
            throw std::invalid_argument("An event needs a name.");
        }

        const Bridge::EmitOptions options{.retain = (flags & HAYLEN_NATIVE_EMIT_RETAIN) != 0, .batched = (flags & HAYLEN_NATIVE_EMIT_BATCHED) != 0};
        Process::getCurrent().getNativeReplies().getBridgeRelay().emitOrKeep({.name = event, .json = payloadJson != nullptr ? payloadJson : "null", .buffers = copyBuffers(buffers, bufferCount), .options = options});
    });
    // clang-format on
}

void NativeEntries::resolve(std::uint64_t call, int ok, const char* resultJson, const HaylenNativeBuffer* buffers, std::size_t bufferCount) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(call, ok != 0, resultJson != nullptr ? resultJson : "null", copyBuffers(buffers, bufferCount)); });
}

// A stream is owned by the registry of the process for the life of the process, so its address is the handle that the library keeps.
HaylenNativeVideoStream* NativeEntries::openVideoStream(const char* plugin, const char* name, int format, int width, int height) {
    // clang-format off
    return BoundaryGuard::run(__func__, nullptr, [&] {
        if (format != HAYLEN_NATIVE_PIXELS_RGBA8 && format != HAYLEN_NATIVE_PIXELS_BGRA8) {
            throw std::invalid_argument("A video stream takes the pixel format \"HAYLEN_NATIVE_PIXELS_RGBA8\" or \"HAYLEN_NATIVE_PIXELS_BGRA8\".");
        }

        const VideoStream::Format pixels = format == HAYLEN_NATIVE_PIXELS_RGBA8 ? VideoStream::Format::Rgba8 : VideoStream::Format::Bgra8;
        return reinterpret_cast<HaylenNativeVideoStream*>(Process::getCurrent().getPluginStreams().openVideo(orEmpty(plugin), orEmpty(name), pixels, width, height).get());
    });
    // clang-format on
}

void NativeEntries::pushVideoFrame(HaylenNativeVideoStream* stream, const void* pixels, int width, int height, int stride, double timestamp) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (stream == nullptr || pixels == nullptr || stride < 0) {
            throw std::invalid_argument("A video frame needs a stream, pixels and a stride of 0 or more.");
        }

        reinterpret_cast<VideoStream*>(stream)->push(static_cast<const std::byte*>(pixels), width, height, static_cast<std::size_t>(stride), timestamp);
    });
    // clang-format on
}

HaylenNativeAudioStream* NativeEntries::openAudioStream(const char* plugin, const char* name, int sampleRate, int channels, int format, int capacityFrames) {
    // clang-format off
    return BoundaryGuard::run(__func__, nullptr, [&] {
        if (format != HAYLEN_NATIVE_SAMPLES_FLOAT32 && format != HAYLEN_NATIVE_SAMPLES_INT16) {
            throw std::invalid_argument("An audio stream takes the sample format \"HAYLEN_NATIVE_SAMPLES_FLOAT32\" or \"HAYLEN_NATIVE_SAMPLES_INT16\".");
        }

        if (sampleRate <= 0 || channels <= 0 || capacityFrames <= 0) {
            throw std::invalid_argument("An audio stream needs a sample rate, channels and room for at least one frame.");
        }

        const AudioStream::Format samples = format == HAYLEN_NATIVE_SAMPLES_FLOAT32 ? AudioStream::Format::Float32 : AudioStream::Format::Int16;
        return reinterpret_cast<HaylenNativeAudioStream*>(Process::getCurrent().getPluginStreams().openAudio(orEmpty(plugin), orEmpty(name), static_cast<std::uint32_t>(sampleRate), static_cast<std::uint32_t>(channels), samples, static_cast<std::size_t>(capacityFrames)).get());
    });
    // clang-format on
}

std::size_t NativeEntries::pushAudioFrames(HaylenNativeAudioStream* stream, const void* samples, std::size_t frames) {
    // clang-format off
    return BoundaryGuard::run(__func__, 0, [&] {
        if (stream == nullptr || (samples == nullptr && frames > 0)) {
            throw std::invalid_argument("Audio frames need a stream and samples.");
        }

        AudioStream& target = *reinterpret_cast<AudioStream*>(stream);
        const std::size_t count = frames * target.getChannels();
        if (target.getFormat() == AudioStream::Format::Float32) {
            return target.push(std::span(static_cast<const float*>(samples), count));
        }

        return target.push(std::span(static_cast<const std::int16_t*>(samples), count));
    });
    // clang-format on
}

void NativeEntries::registerHandler(const char* method, HaylenNativeHandler handler, HaylenNativeCancel canceller, void* user) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getNativeApi().addHandler(orEmpty(method), handler, canceller, user); });
}

void NativeEntries::registerScreen(const char* plugin, const char* name, HaylenNativeScreenOpener open, HaylenNativeScreenCancel canceller, void* user) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getNativeApi().addScreen(orEmpty(plugin), orEmpty(name), open, canceller, user); });
}

void NativeEntries::finishScreen(std::uint64_t screen, int ok, const char* resultJson, const HaylenNativeBuffer* buffers, std::size_t bufferCount) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getNativeReplies().getScreenRelay().finish(screen, ok != 0, resultJson != nullptr ? resultJson : "null", copyBuffers(buffers, bufferCount)); });
}

int NativeEntries::getWindow(HaylenNativeWindow* target) {
    // clang-format off
    return BoundaryGuard::run(__func__, 0, [&] {
        const std::optional<HaylenNativeWindow> window = Process::getCurrent().getNativeApi().findWindow();
        if (target == nullptr || !window) {
            return 0;
        }

        *target = *window;
        return 1;
    });
    // clang-format on
}

void NativeEntries::coverApp() {
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getNativeApi().cover(); });
}

void NativeEntries::uncoverApp() {
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getNativeApi().uncover(); });
}

void NativeEntries::registerPlugin(const char* id) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getNativeApi().addPlugin(orEmpty(id)); });
}

void NativeEntries::registerErrorHandler(HaylenNativeErrorHandler handler, void* user) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getNativeApi().addErrorHandler(handler, user); });
}

void NativeEntries::log(int level, const char* text) {
    BoundaryGuard::run(__func__, [&] { core::Log::write(static_cast<core::Log::Level>(std::clamp<int>(level, HAYLEN_NATIVE_LOG_DEBUG, HAYLEN_NATIVE_LOG_ERROR)), orEmpty(text)); });
}

} // namespace haylen::platform
