#include "2d/graphics/BlurKernel2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace haylen::graphics2d {

BlurKernel2D BlurKernel2D::make(math::Vec2 step, math::Vec2 size) noexcept {
    const float spacing = std::max(step.x, step.y);
    if (spacing > 1.0F) {
        return {.reads = Reads::Nine, .taps = {step.x / size.x, step.y / size.y, kTaps[4], 0.0F}, .weights = {kTaps[0], kTaps[1], kTaps[2], kTaps[3]}};
    }

    // A tap between two texels gives each one its share, and the first texel takes the shares of the taps on both sides.
    std::array<float, kTaps.size() + 1> texels{kTaps[0]};
    for (std::size_t tap = 1; tap < kTaps.size(); ++tap) {
        const float place = static_cast<float>(tap) * spacing;
        const float texel = std::floor(place);
        const float share = place - texel;
        const auto index = static_cast<std::size_t>(texel);
        texels[index] += kTaps[tap] * (1.0F - share) * (index == 0 ? 2.0F : 1.0F);
        texels[index + 1] += kTaps[tap] * share;
    }

    const float first = texels[1] + texels[2];
    const float second = texels[3] + texels[4];
    const float near = 1.0F + texels[2] / first;
    const float far = second > 0.0F ? 3.0F + texels[4] / second : 0.0F;
    const math::Vec2 texel{step.x / spacing / size.x, step.y / spacing / size.y};
    return {.reads = second > 0.0F ? Reads::Five : Reads::Three, .taps = {texel.x * near, texel.y * near, texel.x * far, texel.y * far}, .weights = {texels[0], first, second, 0.0F}};
}

} // namespace haylen::graphics2d
