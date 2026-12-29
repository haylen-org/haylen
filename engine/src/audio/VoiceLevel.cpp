#include "audio/VoiceLevel.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace haylen::audio {

VoiceLevel::VoiceLevel(ma_sound& value, std::uint32_t fadeInFrames) noexcept : sound(&value), opening(fadeInFrames > 0 ? 0.0F : 1.0F) {
    opening.moveTo(1.0F, fadeInFrames);
}

void VoiceLevel::place(float volume, float pan) noexcept {
    balance.store({.volume = volume, .pan = pan}, std::memory_order_relaxed);
}

void VoiceLevel::stop(std::uint32_t frames) noexcept {
    asked.store({.target = 0.0F, .frames = frames}, std::memory_order_relaxed);
    state.store(State::Stopping, std::memory_order_release);
}

void VoiceLevel::resume(std::uint32_t frames) noexcept {
    state.store(State::Playing, std::memory_order_release);
    asked.store({.target = 1.0F, .frames = frames}, std::memory_order_relaxed);
    ma_sound_start(sound);
}

void VoiceLevel::prepare(std::uint32_t sampleRate, std::uint32_t count) {
    channels = count;
    glideFrames = static_cast<std::uint32_t>(kGlideSeconds * static_cast<float>(sampleRate));
}

void VoiceLevel::takeBalance() noexcept {
    const Balance wanted = balance.load(std::memory_order_relaxed);
    const float pan = channels > 1 ? wanted.pan : 0.0F;
    const float leftLevel = wanted.volume * (1.0F - std::max(pan, 0.0F));
    const float rightLevel = wanted.volume * (1.0F + std::min(pan, 0.0F));
    if (leftLevel == left.getTarget() && rightLevel == right.getTarget() && wanted.volume == rest.getTarget()) {
        return;
    }

    const std::uint32_t frames = silent ? 0 : glideFrames;
    left.moveTo(leftLevel, frames);
    right.moveTo(rightLevel, frames);
    rest.moveTo(wanted.volume, frames);
}

void VoiceLevel::takeFade(std::uint32_t frames) noexcept {
    const Fade fade = asked.exchange(Fade{}, std::memory_order_relaxed);
    if (fade.frames != Fade::kNone) {
        opening.moveTo(fade.target, fade.target == 0.0F ? std::max(fade.frames, frames) : fade.frames);
    }
}

// The frame thread may resume the voice between the two steps, and then the sound goes on.
void VoiceLevel::halt() noexcept {
    ma_node_set_state(sound, ma_node_state_stopped);
    State expected = State::Stopping;
    if (!state.compare_exchange_strong(expected, State::Stopped, std::memory_order_acq_rel) && expected == State::Playing) {
        ma_node_set_state(sound, ma_node_state_started);
    }
}

// A block to which the sound gave nothing leaves the fade where it is, so a voice that starts again opens with its first frame.
void VoiceLevel::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const ma_uint64 time = ma_node_get_time(sound);
    const bool sounding = std::exchange(soundTime, time) != time;
    const bool stopping = state.load(std::memory_order_acquire) == State::Stopping;
    if (sounding) {
        takeFade(frames);
    }

    takeBalance();
    const LevelRamp held = opening;
    mix(input, output, frames);
    if (!sounding) {
        opening = held;
    }

    const float* const last = input + static_cast<std::size_t>(frames - 1) * channels;
    silent = std::all_of(last, last + channels, [](float sample) { return sample == 0.0F; });
    if (stopping && sounding && opening.getValue() == 0.0F && !opening.isMoving()) {
        halt();
    }
}

void VoiceLevel::mix(const float* input, float* output, std::uint32_t frames) noexcept {
    const bool moving = opening.isMoving() || left.isMoving();
    if (!moving && left.getValue() == right.getValue()) {
        const float gain = opening.getValue() * rest.getValue();
        std::transform(input, input + static_cast<std::size_t>(frames) * channels, output, [gain](float sample) { return sample * gain; });
        return;
    }

    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* const in = input + static_cast<std::size_t>(frame) * channels;
        float* const out = output + static_cast<std::size_t>(frame) * channels;
        const float open = opening.advance();
        const float others = rest.advance() * open;
        std::transform(in, in + channels, out, [others](float sample) { return sample * others; });
        out[0] = in[0] * left.advance() * open;
        if (channels > 1) {
            out[1] = in[1] * right.advance() * open;
        }
    }
}

} // namespace haylen::audio
