#pragma once

namespace haylen::audio {

// The checks that the parameters of the built-in effects share, each throwing `std::invalid_argument` with the sentence of its parameter.
class EffectRules final {
  public:
    // Refuses a value outside the range from `low` to `high`, both included, and a value that is no number.
    static void requireRange(float value, float low, float high, const char* sentence);

    // Refuses a wet or dry level below 0 and a level that is not finite.
    static void requireLevel(float value, const char* sentence);
};

} // namespace haylen::audio
