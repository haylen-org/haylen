#include "course/Way.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace marble {

using haylen::math::Vec3;

Way::Way(std::vector<Vec3> line) : points(std::move(line)) {}

void Way::follow(Vec3 position) {
    findBetween(place > kReach ? place - kReach : 0, std::min(place + kReach, points.size() - 1), position);
}

void Way::find(Vec3 position) {
    findBetween(0, points.size() - 1, position);
}

void Way::findBetween(std::size_t first, std::size_t last, Vec3 position) {
    const auto isNearer = [position](Vec3 left, Vec3 right) { return (left - position).getLengthSquared() < (right - position).getLengthSquared(); };
    const auto begin = points.begin();
    place = static_cast<std::size_t>(std::min_element(begin + static_cast<std::ptrdiff_t>(first), begin + static_cast<std::ptrdiff_t>(last) + 1, isNearer) - begin);
}

float Way::getYaw(std::size_t ahead) const {
    const std::size_t to = std::min(place + ahead, points.size() - 1);
    const std::size_t from = std::min(place, to - 1);
    const Vec3 line = points[to] - points[from];
    return std::atan2(-line.x, -line.z);
}

Vec3 Way::getPointAt(float share) const {
    const float along = std::clamp(share, 0.0F, 1.0F) * static_cast<float>(points.size() - 1);
    const std::size_t index = std::min(static_cast<std::size_t>(along), points.size() - 2);
    return Vec3::lerp(points[index], points[index + 1], along - static_cast<float>(index));
}

} // namespace marble
