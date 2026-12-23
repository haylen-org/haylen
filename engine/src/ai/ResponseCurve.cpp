#include "haylen/ai/ResponseCurve.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "haylen/math/Math.hpp"

namespace haylen::ai {

float ResponseCurve::evaluate(float input) const {
    if (shape == Shape::Added) {
        if (!addedShape) {
            throw std::logic_error("A response curve of an added shape needs the function of its shape.");
        }

        return std::clamp(addedShape(std::clamp(input, 0.0F, 1.0F), *this), 0.0F, 1.0F);
    }

    const float x = std::clamp(input, 0.0F, 1.0F) - shift;
    float value = 0.0F;
    switch (shape) {
    case Shape::Linear:
        value = slope * x + offset;
        break;
    case Shape::Polynomial:
        value = slope * math::Math::pow(std::max(x, 0.0F), exponent) + offset;
        break;
    case Shape::Logistic:
        value = exponent / (1.0F + math::Math::exp(-slope * x)) + offset;
        break;
    case Shape::Logit: {
        // The logit is infinite at both ends, so the input stays just inside them.
        const float inside = std::clamp(x, 1e-4F, 1.0F - 1e-4F);
        value = slope * static_cast<float>(math::Math::log(inside / (1.0F - inside))) / 5.0F + 0.5F + offset;
        break;
    }
    case Shape::Normal:
        value = slope * math::Math::exp(-exponent * x * x) + offset;
        break;
    case Shape::Added:
        break;
    }
    return std::clamp(value, 0.0F, 1.0F);
}

} // namespace haylen::ai
