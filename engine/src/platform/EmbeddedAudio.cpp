#include "platform/EmbeddedAudio.hpp"

#include <algorithm>
#include <cstring>
#include <format>
#include <thread>

#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

EmbeddedAudio::EmbeddedAudio() : feed(std::make_shared<Feed>()), output(feed) {}

// The receiver owns the lent stream from here on and ends it with `release`.
audio::SoundStreamClient EmbeddedAudio::lendStream() const {
    auto* lent = new Stream(feed);
    return lent->getClient();
}

audio::PlaybackClient::Format EmbeddedAudio::Playback::getFormat() noexcept {
    return {.sampleRate = kSampleRate, .channels = kChannels, .periodFrames = kPeriodFrames, .periods = 2, .next = nullptr};
}

void EmbeddedAudio::Playback::start() noexcept {
    feed->mix = mix;
    feed->active = true;
}

// A stop waits for the read of the mixer of the host that runs, so the mix is never read once the playback stopped.
void EmbeddedAudio::Playback::stop() noexcept {
    feed->active = false;
    while (feed->readers > 0) {
        std::this_thread::yield();
    }
}

bool EmbeddedAudio::Playback::isLocked() noexcept {
    return false;
}

std::string_view EmbeddedAudio::Playback::getFailure() noexcept {
    return {};
}

void EmbeddedAudio::Playback::release() noexcept {
    stop();
    delete this;
}

// The receiver owns the lent playback from here on and ends it with `release`.
audio::PlaybackClient EmbeddedAudio::Output::open(const audio::OutputClient::Request&, audio::MixClient mix) {
    auto* lent = new Playback(feed, mix);
    return lent->getClient();
}

std::uint32_t EmbeddedAudio::Output::getRouteChannels() noexcept {
    return kChannels;
}

std::uint32_t EmbeddedAudio::Output::getRouteChanges() noexcept {
    return 0;
}

audio::SoundStreamClient::Format EmbeddedAudio::Stream::getFormat() noexcept {
    return {.sampleRate = kSampleRate, .channels = kChannels, .frames = 0, .next = nullptr};
}

std::uint64_t EmbeddedAudio::Stream::read(varn_dataview* target) {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::size_t floats = view.size() / sizeof(float);
    if (floats % kChannels != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A view of {} bytes holds no whole frames of {} channels of 32-bit floats.", view.size(), kChannels));
    }

    ++feed->readers;
    const std::uint64_t frames = render(std::span(reinterpret_cast<float*>(view.data()), floats));
    --feed->readers;
    return frames;
}

// The mix renders a period at most for each call, and a stopped playback renders nothing.
std::uint64_t EmbeddedAudio::Stream::render(std::span<float> samples) const noexcept {
    if (!feed->active) {
        return 0;
    }

    const std::size_t frames = samples.size() / kChannels;
    std::size_t written = 0;
    while (written < frames) {
        const auto asked = static_cast<std::uint32_t>(std::min<std::size_t>(frames - written, kPeriodFrames));
        const std::span<const std::byte> mixed = feed->mix.render(asked);
        const std::size_t got = mixed.size() / (sizeof(float) * kChannels);
        std::memcpy(samples.data() + written * kChannels, mixed.data(), got * kChannels * sizeof(float));
        written += got;
        if (got < asked) {
            break;
        }
    }

    return written;
}

void EmbeddedAudio::Stream::seek(std::uint64_t frame) {
    throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The sound of an embedded app plays from where it is, so it cannot move to the frame {}.", frame));
}

void EmbeddedAudio::Stream::release() noexcept {
    delete this;
}

} // namespace haylen::platform
