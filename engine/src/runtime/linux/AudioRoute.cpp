#include "runtime/linux/AudioRoute.hpp"

namespace haylen::platform::linux {

std::uint32_t AudioRoute::getChannels() noexcept {
    return 0;
}

// The sound server opens every channel of its output, so the mixer never asks Linux for channels.
void AudioRoute::request(std::uint32_t) {}

std::uint32_t AudioRoute::getChanges() noexcept {
    return changes.load(std::memory_order_acquire);
}

AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    return headphones.load(std::memory_order_acquire);
}

void AudioRoute::report(AudioRouteClient::Headphones value, bool moved) noexcept {
    const AudioRouteClient::Headphones previous = headphones.exchange(value, std::memory_order_acq_rel);
    if (moved || previous != value) {
        changes.fetch_add(1, std::memory_order_acq_rel);
    }
}

} // namespace haylen::platform::linux
