#include "ui/components/NumberRange.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "haylen/ui/Context.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

float NumberRange::measure(Context& context, double value, double minimum, double maximum, int decimals) {
    float widest = 0.0F;
    for (const double number : {value, minimum, maximum}) {
        if (number != value && !isMeasured(number)) {
            continue;
        }

        std::string& written = context.getFrameText();
        Typography::appendNumber(written, number, decimals);
        widest = std::max(widest, Typography::measure(context, Theme::Font::Body, written).x);
    }

    return widest;
}

bool NumberRange::isMeasured(double minimum, double maximum) noexcept {
    return isMeasured(minimum) && isMeasured(maximum);
}

bool NumberRange::isMeasured(double end) noexcept {
    return std::abs(end) < kLimit;
}

} // namespace haylen::ui
