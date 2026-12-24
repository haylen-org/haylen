#include "runtime/android/VideoDecoder.hpp"

#include <media/NdkImage.h>
#include <media/NdkMediaFormat.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::android {

// The media data source and the extractor that reads from it came with Android 9, after the oldest version the engine runs on, so the engine links them weakly and opens videos only where the system has them.
bool VideoDecoder::isAvailable() noexcept {
    if (__builtin_available(android 28, *)) {
        return true;
    }

    return false;
}

// A failure on the way releases what opened before it, since the destructor of a decoder that never opened does not run.
VideoDecoder::VideoDecoder(std::shared_ptr<io::PackageReader> reader, std::string_view filePath) : path(filePath), file(std::move(reader)) {
    try {
        open();
    } catch (...) {
        release(sound);
        release(picture);

        if (images != nullptr) {
            AImageReader_delete(images);
        }

        throw;
    }
}

void VideoDecoder::open() {
    AMediaFormat* pictureFormat = openTrack(picture, "video/");
    if (pictureFormat == nullptr) {
        throw std::runtime_error("The video \"" + path + "\" holds no picture that this platform plays.");
    }

    std::int64_t duration = 0;
    AMediaFormat_getInt64(pictureFormat, AMEDIAFORMAT_KEY_DURATION, &duration);
    AMediaFormat_getInt32(pictureFormat, AMEDIAFORMAT_KEY_WIDTH, &info.width);
    AMediaFormat_getInt32(pictureFormat, AMEDIAFORMAT_KEY_HEIGHT, &info.height);
    info.duration = static_cast<double>(duration) / 1000000.0;
    std::int32_t rotation = 0;
    AMediaFormat_getInt32(pictureFormat, kRotation, &rotation);
    info.turn = toTurn(rotation);
    if (AImageReader_new(info.width, info.height, AIMAGE_FORMAT_YUV_420_888, 2, &images) != AMEDIA_OK) {
        AMediaFormat_delete(pictureFormat);
        throw std::runtime_error("The video \"" + path + "\" needs an image reader that this device could not make.");
    }

    readColors(*pictureFormat);
    startCodec(picture, pictureFormat, true);

    AMediaFormat* soundFormat = openTrack(sound, "audio/");
    if (soundFormat == nullptr) {
        return;
    }

    std::int32_t rate = 0;
    std::int32_t channels = 0;
    AMediaFormat_getInt32(soundFormat, AMEDIAFORMAT_KEY_SAMPLE_RATE, &rate);
    AMediaFormat_getInt32(soundFormat, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &channels);
    info.sampleRate = static_cast<std::uint32_t>(rate);
    info.channels = std::min<std::uint32_t>(static_cast<std::uint32_t>(std::max(channels, 1)), 2);
    soundChannels = static_cast<std::uint32_t>(std::max(channels, 1));
    soundRate = info.sampleRate;
    startCodec(sound, soundFormat, false);
}

VideoDecoder::~VideoDecoder() {
    release(sound);
    release(picture);
    AImageReader_delete(images);
}

ssize_t VideoDecoder::readAt(void* data, off64_t offset, void* buffer, size_t size) {
    // clang-format off
    return BoundaryGuard::run(__func__, -1, [&]() -> ssize_t {
        auto* decoder = static_cast<VideoDecoder*>(data);
        const std::size_t read = decoder->file->read(static_cast<std::uint64_t>(offset), std::span<std::uint8_t>(static_cast<std::uint8_t*>(buffer), size));
        return read == 0 ? -1 : static_cast<ssize_t>(read);
    });
    // clang-format on
}

ssize_t VideoDecoder::getSize(void* data) {
    return BoundaryGuard::run(__func__, -1, [&]() -> ssize_t { return static_cast<ssize_t>(static_cast<VideoDecoder*>(data)->file->getSize()); });
}

void VideoDecoder::close(void*) {}

void VideoDecoder::attachSource(Track& track) {
    track.source = AMediaDataSource_new();
    AMediaDataSource_setUserdata(track.source, this);
    AMediaDataSource_setReadAt(track.source, &readAt);
    AMediaDataSource_setGetSize(track.source, &getSize);
    AMediaDataSource_setClose(track.source, &close);
    track.extractor = AMediaExtractor_new();
    if (AMediaExtractor_setDataSourceCustom(track.extractor, track.source) != AMEDIA_OK) {
        throw std::runtime_error("The video \"" + path + "\" is no file that this platform plays.");
    }
}

// The services open a decoder only where `isAvailable` holds, and the guard tells the compiler so for the functions of Android 9.
AMediaFormat* VideoDecoder::openTrack(Track& track, std::string_view prefix) {
    if (__builtin_available(android 28, *)) {
        attachSource(track);
    } else {
        throw std::runtime_error("The video \"" + path + "\" needs Android 9 or later, whose media data source the decoder reads the package through.");
    }

    const std::size_t count = AMediaExtractor_getTrackCount(track.extractor);
    for (std::size_t index = 0; index < count; ++index) {
        AMediaFormat* format = AMediaExtractor_getTrackFormat(track.extractor, index);
        const char* mime = nullptr;
        if (AMediaFormat_getString(format, AMEDIAFORMAT_KEY_MIME, &mime) && std::string_view(mime).starts_with(prefix)) {
            AMediaExtractor_selectTrack(track.extractor, index);
            return format;
        }

        AMediaFormat_delete(format);
    }

    return nullptr;
}

// Pictures decode into the surface of the image reader, in the flexible YUV that its planes describe. Asked for nothing, a decoder draws in a layout of its own: the Exynos ones in a compressed one, whose planes the reader describes as plain and longer than their memory, and the MediaTek ones in a private one without planes.
void VideoDecoder::startCodec(Track& track, AMediaFormat* format, bool isPicture) {
    const char* name = nullptr;
    AMediaFormat_getString(format, AMEDIAFORMAT_KEY_MIME, &name);
    const std::string mime = name != nullptr ? name : "";
    track.codec = AMediaCodec_createDecoderByType(mime.c_str());
    ANativeWindow* window = nullptr;
    if (isPicture) {
        AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_COLOR_FORMAT, kFlexibleYuv);
        AImageReader_getWindow(images, &window);
    }

    const bool started = track.codec != nullptr && AMediaCodec_configure(track.codec, format, window, nullptr, 0) == AMEDIA_OK && AMediaCodec_start(track.codec) == AMEDIA_OK;
    AMediaFormat_delete(format);

    if (!started) {
        throw std::runtime_error("The video \"" + path + "\" uses \"" + mime + "\", which no decoder of this device plays.");
    }
}

void VideoDecoder::feed(Track& track) {
    while (!track.inputEnded) {
        const ssize_t index = AMediaCodec_dequeueInputBuffer(track.codec, 0);
        if (index < 0) {
            return;
        }

        std::size_t capacity = 0;
        std::uint8_t* buffer = AMediaCodec_getInputBuffer(track.codec, static_cast<std::size_t>(index), &capacity);
        const ssize_t size = AMediaExtractor_readSampleData(track.extractor, buffer, capacity);
        if (size < 0) {
            AMediaCodec_queueInputBuffer(track.codec, static_cast<std::size_t>(index), 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
            track.inputEnded = true;
            return;
        }

        AMediaCodec_queueInputBuffer(track.codec, static_cast<std::size_t>(index), 0, static_cast<std::size_t>(size), static_cast<std::uint64_t>(AMediaExtractor_getSampleTime(track.extractor)), 0);
        AMediaExtractor_advance(track.extractor);
    }
}

void VideoDecoder::readColors(AMediaFormat& format) noexcept {
    std::int32_t standard = 0;
    AMediaFormat_getInt32(&format, kColorStandard, &standard);
    if (standard == kStandardBt709) {
        matrix = gpu::ColorMatrix::Bt709;
    } else if (standard == kStandardBt601Pal || standard == kStandardBt601Ntsc) {
        matrix = gpu::ColorMatrix::Bt601;
    } else if (standard == kStandardBt2020) {
        matrix = gpu::ColorMatrix::Bt2020;
    }

    std::int32_t encoded = 0;
    AMediaFormat_getInt32(&format, kColorRange, &encoded);
    if (encoded == kRangeFull) {
        range = gpu::ColorRange::Full;
    } else if (encoded == kRangeLimited) {
        range = gpu::ColorRange::Video;
    }
}

// The crop of an image ends before its right and bottom edges.
void VideoDecoder::takeImage(Frame& frame) {
    AImage* image = nullptr;
    for (int waits = 0; AImageReader_acquireNextImage(images, &image) != AMEDIA_OK; ++waits) {
        if (waits >= kImagePatience) {
            fail("the decoder of its picture rendered no image");
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    AImageCropRect crop{};
    AImage_getCropRect(image, &crop);
    YuvImage yuv{.left = crop.left, .top = crop.top, .width = crop.right - crop.left, .height = crop.bottom - crop.top, .matrix = matrix, .range = range};
    for (int index = 0; index < 3; ++index) {
        YuvImage::Plane& plane = yuv.planes[static_cast<std::size_t>(index)];
        std::uint8_t* data = nullptr;
        int length = 0;
        AImage_getPlaneData(image, index, &data, &length);
        AImage_getPlaneRowStride(image, index, &plane.rowStride);
        AImage_getPlanePixelStride(image, index, &plane.pixelStride);
        plane.data = data;
        plane.size = static_cast<std::size_t>(std::max(length, 0));
    }

    try {
        yuv.toRgba(frame.pixels);
    } catch (...) {
        AImage_delete(image);
        throw;
    }

    AImage_delete(image);
    frame.width = yuv.width;
    frame.height = yuv.height;
}

// The answers of a decoder without a buffer are the three that say to wait or that its output changed, and every other negative one is an error that stays, such as the one of a decoder that the system took away.
bool VideoDecoder::isFailure(ssize_t index) noexcept {
    return index < AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED;
}

void VideoDecoder::fail(std::string_view what) const {
    throw std::runtime_error("The video \"" + path + "\" stopped decoding: " + std::string(what) + ".");
}

// Pictures before the time of a seek decode on the way from the key frame before it and never show.
NativeVideoDecoder::Read VideoDecoder::readFrame(Frame& frame) {
    // A decoder may end its stream with the last picture itself, after which it gives no other buffer.
    if (picture.outputEnded) {
        return Read::End;
    }

    for (int waits = 0; waits < kPatience;) {
        feed(picture);
        AMediaCodecBufferInfo buffer{};
        const ssize_t index = AMediaCodec_dequeueOutputBuffer(picture.codec, &buffer, kWaitMicroseconds);
        if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
            AMediaFormat* format = AMediaCodec_getOutputFormat(picture.codec);
            readColors(*format);
            AMediaFormat_delete(format);
            continue;
        }

        if (isFailure(index)) {
            fail("the decoder of its picture failed");
        }

        if (index < 0) {
            waits += index == AMEDIACODEC_INFO_TRY_AGAIN_LATER ? 1 : 0;
            continue;
        }

        const bool last = (buffer.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != 0;
        const double time = static_cast<double>(buffer.presentationTimeUs) / 1000000.0;
        if (buffer.size > 0 && time >= skipUntil) {
            picture.outputEnded = last;
            AMediaCodec_releaseOutputBuffer(picture.codec, static_cast<std::size_t>(index), true);
            takeImage(frame);
            frame.time = time;
            return Read::Frame;
        }

        AMediaCodec_releaseOutputBuffer(picture.codec, static_cast<std::size_t>(index), false);

        if (last) {
            picture.outputEnded = true;
            return Read::End;
        }
    }

    fail("the decoder of its picture gave nothing for three seconds");
}

// The sound decodes into 16-bit samples, or floats where the codec says so, of which the first two channels play.
bool VideoDecoder::readAudio(std::vector<float>& samples, double until) {
    int waits = 0;
    while (sound.codec != nullptr && !sound.outputEnded && soundTime < until) {
        if (waits >= kPatience) {
            fail("the decoder of its sound gave nothing for three seconds");
        }

        feed(sound);
        AMediaCodecBufferInfo buffer{};
        const ssize_t index = AMediaCodec_dequeueOutputBuffer(sound.codec, &buffer, kWaitMicroseconds);
        if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
            AMediaFormat* format = AMediaCodec_getOutputFormat(sound.codec);
            std::int32_t channels = static_cast<std::int32_t>(soundChannels);
            std::int32_t encoding = 2;
            auto rate = static_cast<std::int32_t>(soundRate);
            AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &channels);
            AMediaFormat_getInt32(format, "pcm-encoding", &encoding);
            AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_SAMPLE_RATE, &rate);
            AMediaFormat_delete(format);
            soundChannels = static_cast<std::uint32_t>(std::max(channels, 1));
            floatSound = encoding == 4;
            setSoundRate(static_cast<std::uint32_t>(std::max(rate, 1)));
            continue;
        }

        if (isFailure(index)) {
            fail("the decoder of its sound failed");
        }

        if (index < 0) {
            ++waits;
            continue;
        }

        waits = 0;
        std::size_t capacity = 0;
        const std::uint8_t* data = AMediaCodec_getOutputBuffer(sound.codec, static_cast<std::size_t>(index), &capacity) + buffer.offset;
        const std::size_t sampleSize = floatSound ? sizeof(float) : sizeof(std::int16_t);
        const std::size_t frames = static_cast<std::size_t>(buffer.size) / (sampleSize * soundChannels);
        decodedSound.clear();
        for (std::size_t frame = 0; frame < frames; ++frame) {
            for (std::uint32_t channel = 0; channel < info.channels; ++channel) {
                const std::size_t at = (frame * soundChannels + std::min(channel, soundChannels - 1)) * sampleSize;
                if (floatSound) {
                    float value = 0.0F;
                    std::memcpy(&value, data + at, sizeof(value));
                    decodedSound.push_back(value);
                } else {
                    std::int16_t value = 0;
                    std::memcpy(&value, data + at, sizeof(value));
                    decodedSound.push_back(static_cast<float>(value) / 32768.0F);
                }
            }
        }

        if (resampler) {
            resampler->append(decodedSound, samples);
        } else {
            samples.insert(samples.end(), decodedSound.begin(), decodedSound.end());
        }

        soundTime = static_cast<double>(buffer.presentationTimeUs) / 1000000.0 + static_cast<double>(frames) / soundRate;
        sound.outputEnded = (buffer.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != 0;
        AMediaCodec_releaseOutputBuffer(sound.codec, static_cast<std::size_t>(index), false);
    }

    return sound.codec != nullptr && !sound.outputEnded;
}

void VideoDecoder::seek(double seconds) {
    const auto microseconds = static_cast<std::int64_t>(seconds * 1000000.0);
    for (Track* track : {&picture, &sound}) {
        if (track->codec == nullptr) {
            continue;
        }

        AMediaExtractor_seekTo(track->extractor, microseconds, AMEDIAEXTRACTOR_SEEK_PREVIOUS_SYNC);
        AMediaCodec_flush(track->codec);
        track->inputEnded = false;
        track->outputEnded = false;
    }

    if (resampler) {
        resampler->reset();
    }

    skipUntil = seconds;
    soundTime = seconds;
}

void VideoDecoder::setSoundRate(std::uint32_t rate) {
    soundRate = rate;
    resampler = rate == info.sampleRate ? nullptr : std::make_unique<audio::Resampler>(audio::Resampler::Rates{.input = rate, .output = info.sampleRate}, info.channels);
}

void VideoDecoder::release(Track& track) noexcept {
    if (track.codec != nullptr) {
        AMediaCodec_stop(track.codec);
        AMediaCodec_delete(track.codec);
        track.codec = nullptr;
    }

    if (track.extractor != nullptr) {
        AMediaExtractor_delete(track.extractor);
        track.extractor = nullptr;
    }

    if (track.source == nullptr) {
        return;
    }

    if (__builtin_available(android 28, *)) {
        AMediaDataSource_delete(track.source);
    }

    track.source = nullptr;
}

} // namespace haylen::platform::android
