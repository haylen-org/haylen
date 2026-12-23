#include "audio/SampleRules.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>

namespace haylen::audio {

bool SampleRules::isFinite(std::span<const float> samples) noexcept {
    return std::ranges::all_of(samples, [](float sample) { return std::isfinite(sample); });
}

void SampleRules::requireFinite(std::span<const float> samples, std::string_view name) {
    if (isFinite(samples)) {
        return;
    }

    const std::string sound = name.empty() ? std::string("The sound") : std::format("The sound \"{}\"", name);
    throw std::runtime_error(sound + " holds a sample that is not a finite number, which would silence the bus that plays it. Make the sound again without such samples.");
}

} // namespace haylen::audio
