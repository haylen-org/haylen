#pragma once

#include <span>
#include <string_view>

namespace haylen::audio {

// The check of the samples of a sound before they reach the mix, where one sample that is not a finite number would stay in the effects of a bus until the app ends.
class SampleRules final {
  public:
    [[nodiscard]] static bool isFinite(std::span<const float> samples) noexcept;

    // Throws `std::runtime_error` with the name of the sound, which is empty for a sound without one, when a sample is not a finite number.
    static void requireFinite(std::span<const float> samples, std::string_view name);
};

} // namespace haylen::audio
