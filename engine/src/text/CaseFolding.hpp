#pragma once

#include <array>
#include <cstdint>

namespace haylen::text {

// Folds the case of a code point by the simple case folding of Unicode 17.0, so text compares without regard to case in every script that has case, such as `A`, `Ä`, `Σ`, `Ж` and `Ա`, while a letter whose folding takes more than one code point, such as `ß`, folds to its lowercase form.
class CaseFolding final {
  public:
    [[nodiscard]] static char32_t fold(char32_t codePoint) noexcept;

  private:
    // A run of code points from `first` to `last` that fold by adding `delta`, taking every code point of the run or every second one by the `stride`.
    struct Run {
        std::uint32_t first = 0;
        std::uint32_t last = 0;
        std::int32_t delta = 0;
        std::uint32_t stride = 1;
    };

    static const std::array<Run, 206> kRuns;
};

} // namespace haylen::text
