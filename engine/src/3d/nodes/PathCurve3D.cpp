#include "3d/nodes/PathCurve3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::nodes3d {

PathCurve3D::PathCurve3D(math::Spline3D curve, Path3D::Orientation turning, std::span<const float> leans) : spline(std::move(curve)), orientation(turning), frames(spline.getFrames(std::min(spline.getSegmentCount() * kFramesPerSegment + 1, kMaxFrames))) {
    if (leans.empty()) {
        return;
    }

    const std::size_t count = spline.getSegmentCount() + (spline.isClosed() ? 0 : 1);
    if (leans.size() > count) {
        throw std::invalid_argument(std::format("The curve of a path has {} joints, and its \"tilts\" hold {} angles. Give at most one for each joint.", count, leans.size()));
    }

    if (std::ranges::any_of(leans, [](float lean) { return !std::isfinite(lean); })) {
        throw std::invalid_argument("The \"tilts\" of a path take finite numbers.");
    }

    // The curve runs from the knot at its degree to the one as far from the end, and each knot in between that differs from the one before is a joint.
    const std::vector<float>& knots = spline.getKnots();
    const auto degree = static_cast<std::size_t>(spline.getDegree());
    const float first = knots[degree];
    const float last = knots[knots.size() - 1 - degree];
    for (std::size_t index = degree; index < knots.size() - degree; ++index) {
        const float joint = (knots[index] - first) / (last - first);
        if (joints.empty() || joint > joints.back()) {
            joints.push_back(joint);
        }
    }

    // A joint past the end of the list does not tilt, and a closed curve ends at its first joint.
    tilts.assign(leans.begin(), leans.end());
    tilts.resize(joints.size(), 0.0F);
    if (spline.isClosed()) {
        tilts.back() = tilts.front();
    }
}

float PathCurve3D::getTilt(float distance) const noexcept {
    if (tilts.empty()) {
        return 0.0F;
    }

    const float at = spline.getParameterAtDistance(distance);
    const auto after = std::ranges::upper_bound(joints, at);
    if (after == joints.end()) {
        return tilts.back();
    }

    const std::size_t next = std::max<std::size_t>(static_cast<std::size_t>(after - joints.begin()), 1);
    const float share = math::Math::saturate((at - joints[next - 1]) / (joints[next] - joints[next - 1]));
    return std::lerp(tilts[next - 1], tilts[next], share * share * (3.0F - (2.0F * share)));
}

PathCurve3D::Place PathCurve3D::getPlace(float distance) const {
    const float length = getLength();
    float at = distance;
    if (spline.isClosed() && (at < 0.0F || at > length)) {
        at = std::fmod(at, length);
        at = at < 0.0F ? at + length : at;
    }

    at = std::clamp(at, 0.0F, length);
    const float step = at / length * static_cast<float>(frames.size() - 1);
    const std::size_t before = std::min(static_cast<std::size_t>(step), frames.size() - 2);
    const float share = step - static_cast<float>(before);
    const math::CurveFrame3D& start = frames[before];
    const math::CurveFrame3D& end = frames[before + 1];

    // Where the curve turns back on itself no direction lies between the two frames, so the nearer one holds.
    const math::CurveFrame3D& nearer = share < 0.5F ? start : end;
    const math::Vec3 blended = math::Vec3::lerp(start.tangent, end.tangent, share);
    const math::Vec3 forward = blended.getLength() > kFlatLength ? blended.getNormalized() : nearer.tangent;

    const auto flatten = [&forward](math::Vec3 direction) { return direction - forward * math::Vec3::dot(direction, forward); };
    math::Vec3 up = orientation == Path3D::Orientation::Upright ? flatten(math::Vec3::up()) : flatten(math::Vec3::lerp(start.normal, end.normal, share));
    if (up.getLength() <= kFlatLength) {
        up = flatten(nearer.normal);
    }

    up = up.getNormalized();
    const float tilt = getTilt(at);
    if (tilt != 0.0F) {
        up = math::Quat::fromAxisAngle(forward, tilt).rotate(up);
    }

    return {.position = spline.getPointAtDistance(at), .forward = forward, .up = up};
}

// The parameter grows with the distance, so halving the length finds the distance of the parameter.
float PathCurve3D::getClosestDistance(math::Vec3 point) const noexcept {
    const float wanted = spline.getClosestPoint(point).t;
    float low = 0.0F;
    float high = getLength();
    for (int step = 0; step < kSearchSteps; ++step) {
        const float middle = std::midpoint(low, high);
        if (spline.getParameterAtDistance(middle) < wanted) {
            low = middle;
        } else {
            high = middle;
        }
    }

    return high;
}

} // namespace haylen::nodes3d
