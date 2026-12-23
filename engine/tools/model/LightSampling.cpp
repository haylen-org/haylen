#include "model/LightSampling.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Math.hpp"

namespace haylen::tools::model {

std::array<math::Vec3, 2> LightSampling::getFrame(math::Vec3 direction) noexcept {
    const float side = std::copysign(1.0F, direction.z);
    const float scale = -1.0F / (side + direction.z);
    const float shared = direction.x * direction.y * scale;
    return {math::Vec3{1.0F + side * direction.x * direction.x * scale, side * shared, -side * direction.x}, math::Vec3{shared, side + direction.y * direction.y * scale, -direction.y}};
}

math::Vec3 LightSampling::scatter(math::Vec3 normal, math::Vec2 numbers) noexcept {
    const math::Vec2 place = fill(numbers);
    const float height = std::sqrt(std::max(0.0F, 1.0F - place.x * place.x - place.y * place.y));
    const auto [across, along] = getFrame(normal);
    return across * place.x + along * place.y + normal * height;
}

math::Vec3 LightSampling::spread(math::Vec2 numbers) noexcept {
    const float height = 1.0F - 2.0F * numbers.x;
    const float radius = std::sqrt(std::max(0.0F, 1.0F - height * height));
    const float turn = math::Math::kTau * numbers.y;
    return {radius * math::Math::cos(turn), height, radius * math::Math::sin(turn)};
}

math::Vec2 LightSampling::fill(math::Vec2 numbers) noexcept {
    const float radius = std::sqrt(numbers.x);
    const float turn = math::Math::kTau * numbers.y;
    return {radius * math::Math::cos(turn), radius * math::Math::sin(turn)};
}

float LightSampling::getLuminance(math::Vec3 light) noexcept {
    return light.x * 0.2126F + light.y * 0.7152F + light.z * 0.0722F;
}

float LightSampling::weigh(float density, float other) noexcept {
    if (std::isinf(density)) {
        return 1.0F;
    }

    const float square = density * density;
    const float sum = square + other * other;
    return sum > 0.0F ? square / sum : 0.0F;
}

math::Vec3 LightSampling::lift(math::Vec3 point, math::Vec3 normal) noexcept {
    const float reach = std::max({std::abs(point.x), std::abs(point.y), std::abs(point.z), 1.0F});
    return point + normal * (reach * 2.0e-5F);
}

} // namespace haylen::tools::model
