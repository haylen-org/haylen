#include "haylen/audio/Spatializer.hpp"

#include <algorithm>

namespace haylen::audio {

float Spatializer::Mix::getBalance() const noexcept {
    return pan * (1.0F - farEarGain);
}

float Spatializer::Mix::getLeftGain() const noexcept {
    return gain * (1.0F - std::max(getBalance(), 0.0F));
}

float Spatializer::Mix::getRightGain() const noexcept {
    return gain * (1.0F + std::min(getBalance(), 0.0F));
}

} // namespace haylen::audio
