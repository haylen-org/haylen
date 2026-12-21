#include "audio/DelayLine.hpp"

#include <algorithm>

namespace haylen::audio {

void DelayLine::prepare(std::uint32_t count, std::size_t length) {
    channels = count;
    frames = length;
    ring.assign(frames * channels, 0.0F);
    head = 0;
}

void DelayLine::clear() noexcept {
    std::ranges::fill(ring, 0.0F);
    head = 0;
}

void DelayLine::write(const float* frame) noexcept {
    head = (head + 1) % frames;
    std::copy_n(frame, channels, ring.data() + head * channels);
}

float DelayLine::read(std::uint32_t channel, float delay) const noexcept {
    const auto whole = static_cast<std::size_t>(delay);
    const float fraction = delay - static_cast<float>(whole);
    const std::size_t newer = (head + frames - whole) % frames;
    const std::size_t older = (newer + frames - 1) % frames;
    const float a = ring[newer * channels + channel];
    const float b = ring[older * channels + channel];
    return a + (b - a) * fraction;
}

} // namespace haylen::audio
