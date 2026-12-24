#pragma once

namespace haylen::ui {

class Context;

// The room that the numbers of a control between two ends take in the font of the body.
class NumberRange final {
  public:
    NumberRange() = delete;

    // Returns the width of the widest of the value and the ends. An end of more than six digits before the point stands for a range without a limit and takes no room.
    [[nodiscard]] static float measure(Context& context, double value, double minimum, double maximum, int decimals);

    // Whether the ends hold the width whatever the value is, so a change of the value measures nothing again.
    [[nodiscard]] static bool isMeasured(double minimum, double maximum) noexcept;

  private:
    // The smallest number of more than six digits.
    static constexpr double kLimit = 1e6;

    [[nodiscard]] static bool isMeasured(double end) noexcept;
};

} // namespace haylen::ui
