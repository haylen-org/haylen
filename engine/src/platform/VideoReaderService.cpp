#include "platform/VideoReaderService.hpp"

#include <cstddef>
#include <span>
#include <utility>

namespace haylen::platform {

// The decoder ends before the file it reads.
VideoReaderService::VideoReaderService(std::unique_ptr<NativeVideoDecoder> lent, std::shared_ptr<io::PackageReader> read) noexcept : file(std::move(read)), decoder(std::move(lent)) {}

// The receiver owns the object from here on and ends it with `release`.
VideoReaderClient VideoReaderService::lend(std::unique_ptr<NativeVideoDecoder> decoder, std::shared_ptr<io::PackageReader> file) {
    auto* lent = new VideoReaderService(std::move(decoder), std::move(file));
    return lent->getClient();
}

VideoReaderClient::Info VideoReaderService::getInfo() noexcept {
    static_assert(static_cast<int>(VideoReaderClient::Turn::Half) == static_cast<int>(NativeVideoDecoder::Turn::Half) && static_cast<int>(VideoReaderClient::Turn::ThreeQuarters) == static_cast<int>(NativeVideoDecoder::Turn::ThreeQuarters));
    const NativeVideoDecoder::Info& info = decoder->getInfo();
    return {.duration = info.duration, .width = info.width, .height = info.height, .sampleRate = info.sampleRate, .channels = info.channels, .clocked = info.clocked, .turn = static_cast<VideoReaderClient::Turn>(info.turn), .mirrored = info.mirrored};
}

VideoReaderClient::Frame VideoReaderService::readFrame() {
    static_assert(static_cast<int>(VideoReaderClient::Read::End) == static_cast<int>(NativeVideoDecoder::Read::End) && static_cast<int>(VideoReaderClient::Read::Waiting) == static_cast<int>(NativeVideoDecoder::Read::Waiting));
    const NativeVideoDecoder::Read read = decoder->readFrame(frame);
    if (read != NativeVideoDecoder::Read::Frame) {
        return {.read = static_cast<VideoReaderClient::Read>(read)};
    }

    return {.read = VideoReaderClient::Read::Frame, .pixels = std::as_bytes(std::span(frame.pixels)), .width = frame.width, .height = frame.height, .time = frame.time};
}

VideoReaderClient::Audio VideoReaderService::readAudio(double until) {
    samples.clear();
    const bool more = decoder->readAudio(samples, until);
    return {.samples = samples, .ended = !more};
}

void VideoReaderService::seek(double seconds) {
    decoder->seek(seconds);
}

void VideoReaderService::play(double rate) noexcept {
    decoder->play(rate);
}

void VideoReaderService::pause() noexcept {
    decoder->pause();
}

double VideoReaderService::getTime() noexcept {
    return decoder->getTime();
}

void VideoReaderService::release() noexcept {
    delete this;
}

} // namespace haylen::platform
