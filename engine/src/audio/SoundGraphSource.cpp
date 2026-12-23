#include "audio/SoundGraphSource.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace haylen::audio {

SoundGraphSource::SoundGraphSource(const Sound& value, std::uint32_t streamRate) : sound(value), rate(streamRate), channels(std::min(value.getChannels(), SoundGraph::kMaxChannels)) {}

bool SoundGraphSource::render(const SoundGraphState::Source& state, std::span<float> output) {
    std::ranges::fill(output, 0.0F);
    if (state.status == SoundGraphState::Status::Stopped) {
        return false;
    }

    if (state.generation != generation) {
        begin(state);
    }

    if (finished || state.status == SoundGraphState::Status::Paused) {
        return false;
    }

    const SoundGraphSet::Playback& playback = state.playback;
    const auto wait = toFrames(playback.when, rate);
    const std::uint64_t end = playback.duration ? wait + toFrames(*playback.duration, rate) : std::numeric_limits<std::uint64_t>::max();
    const double step = std::clamp(playback.playbackRate, 0.0F, kFastestPlayback) * static_cast<double>(sound.getSampleRate()) / rate;
    for (std::size_t sample = 0; sample < output.size(); sample += channels) {
        if (elapsed < wait) {
            ++elapsed;
            continue;
        }

        if (!primed) {
            for (std::size_t frame = 0; frame < kAhead; ++frame) {
                fetch(playback);
            }

            primed = true;
        }

        if (elapsed >= end || padding >= kAhead) {
            finished = true;
            return true;
        }

        writeFrame(output.subspan(sample, channels));
        ++elapsed;
        fraction += step;
        while (fraction >= 1.0) {
            fraction -= 1.0;
            fetch(playback);
        }
    }

    return true;
}

// A source that came to its end through another stream before this one began stays silent here.
void SoundGraphSource::begin(const SoundGraphState::Source& state) {
    generation = state.generation;
    finished = state.status == SoundGraphState::Status::Finished;
    elapsed = static_cast<std::uint64_t>(std::llround(state.progress.seconds * rate));
    primed = false;
    padding = 0;
    fraction = 0.0;
    history = {};
    if (finished) {
        return;
    }

    if (!stream) {
        stream = sound.open();
        chunk.resize(kChunkFrames * stream->getChannels());
    }

    moveTo(state.progress.frame.value_or(toFrames(state.playback.offset, sound.getSampleRate())));
}

std::uint64_t SoundGraphSource::toFrames(double seconds, std::uint32_t frameRate) noexcept {
    return static_cast<std::uint64_t>(std::clamp(seconds, 0.0, kLongestSeconds) * frameRate);
}

void SoundGraphSource::moveTo(std::uint64_t frame) {
    ended = !stream->seek(frame);
    position = frame;
    taken = 0;
    decoded = 0;
}

void SoundGraphSource::fetch(const SoundGraphSet::Playback& playback) {
    std::shift_left(history.begin(), history.end(), 1);
    if (taken == decoded && !ended) {
        refill(playback);
    }

    if (ended) {
        history.back().fill(0.0F);
        ++padding;
        return;
    }

    const std::size_t stride = stream->getChannels();
    std::copy_n(chunk.begin() + static_cast<std::ptrdiff_t>(taken * stride), std::min<std::size_t>(stride, channels), history.back().begin());
    ++taken;
}

// A sound that ends before the end of its loop starts the loop again too, unless the loop holds no frame.
void SoundGraphSource::refill(const SoundGraphSet::Playback& playback) {
    const std::uint32_t soundRate = sound.getSampleRate();
    const std::uint64_t loopStart = toFrames(playback.loopStart, soundRate);
    const bool region = playback.loopEnd > playback.loopStart && playback.loopEnd > 0.0F;
    const auto shortest = static_cast<std::uint64_t>(std::ceil(kShortestLoop * soundRate));
    const std::uint64_t loopEnd = region ? std::max(toFrames(playback.loopEnd, soundRate), loopStart + shortest) : std::numeric_limits<std::uint64_t>::max();
    for (int attempt = 0; attempt < 2 && !ended; ++attempt) {
        if (playback.loop && position >= loopEnd) {
            moveTo(loopStart);
            if (ended) {
                return;
            }
        }

        const std::size_t count = playback.loop ? static_cast<std::size_t>(std::min<std::uint64_t>(kChunkFrames, loopEnd - position)) : kChunkFrames;
        taken = 0;
        decoded = static_cast<std::size_t>(stream->read(std::span(chunk).first(count * stream->getChannels())));
        position += decoded;
        if (decoded > 0) {
            return;
        }

        if (playback.loop) {
            moveTo(loopStart);
        } else {
            ended = true;
        }
    }

    ended = true;
}

// The curve of Catmull and Rom, which goes through every frame of the sound.
void SoundGraphSource::writeFrame(std::span<float> output) const {
    const auto t = static_cast<float>(fraction);
    for (std::size_t channel = 0; channel < output.size(); ++channel) {
        const float before = history[0][channel];
        const float from = history[1][channel];
        const float to = history[2][channel];
        const float after = history[3][channel];
        const float slope = 0.5F * (to - before);
        const float bend = before - 2.5F * from + 2.0F * to - 0.5F * after;
        const float twist = 0.5F * (after - before) + 1.5F * (from - to);
        output[channel] = ((twist * t + bend) * t + slope) * t + from;
    }
}

SoundGraphState::Progress SoundGraphSource::getProgress() const {
    SoundGraphState::Progress progress{.seconds = static_cast<double>(elapsed) / rate};
    if (primed) {
        const std::uint64_t next = position - (decoded - taken);
        progress.frame = next - std::min<std::uint64_t>(next, kAhead);
    }

    return progress;
}

} // namespace haylen::audio
