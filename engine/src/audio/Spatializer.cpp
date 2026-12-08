#include "haylen/audio/Spatializer.hpp"

#include <algorithm>

namespace haylen::audio {

float Spatializer::Mix::getLeftGain() const noexcept {
    return gain * (1.0F - std::max(pan, 0.0F));
}

float Spatializer::Mix::getRightGain() const noexcept {
    return gain * (1.0F + std::min(pan, 0.0F));
}

} // namespace haylen::audio
