#include "haylen/math/RoundedPolygon2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>

#include "haylen/math/Math.hpp"

namespace haylen::math {

RoundedPolygon2D::RoundedPolygon2D(Description value) : description(std::move(value)) {
    const std::size_t corners = description.kind == Kind::Custom ? description.vertices.size() : static_cast<std::size_t>(std::max(description.points, 0));
    if (corners < static_cast<std::size_t>(kMinPoints) || corners > static_cast<std::size_t>(kMaxPoints)) {
        throw std::invalid_argument(std::format("A polygon has {} to {} corners, and this one has {}.", kMinPoints, kMaxPoints, corners));
    }

    if (!(description.innerRadius > 0.0F && description.innerRadius <= 1.0F)) {
        throw std::invalid_argument("The inner radius of a star is a share of its outer radius above 0 and at most 1.");
    }

    if (!std::isfinite(description.rotation)) {
        throw std::invalid_argument("The rotation of a polygon must be a finite number.");
    }

    requireRounding(description.rounding);
    requireRounding(description.innerRounding.value_or(0.0F));
    requireSmoothing(description.smoothing);
    for (const Vertex& vertex : description.vertices) {
        if (!vertex.position.isFinite()) {
            throw std::invalid_argument("The vertices of a polygon must be finite numbers.");
        }

        requireRounding(vertex.rounding.value_or(0.0F));
        requireSmoothing(vertex.smoothing.value_or(0.0F));
    }

    if (description.kind == Kind::Custom) {
        requireSimple(description.vertices);
    }
}

Vec2 RoundedPolygon2D::Curve::evaluate(float t) const noexcept {
    const float rest = 1.0F - t;
    return start * (rest * rest * rest) + first * (3.0F * rest * rest * t) + second * (3.0F * rest * t * t) + end * (t * t * t);
}

// The controls of a part are the blossom of the curve at its two ends.
RoundedPolygon2D::Curve RoundedPolygon2D::Curve::cut(float from, float to) const noexcept {
    // clang-format off
    const auto blossom = [this](float a, float b, float c) {
        const Vec2 low = Vec2::lerp(Vec2::lerp(start, first, a), Vec2::lerp(first, second, a), b);
        const Vec2 high = Vec2::lerp(Vec2::lerp(first, second, a), Vec2::lerp(second, end, a), b);
        return Vec2::lerp(low, high, c);
    };
    // clang-format on
    return {.start = blossom(from, from, from), .first = blossom(from, from, to), .second = blossom(from, to, to), .end = blossom(to, to, to)};
}

RoundedPolygon2D::Curve RoundedPolygon2D::Curve::makeLine(Vec2 from, Vec2 to) noexcept {
    return {.start = from, .first = Vec2::lerp(from, to, 1.0F / 3.0F), .second = Vec2::lerp(from, to, 2.0F / 3.0F), .end = to};
}

RoundedPolygon2D::Curve RoundedPolygon2D::Curve::lerp(const Curve& from, const Curve& to, float t) noexcept {
    return {.start = Vec2::lerp(from.start, to.start, t), .first = Vec2::lerp(from.first, to.first, t), .second = Vec2::lerp(from.second, to.second, t), .end = Vec2::lerp(from.end, to.end, t)};
}

void RoundedPolygon2D::requireRounding(float value) {
    if (!(value >= 0.0F && std::isfinite(value))) {
        throw std::invalid_argument("The rounding of a polygon must be zero or more.");
    }
}

void RoundedPolygon2D::requireSmoothing(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The smoothing of a polygon goes from 0 to 1.");
    }
}

// Two sides next to each other share a vertex and only meet elsewhere when the second one folds back over the first.
void RoundedPolygon2D::requireSimple(std::span<const Vertex> vertices) {
    const std::size_t count = vertices.size();
    const auto at = [&vertices, count](std::size_t index) { return vertices[index % count].position; };
    for (std::size_t side = 0; side < count; ++side) {
        const Vec2 along = at(side + 1) - at(side);
        const Vec2 next = at(side + 2) - at(side + 1);
        bool simple = !along.isZero() && (Vec2::cross(along, next) != 0.0F || Vec2::dot(along, next) > 0.0F);
        for (std::size_t other = side + 2; simple && other < count && other + 1 < side + count; ++other) {
            simple = !touch(at(side), at(side + 1), at(other), at(other + 1));
        }

        if (!simple) {
            throw std::invalid_argument(std::format("The side of a polygon from its vertex {} repeats a vertex or meets another side, so it encloses no area of its own.", side + 1));
        }
    }
}

float RoundedPolygon2D::getArea(std::span<const Vertex> vertices) noexcept {
    float area = 0.0F;
    for (std::size_t current = 0, previous = vertices.size() - 1; current < vertices.size(); previous = current++) {
        area += Vec2::cross(vertices[previous].position, vertices[current].position);
    }

    return area;
}

bool RoundedPolygon2D::touch(Vec2 a, Vec2 b, Vec2 c, Vec2 d) noexcept {
    const auto turn = [](Vec2 from, Vec2 to, Vec2 point) { return Vec2::cross(to - from, point - from); };
    const auto within = [](Vec2 from, Vec2 to, Vec2 point) { return Vec2::dot(point - from, point - to) <= 0.0F; };
    const float first = turn(a, b, c);
    const float second = turn(a, b, d);
    const float third = turn(c, d, a);
    const float fourth = turn(c, d, b);
    if (((first > 0.0F && second < 0.0F) || (first < 0.0F && second > 0.0F)) && ((third > 0.0F && fourth < 0.0F) || (third < 0.0F && fourth > 0.0F))) {
        return true;
    }

    return (first == 0.0F && within(a, b, c)) || (second == 0.0F && within(a, b, d)) || (third == 0.0F && within(c, d, a)) || (fourth == 0.0F && within(c, d, b));
}

void RoundedPolygon2D::trace(Vec2 size, Outline& outline) const {
    outline.curves.clear();
    outline.corners.clear();
    std::array<Bend, kMaxCorners> storage;
    const std::span<const Bend> bends = std::span(storage).first(collect(size, storage));
    std::array<Rounding, kMaxCorners> roundings;
    fit(bends, roundings);

    for (std::size_t index = 0; index < bends.size(); ++index) {
        round(bends[index], roundings[index], outline);
        const std::size_t next = (index + 1) % bends.size();
        const Vec2 from = bends[index].position + roundings[index].after * (roundings[index].cut * (1.0F + roundings[index].smoothAfter));
        const Vec2 to = bends[next].position + roundings[next].before * (roundings[next].cut * (1.0F + roundings[next].smoothBefore));
        if (Vec2::dot(to - from, roundings[index].after) > kLeastSide * std::max(size.x, size.y)) {
            outline.curves.push_back(Curve::makeLine(from, to));
        }
    }

    // Every curve starts at the end of the one before it to the last bit, so the outline closes.
    for (std::size_t index = 0; index < outline.curves.size(); ++index) {
        outline.curves[(index + 1) % outline.curves.size()].start = outline.curves[index].end;
    }
}

std::size_t RoundedPolygon2D::collect(Vec2 size, std::span<Bend, kMaxCorners> bends) const noexcept {
    const Vec2 center = size * 0.5F;
    const float half = std::min(size.x, size.y) * 0.5F;
    const auto turned = [this, center](Vec2 point) { return description.rotation == 0.0F ? point : center + (point - center).rotated(description.rotation); };
    const auto spoke = [center](int index, int count, float radius) { return center + Vec2::fromAngle(static_cast<float>(index) * Math::kTau / static_cast<float>(count) - Math::kHalfPi, radius); };
    std::size_t count = 0;
    const auto add = [&bends, &count, &turned](Vec2 position, float radius, float smoothing) { bends[count++] = {.position = turned(position), .radius = radius, .smoothing = smoothing}; };

    switch (description.kind) {
    case Kind::Regular:
        for (int index = 0; index < description.points; ++index) {
            add(spoke(index, description.points, half), description.rounding * half, description.smoothing);
        }
        break;
    case Kind::Star:
        for (int index = 0; index < description.points * 2; ++index) {
            const bool inner = index % 2 != 0;
            const float rounding = inner ? description.innerRounding.value_or(description.rounding) : description.rounding;
            add(spoke(index, description.points * 2, inner ? half * description.innerRadius : half), rounding * half, description.smoothing);
        }
        break;
    case Kind::Circle:
        for (int index = 0; index < kCircleCorners; ++index) {
            add(spoke(index, kCircleCorners, half / Math::cos(Math::kPi / static_cast<float>(kCircleCorners))), half, 0.0F);
        }
        break;
    case Kind::Rectangle:
    case Kind::Pill: {
        const bool pill = description.kind == Kind::Pill;
        for (const Vec2 share : {Vec2{0.0F, 0.0F}, Vec2{1.0F, 0.0F}, Vec2{1.0F, 1.0F}, Vec2{0.0F, 1.0F}}) {
            add(size * share, pill ? half : description.rounding * half, pill ? 0.0F : description.smoothing);
        }
        break;
    }
    case Kind::Custom:
        for (const Vertex& vertex : description.vertices) {
            add(size * vertex.position, vertex.rounding.value_or(description.rounding) * half, vertex.smoothing.value_or(description.smoothing));
        }
        if (getArea(description.vertices) < 0.0F) {
            std::ranges::reverse(bends.first(count));
        }
        break;
    }
    return count;
}

// An arc takes its radius times the tangent of half the turn of its corner from each side. That tangent has two forms, and each corner takes the one that subtracts no two numbers that are almost the same. A corner without a turn, or one that folds back, has no arc.
void RoundedPolygon2D::fit(std::span<const Bend> bends, std::span<Rounding, kMaxCorners> roundings) noexcept {
    const std::size_t count = bends.size();
    for (std::size_t index = 0; index < count; ++index) {
        const Vec2 before = bends[(index + count - 1) % count].position - bends[index].position;
        const Vec2 after = bends[(index + 1) % count].position - bends[index].position;
        const float lengths = before.getLength() * after.getLength();
        Rounding& rounding = roundings[index];
        rounding = {};
        if (!(lengths > 0.0F)) {
            continue;
        }

        rounding.before = before / before.getLength();
        rounding.after = after / after.getLength();
        const float sine = std::fabs(Vec2::cross(rounding.before, rounding.after));
        const float cosine = Vec2::dot(rounding.before, rounding.after);
        if (sine > kLeastTurn) {
            rounding.radius = bends[index].radius;
            rounding.cut = rounding.radius * (cosine < 0.0F ? sine / (1.0F - cosine) : (1.0F + cosine) / sine);
            rounding.smoothBefore = bends[index].smoothing;
            rounding.smoothAfter = bends[index].smoothing;
        }
    }

    // The share of the length of its arc that each corner keeps is the least of its two sides, and a corner that gives length up on one side leaves room for the smoothing on the other.
    std::array<float, kMaxCorners> kept;
    kept.fill(1.0F);
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t next = (index + 1) % count;
        const float side = Vec2::distance(bends[index].position, bends[next].position);
        const float wanted = roundings[index].cut + roundings[next].cut;
        if (wanted > side) {
            kept[index] = std::min(kept[index], side / wanted);
            kept[next] = std::min(kept[next], side / wanted);
        }
    }

    for (std::size_t index = 0; index < count; ++index) {
        roundings[index].radius *= kept[index];
        roundings[index].cut *= kept[index];
    }

    for (std::size_t index = 0; index < count; ++index) {
        Rounding& from = roundings[index];
        Rounding& to = roundings[(index + 1) % count];
        const float room = std::max(Vec2::distance(bends[index].position, bends[(index + 1) % count].position) - from.cut - to.cut, 0.0F);
        const float wanted = from.cut * from.smoothAfter + to.cut * to.smoothBefore;
        if (wanted > room) {
            from.smoothAfter *= room / wanted;
            to.smoothBefore *= room / wanted;
        }
    }
}

// The center of the arc lies its radius away from where the arc touches a side, square to that side, which holds for a corner that barely turns and for a sharp spike alike.
void RoundedPolygon2D::round(const Bend& bend, const Rounding& rounding, Outline& outline) {
    Corner corner{.vertex = bend.position, .first = static_cast<std::uint32_t>(outline.curves.size()), .convex = Vec2::cross(rounding.before, rounding.after) < 0.0F};
    if (rounding.cut > 0.0F) {
        const float turn = corner.convex ? 1.0F : -1.0F;
        const Vec2 arrivalNormal = rounding.before.getPerpendicular() * turn;
        const Vec2 departureNormal = rounding.after.getPerpendicular() * -turn;
        const Vec2 toCenter = rounding.after * rounding.cut - departureNormal * rounding.radius;
        const Vec2 inward = toCenter / toCenter.getLength();
        const Flank arrival = makeFlank(bend.position, rounding.before, rounding, rounding.smoothBefore, arrivalNormal, inward);
        const Flank departure = makeFlank(bend.position, rounding.after, rounding, rounding.smoothAfter, departureNormal, inward);
        if (rounding.smoothBefore > 0.0F) {
            outline.curves.push_back(arrival.curve);
        }

        addArc(bend.position + toCenter, rounding.radius, arrival, departure, outline.curves);
        if (rounding.smoothAfter > 0.0F) {
            const Curve& curve = departure.curve;
            outline.curves.push_back({.start = curve.end, .first = curve.second, .second = curve.first, .end = curve.start});
        }
    }

    corner.count = static_cast<std::uint32_t>(outline.curves.size()) - corner.first;
    outline.corners.push_back(corner);
}

// A flank leaves the side at the length of its arc and of its smoothing from the vertex and meets the arc where the smoothing moved the end of the arc toward its middle, on the tangent of the arc there, so neither end has a kink. That tangent crosses the side as far from the touching point as from the end, which places both without the center, since the center of a corner that barely turns lies too far away for the precision of a float.
RoundedPolygon2D::Flank RoundedPolygon2D::makeFlank(Vec2 vertex, Vec2 side, const Rounding& rounding, float smoothing, Vec2 normal, Vec2 inward) noexcept {
    const float height = -Vec2::dot(normal, inward);
    const Vec2 toward = Vec2::lerp(normal, inward * -height, smoothing);
    const Vec2 outward = toward / toward.getLength();
    const float cosine = Vec2::dot(normal, outward);
    const float sine = -Vec2::dot(side, outward);
    const float reach = rounding.radius * sine / (1.0F + cosine);
    const Vec2 start = vertex + side * (rounding.cut * (1.0F + smoothing));
    const Vec2 crossing = vertex + side * (rounding.cut - reach);
    const Vec2 end = crossing - (side * cosine + normal * sine) * reach;
    return {.curve = {.start = start, .first = (start + crossing * 2.0F) / 3.0F, .second = crossing, .end = end}, .outward = outward};
}

void RoundedPolygon2D::addArc(Vec2 center, float radius, const Flank& arrival, const Flank& departure, std::vector<Curve>& curves) {
    const float sweep = Math::atan2(Vec2::cross(arrival.outward, departure.outward), Vec2::dot(arrival.outward, departure.outward));
    if (std::fabs(sweep) <= kLeastTurn) {
        return;
    }

    // An arc of a quarter turn or less lies within three ten-thousandths of its radius of one cubic curve.
    const int parts = std::max(1, static_cast<int>(std::ceil(std::fabs(sweep) / Math::kHalfPi - kLeastTurn)));
    const float step = sweep / static_cast<float>(parts);
    const float half = step * 0.5F;
    const float reach = 4.0F / 3.0F * (1.0F - Math::cos(half)) / Math::sin(half);
    Vec2 spoke = arrival.outward * radius;
    Vec2 from = arrival.curve.end;
    for (int part = 0; part < parts; ++part) {
        const bool last = part + 1 == parts;
        const Vec2 next = last ? departure.outward * radius : spoke.rotated(step);
        const Vec2 to = last ? departure.curve.end : center + next;
        curves.push_back({.start = from, .first = from + spoke.getPerpendicular() * reach, .second = to - next.getPerpendicular() * reach, .end = to});
        spoke = next;
        from = to;
    }
}

} // namespace haylen::math
