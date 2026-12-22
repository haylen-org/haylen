#include "runtime/android/Streams.hpp"

#include <android/bitmap.h>
#include <android/data_space.h>
#include <android/hardware_buffer_jni.h>

#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "haylen/platform/PluginStreams.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

jlong Streams::openVideo(JNIEnv& env, jbyteArray plugin, jbyteArray name, jint format, jint width, jint height) {
    const std::string id = Jni::toString(env, plugin);
    const std::string key = Jni::toString(env, name);
    VideoStream* stream = nullptr;
    raise(env, attempt([&] { stream = Process::getCurrent().getPluginStreams().openVideo(id, key, format == 0 ? VideoStream::Format::Rgba8 : VideoStream::Format::Bgra8, width, height).get(); }));
    return reinterpret_cast<jlong>(stream);
}

void Streams::pushVideoBuffer(JNIEnv& env, jlong stream, jobject pixels, jint offset, jint length, jint width, jint height, jint stride, jdouble timestamp) {
    const auto* address = static_cast<const std::byte*>(env.GetDirectBufferAddress(pixels));
    raise(env, attempt([&] { push(getVideo(stream), address + offset, length, width, height, stride, timestamp); }));
}

// The critical region keeps the garbage collector from moving the array while the stream copies the frame out of it.
void Streams::pushVideoArray(JNIEnv& env, jlong stream, jbyteArray pixels, jint offset, jint length, jint width, jint height, jint stride, jdouble timestamp) {
    void* bytes = env.GetPrimitiveArrayCritical(pixels, nullptr);
    const std::optional<Failure> failure = attempt([&] { push(getVideo(stream), static_cast<const std::byte*>(bytes) + offset, length, width, height, stride, timestamp); });
    env.ReleasePrimitiveArrayCritical(pixels, bytes, JNI_ABORT);
    raise(env, failure);
}

void Streams::pushBitmap(JNIEnv& env, jlong stream, jobject bitmap, jdouble timestamp) {
    VideoStream& target = getVideo(stream);
    AndroidBitmapInfo info{};
    if (AndroidBitmap_getInfo(&env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888) {
        raise(env, Failure{.javaClass = kIllegalArgument, .message = "A video frame takes a bitmap of the config \"ARGB_8888\"."});
        return;
    }

    if (target.getFormat() != VideoStream::Format::Rgba8) {
        raise(env, Failure{.javaClass = kIllegalState, .message = "A bitmap holds RGBA pixels, which a stream of the format \"BGRA8\" does not take. Open the stream with the format \"RGBA8\"."});
        return;
    }

    void* pixels = nullptr;
    if (AndroidBitmap_lockPixels(&env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS) {
        raise(env, Failure{.javaClass = kIllegalState, .message = "The pixels of the bitmap could not be locked, as happens to a recycled bitmap."});
        return;
    }

    const std::optional<Failure> failure = attempt([&] { target.push(static_cast<const std::byte*>(pixels), static_cast<int>(info.width), static_cast<int>(info.height), info.stride, timestamp); });
    AndroidBitmap_unlockPixels(&env, bitmap);
    raise(env, failure);
}

// The engine takes a reference of the buffer of its own, so the plugin may close the `HardwareBuffer` at once, while it keeps the buffer and its fence as they are until the runnable runs.
void Streams::pushHardwareBuffer(JNIEnv& env, jlong stream, jobject buffer, jint fence, jint dataSpace, jdouble timestamp, jobject released, FrameReleases& releases) {
    VideoStream& target = getVideo(stream);
    AHardwareBuffer* native = AHardwareBuffer_fromHardwareBuffer(&env, buffer);
    AHardwareBuffer_Desc description{};
    AHardwareBuffer_describe(native, &description);
    const std::optional<gpu::Device::ExternalFrame::Format> format = getFrameFormat(description.format);
    if (!format || (description.usage & AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE) == 0) {
        raise(env, Failure{.javaClass = kIllegalArgument, .message = "A video frame takes a hardware buffer of the format \"RGBA_8888\", \"YCBCR_420_888\" or \"YCBCR_P010\" with the usage \"USAGE_GPU_SAMPLED_IMAGE\"."});
        return;
    }

    // clang-format off
    raise(env, attempt([&] {
        AHardwareBuffer_acquire(native);
        gpu::Device::ExternalFrame frame{.kind = gpu::Device::ExternalFrame::Kind::HardwareBuffer, .handle = reinterpret_cast<std::uintptr_t>(native), .width = static_cast<int>(description.width), .height = static_cast<int>(description.height), .format = *format, .matrix = getFrameMatrix(dataSpace), .range = getFrameRange(dataSpace), .fence = fence};
        try {
            frame.release = releases.makeRelease(env, released, native);
        } catch (...) {
            AHardwareBuffer_release(native);
            throw;
        }

        target.push(std::move(frame), timestamp);
    }));
    // clang-format on
}

jlong Streams::openAudio(JNIEnv& env, jbyteArray plugin, jbyteArray name, jint sampleRate, jint channels, jint format, jint capacity) {
    const std::string id = Jni::toString(env, plugin);
    const std::string key = Jni::toString(env, name);
    AudioStream* stream = nullptr;
    // clang-format off
    raise(env, attempt([&] {
        if (sampleRate <= 0 || channels <= 0 || capacity <= 0) {
            throw std::invalid_argument("An audio stream needs a sample rate, channels and room for at least one frame.");
        }

        stream = Process::getCurrent().getPluginStreams().openAudio(id, key, static_cast<std::uint32_t>(sampleRate), static_cast<std::uint32_t>(channels), format == 0 ? AudioStream::Format::Float32 : AudioStream::Format::Int16, static_cast<std::size_t>(capacity)).get();
    }));
    // clang-format on
    return reinterpret_cast<jlong>(stream);
}

jint Streams::pushFloats(JNIEnv& env, jlong stream, jfloatArray samples, jint frames) {
    return pushSamples<float>(env, stream, samples, frames);
}

jint Streams::pushShorts(JNIEnv& env, jlong stream, jshortArray samples, jint frames) {
    return pushSamples<std::int16_t>(env, stream, samples, frames);
}

void Streams::raise(JNIEnv& env, const std::optional<Failure>& failure) {
    if (failure) {
        env.ThrowNew(env.FindClass(failure->javaClass), failure->message.c_str());
    }
}

// The stream checks the size and the stride itself, so the length only has to hold the rows they span.
void Streams::push(VideoStream& target, const std::byte* pixels, std::int64_t length, int width, int height, int stride, double timestamp) {
    const std::int64_t needed = height > 0 ? std::int64_t{stride} * (height - 1) + std::int64_t{width} * 4 : 0;
    if (stride < 0 || length < needed) {
        throw std::invalid_argument("The pixels of a video frame hold fewer bytes than its size and its stride need.");
    }

    target.push(pixels, width, height, static_cast<std::size_t>(stride), timestamp);
}

template <typename Sample> jint Streams::pushSamples(JNIEnv& env, jlong stream, jarray samples, jint frames) {
    AudioStream& target = getAudio(stream);
    if (frames < 0 || static_cast<std::size_t>(frames) * target.getChannels() > static_cast<std::size_t>(env.GetArrayLength(samples))) {
        raise(env, Failure{.javaClass = kIllegalArgument, .message = "The samples hold fewer frames than the push asks for."});
        return 0;
    }

    const std::size_t count = static_cast<std::size_t>(frames) * target.getChannels();
    std::size_t written = 0;
    void* data = env.GetPrimitiveArrayCritical(samples, nullptr);
    const std::optional<Failure> failure = attempt([&] { written = target.push(std::span(static_cast<const Sample*>(data), count)); });
    env.ReleasePrimitiveArrayCritical(samples, data, JNI_ABORT);
    raise(env, failure);
    return static_cast<jint>(written);
}

std::optional<gpu::Device::ExternalFrame::Format> Streams::getFrameFormat(std::uint32_t format) noexcept {
    switch (format) {
    case AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM:
        return gpu::Device::ExternalFrame::Format::Rgba8;
    case AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420:
        return gpu::Device::ExternalFrame::Format::Nv12;
    case AHARDWAREBUFFER_FORMAT_YCbCr_P010:
        return gpu::Device::ExternalFrame::Format::P010;
    default:
        return std::nullopt;
    }
}

// The constant luminance of BT.2020 and the standards of film and of other primaries convert with no matrix of a frame, and an extended range spans no range of video.
std::optional<gpu::Device::ExternalFrame::Matrix> Streams::getFrameMatrix(std::int32_t dataSpace) noexcept {
    switch (dataSpace & ADATASPACE_STANDARD_MASK) {
    case ADATASPACE_STANDARD_BT601_625:
    case ADATASPACE_STANDARD_BT601_625_UNADJUSTED:
    case ADATASPACE_STANDARD_BT601_525:
    case ADATASPACE_STANDARD_BT601_525_UNADJUSTED:
        return gpu::Device::ExternalFrame::Matrix::Bt601;
    case ADATASPACE_STANDARD_BT709:
        return gpu::Device::ExternalFrame::Matrix::Bt709;
    case ADATASPACE_STANDARD_BT2020:
        return gpu::Device::ExternalFrame::Matrix::Bt2020;
    default:
        return std::nullopt;
    }
}

std::optional<gpu::Device::ExternalFrame::Range> Streams::getFrameRange(std::int32_t dataSpace) noexcept {
    switch (dataSpace & ADATASPACE_RANGE_MASK) {
    case ADATASPACE_RANGE_LIMITED:
        return gpu::Device::ExternalFrame::Range::Video;
    case ADATASPACE_RANGE_FULL:
        return gpu::Device::ExternalFrame::Range::Full;
    default:
        return std::nullopt;
    }
}

VideoStream& Streams::getVideo(jlong stream) {
    return *reinterpret_cast<VideoStream*>(stream);
}

AudioStream& Streams::getAudio(jlong stream) {
    return *reinterpret_cast<AudioStream*>(stream);
}

} // namespace haylen::platform::android
