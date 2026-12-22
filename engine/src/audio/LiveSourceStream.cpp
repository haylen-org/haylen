#include "audio/LiveSourceStream.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::audio {

LiveSourceStream::LiveSourceStream(std::shared_ptr<const Decoder> value, std::shared_ptr<io::PackageReader> source, std::uint32_t channelCount, std::uint32_t rate) noexcept : decoder(std::move(value)), reader(std::move(source)), channels(channelCount), sampleRate(rate) {}

std::uint32_t LiveSourceStream::getChannels() const noexcept {
    return channels;
}

std::uint32_t LiveSourceStream::getSampleRate() const noexcept {
    return sampleRate;
}

std::uint64_t LiveSourceStream::getLength() {
    return 0;
}

// The voice keeps the format of the sound, so a source that changed its format since the sound opened ends the voice.
std::uint64_t LiveSourceStream::read(std::span<float> target) {
    if (!stream) {
        stream = decoder->open(reader);
        if (stream->getChannels() != channels || stream->getSampleRate() != sampleRate) {
            throw std::runtime_error("The live source changed its channels or its sample rate since its sound opened, so the voice ends. Open the sound again.");
        }
    }

    return stream->read(target);
}

bool LiveSourceStream::seek(std::uint64_t) {
    return false;
}

bool LiveSourceStream::isWaiting() noexcept {
    return stream ? stream->isWaiting() : reader->isWaiting(0);
}

} // namespace haylen::audio
