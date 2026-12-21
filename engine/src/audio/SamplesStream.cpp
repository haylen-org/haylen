#include "audio/SamplesStream.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace haylen::audio {

SamplesStream::SamplesStream(std::shared_ptr<const SoundData::Content> sound) noexcept : content(std::move(sound)) {}

std::uint32_t SamplesStream::getChannels() const noexcept {
    return content->channels;
}

std::uint32_t SamplesStream::getSampleRate() const noexcept {
    return content->sampleRate;
}

std::uint64_t SamplesStream::getLength() {
    return content->frames;
}

std::uint64_t SamplesStream::read(std::span<float> target) {
    const std::uint64_t frames = std::min<std::uint64_t>(target.size() / content->channels, content->frames - position);
    const auto first = static_cast<std::ptrdiff_t>(position * content->channels);
    const auto count = static_cast<std::ptrdiff_t>(frames * content->channels);
    std::copy(content->samples.begin() + first, content->samples.begin() + first + count, target.begin());
    position += frames;
    return frames;
}

bool SamplesStream::seek(std::uint64_t frame) {
    if (frame > content->frames) {
        return false;
    }

    position = frame;
    return true;
}

} // namespace haylen::audio
