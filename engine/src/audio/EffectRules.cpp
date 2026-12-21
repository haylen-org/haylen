#include "audio/EffectRules.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::audio {

void EffectRules::requireRange(float value, float low, float high, const char* sentence) {
    if (!(value >= low && value <= high)) {
        throw std::invalid_argument(sentence);
    }
}

void EffectRules::requireLevel(float value, const char* sentence) {
    if (!(value >= 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument(sentence);
    }
}

} // namespace haylen::audio
