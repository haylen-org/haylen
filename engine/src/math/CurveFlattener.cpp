#include "math/CurveFlattener.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::math {

// A quadratic curve of `n` equal steps strays from its lines by at most a quarter of the second difference of its points over `n` squared.
void CurveFlattener::appendQuadratic(Vec2 start, Vec2 control, Vec2 end, float tolerance, std::vector<Vec2>& points) {
    const int count = getSteps(std::sqrt(0.25F * (start - control * 2.0F + end).getLength() / tolerance));
    for (int step = 1; step <= count; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(count);
        const float u = 1.0F - t;
        append(step == count ? end : start * (u * u) + control * (2.0F * u * t) + end * (t * t), points);
    }
}

// A cubic curve of `n` equal steps strays from its lines by at most three quarters of the larger second difference of its points over `n` squared.
void CurveFlattener::appendCubic(Vec2 start, Vec2 first, Vec2 second, Vec2 end, float tolerance, std::vector<Vec2>& points) {
    const float bend = std::max((start - first * 2.0F + second).getLength(), (first - second * 2.0F + end).getLength());
    const int count = getSteps(std::sqrt(0.75F * bend / tolerance));
    for (int step = 1; step <= count; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(count);
        const float u = 1.0F - t;
        append(step == count ? end : start * (u * u * u) + first * (3.0F * u * u * t) + second * (3.0F * u * t * t) + end * (t * t * t), points);
    }
}

void CurveFlattener::append(Vec2 point, std::vector<Vec2>& points) {
    if (points.empty() || point != points.back()) {
        points.push_back(point);
    }
}

int CurveFlattener::getSteps(float count) noexcept {
    return count < static_cast<float>(kMaxSteps) ? std::max(static_cast<int>(std::ceil(count)), 1) : kMaxSteps;
}

} // namespace haylen::math
