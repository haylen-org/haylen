#include "platform/VideoDecoderService.hpp"

#include <cstddef>
#include <span>
#include <utility>

namespace haylen::platform {

// The decoder ends before the file it reads.
VideoDecoderService::VideoDecoderService(std::unique_ptr<NativeVideoDecoder> lent, std::shared_ptr<io::PackageReader> read) noexcept : file(std::move(read)), decoder(std::move(lent)) {}

// The receiver owns the object from here on and ends it with `release`.
VideoDecoderClient VideoDecoderService::lend(std::unique_ptr<NativeVideoDecoder> decoder, std::shared_ptr<io::PackageReader> file) {
    auto* lent = new VideoDecoderService(std::move(decoder), std::move(file));
    return lent->getClient();
}

VideoDecoderClient::Info VideoDecoderService::getInfo() noexcept {
    const NativeVideoDecoder::Info& info = decoder->getInfo();
    return {.duration = info.duration, .width = info.width, .height = info.height, .sampleRate = info.sampleRate, .channels = info.channels, .clocked = info.clocked};
}

VideoDecoderClient::Frame VideoDecoderService::readFrame() {
    static_assert(static_cast<int>(VideoDecoderClient::Read::End) == static_cast<int>(NativeVideoDecoder::Read::End) && static_cast<int>(VideoDecoderClient::Read::Waiting) == static_cast<int>(NativeVideoDecoder::Read::Waiting));
    const NativeVideoDecoder::Read read = decoder->readFrame(frame);
    if (read != NativeVideoDecoder::Read::Frame) {
        return {.read = static_cast<VideoDecoderClient::Read>(read)};
    }

    return {.read = VideoDecoderClient::Read::Frame, .pixels = std::as_bytes(std::span(frame.pixels)), .width = frame.width, .height = frame.height, .time = frame.time};
}

VideoDecoderClient::Audio VideoDecoderService::readAudio(double until) {
    samples.clear();
    const bool more = decoder->readAudio(samples, until);
    return {.samples = samples, .ended = !more};
}

void VideoDecoderService::seek(double seconds) {
    decoder->seek(seconds);
}

void VideoDecoderService::play(double rate) noexcept {
    decoder->play(rate);
}

void VideoDecoderService::pause() noexcept {
    decoder->pause();
}

double VideoDecoderService::getTime() noexcept {
    return decoder->getTime();
}

void VideoDecoderService::release() noexcept {
    delete this;
}

} // namespace haylen::platform
