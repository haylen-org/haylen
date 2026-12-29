#include "TestPortAudioOutput.hpp"

#include <cstddef>
#include <span>

namespace haylen::platform {

audio::PlaybackClient TestPortAudioOutput::open(const audio::OutputClient::Request&, audio::MixClient mix) {
    auto* playback = new TestPortPlayback(*this, mix);
    return playback->getClient();
}

std::uint32_t TestPortAudioOutput::getRouteChannels() noexcept {
    return kChannels;
}

std::uint32_t TestPortAudioOutput::getRouteChanges() noexcept {
    return 0;
}

void TestPortAudioOutput::play() {
    const std::scoped_lock lock(mutex);
    if (playing == nullptr) {
        return;
    }

    playedFrames += playing->render();
}

audio::PlaybackClient::Format TestPortAudioOutput::TestPortPlayback::getFormat() noexcept {
    return {.sampleRate = kSampleRate, .channels = kChannels, .periodFrames = kPeriodFrames, .periods = kPeriods};
}

void TestPortAudioOutput::TestPortPlayback::start() noexcept {
    const std::scoped_lock lock(owner.mutex);
    owner.playing = this;
}

void TestPortAudioOutput::TestPortPlayback::stop() noexcept {
    const std::scoped_lock lock(owner.mutex);
    if (owner.playing == this) {
        owner.playing = nullptr;
    }
}

bool TestPortAudioOutput::TestPortPlayback::isLocked() noexcept {
    return false;
}

std::string_view TestPortAudioOutput::TestPortPlayback::getFailure() noexcept {
    return {};
}

void TestPortAudioOutput::TestPortPlayback::release() noexcept {
    stop();
    delete this;
}

std::uint32_t TestPortAudioOutput::TestPortPlayback::render() noexcept {
    const std::span<const std::byte> samples = mix.render(kPeriodFrames);
    return static_cast<std::uint32_t>(samples.size() / (sizeof(float) * kChannels));
}

} // namespace haylen::platform
