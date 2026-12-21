#include "platform/StreamsService.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

VideoStreamClient StreamsService::openVideo(const StreamsClient::VideoOptions& options) {
    const VideoStream::Format format = options.format == StreamsClient::PixelFormat::Rgba8 ? VideoStream::Format::Rgba8 : VideoStream::Format::Bgra8;
    std::shared_ptr<VideoStream> stream;
    try {
        stream = streams.openVideo(options.plugin, options.name, format, static_cast<int>(options.width), static_cast<int>(options.height));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const std::scoped_lock lock(mutex);
    std::unique_ptr<Video>& entry = videos[stream.get()];
    if (!entry) {
        entry = std::make_unique<Video>(std::move(stream));
    }

    return entry->getClient();
}

AudioStreamClient StreamsService::openAudio(const StreamsClient::AudioOptions& options) {
    const AudioStream::Format format = options.format == StreamsClient::SampleFormat::Float32 ? AudioStream::Format::Float32 : AudioStream::Format::Int16;
    std::shared_ptr<AudioStream> stream;
    try {
        stream = streams.openAudio(options.plugin, options.name, options.sampleRate, options.channels, format, options.capacity);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const std::scoped_lock lock(mutex);
    std::unique_ptr<Audio>& entry = audios[stream.get()];
    if (!entry) {
        entry = std::make_unique<Audio>(std::move(stream));
    }

    return entry->getClient();
}

void StreamsService::Video::push(const VideoStreamClient::Frame& frame) {
    const std::size_t row = std::size_t{frame.width} * 4;
    if (frame.width == 0 || frame.height == 0 || frame.stride < row) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A video frame needs a size of at least one pixel and a stride of at least four bytes for each pixel of a row.");
    }

    const std::size_t needed = std::size_t{frame.stride} * (frame.height - 1) + row;
    if (frame.pixels.size() < needed) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The pixels of a video frame end before its last row.");
    }

    stream->push(frame.pixels.data(), static_cast<int>(frame.width), static_cast<int>(frame.height), frame.stride, frame.timestamp);
}

std::uint64_t StreamsService::Audio::push(std::span<const std::byte> samples) {
    if (stream->getFormat() == AudioStream::Format::Float32) {
        return stream->push(view<float>(samples, stream->getChannels()));
    }

    return stream->push(view<std::int16_t>(samples, stream->getChannels()));
}

// The samples that a plugin writes are values of the type of the format, so the bytes read as those values where they are aligned for them.
template <typename T> std::span<const T> StreamsService::Audio::view(std::span<const std::byte> samples, std::uint32_t channels) {
    if (samples.size() % (sizeof(T) * channels) != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The samples of an audio stream hold whole frames, with one sample of each channel in the format of the stream.");
    }

    if (reinterpret_cast<std::uintptr_t>(samples.data()) % alignof(T) != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The samples of an audio stream start at an address that their sample format aligns to.");
    }

    return {reinterpret_cast<const T*>(samples.data()), samples.size() / sizeof(T)};
}

} // namespace haylen::platform
