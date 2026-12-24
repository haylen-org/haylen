#include "2d/graphics/PathBounds2D.hpp"

#include <cmath>
#include <cstddef>
#include <span>

#include "haylen/math/Math.hpp"

namespace haylen::graphics2d {

math::Rect2D PathBounds2D::measure(const Path2D& path) {
    PathBounds2D bounds;
    std::span<const math::Vec2> points = path.getPoints();
    std::span<const Path2D::Arc> arcs = path.getArcs();
    for (const Path2D::Verb verb : path.getVerbs()) {
        std::size_t taken = 0;
        switch (verb) {
        case Path2D::Verb::Move:
            bounds.moveTo(points[0]);
            taken = 1;
            break;
        case Path2D::Verb::Line:
            bounds.lineTo(points[0]);
            taken = 1;
            break;
        case Path2D::Verb::Quadratic:
            bounds.quadraticTo(points[0], points[1]);
            taken = 2;
            break;
        case Path2D::Verb::Cubic:
            bounds.cubicTo(points[0], points[1], points[2]);
            taken = 3;
            break;
        case Path2D::Verb::Arc:
            bounds.arc(arcs.front());
            arcs = arcs.subspan(1);
            break;
        case Path2D::Verb::Close:
            bounds.close();
            break;
        }

        points = points.subspan(taken);
    }

    return bounds.found ? math::Rect2D::fromMinMax(bounds.low, bounds.high) : math::Rect2D{};
}

void PathBounds2D::moveTo(math::Vec2 point) noexcept {
    from = point;
    origin = point;
    open = true;
}

void PathBounds2D::lineTo(math::Vec2 point) noexcept {
    begin();
    add(from);
    add(point);
    from = point;
}

// A quadratic curve is the cubic curve whose controls lie two thirds of the way to its control.
void PathBounds2D::quadraticTo(math::Vec2 control, math::Vec2 point) noexcept {
    constexpr float kShare = 2.0F / 3.0F;
    cubicTo(math::Vec2::lerp(from, control, kShare), math::Vec2::lerp(point, control, kShare), point);
}

void PathBounds2D::cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 point) noexcept {
    begin();
    add(from);
    add(point);
    const Cubic curve{from, first, second, point};
    addTurns(curve, {from.x, first.x, second.x, point.x});
    addTurns(curve, {from.y, first.y, second.y, point.y});
    from = point;
}

// An arc reaches furthest at its ends and where it passes an axis of its circle, at most four times before it turns whole.
void PathBounds2D::arc(const Path2D::Arc& part) noexcept {
    constexpr double kQuarter = math::Math::kHalfPi;
    constexpr std::array<math::Vec2, 4> kAxes{{{1.0F, 0.0F}, {0.0F, 1.0F}, {-1.0F, 0.0F}, {0.0F, -1.0F}}};
    const double start = part.startAngle;
    const double end = start + part.sweep;
    const math::Vec2 first = part.center + math::Vec2{std::cos(part.startAngle), std::sin(part.startAngle)} * part.radius;
    if (open) {
        add(from);
    } else {
        from = first;
        begin();
    }

    add(first);
    if (std::fabs(part.sweep) >= math::Math::kTau) {
        for (const math::Vec2 axis : kAxes) {
            add(part.center + axis * part.radius);
        }
    } else {
        const double lowest = std::ceil(std::fmin(start, end) / kQuarter);
        const double highest = std::fmax(start, end) / kQuarter;
        for (int step = 0; step < 4 && lowest + step <= highest; ++step) {
            const auto axis = static_cast<int>(std::fmod(lowest + step, 4.0));
            add(part.center + kAxes[static_cast<std::size_t>((axis + 4) % 4)] * part.radius);
        }
    }

    const auto last = static_cast<float>(end);
    from = part.center + math::Vec2{std::cos(last), std::sin(last)} * part.radius;
    add(from);
}

void PathBounds2D::close() noexcept {
    from = origin;
    open = false;
}

void PathBounds2D::begin() noexcept {
    if (!open) {
        origin = from;
        open = true;
    }
}

void PathBounds2D::add(math::Vec2 point) noexcept {
    low = found ? math::Vec2::min(low, point) : point;
    high = found ? math::Vec2::max(high, point) : point;
    found = true;
}

// The coordinate turns where its derivative `a * t * t + b * t + c` is zero, whose roots come from the sum that never cancels.
void PathBounds2D::addTurns(const Cubic& curve, const std::array<double, 4>& values) noexcept {
    const double a = 3.0 * (values[1] - values[2]) + values[3] - values[0];
    const double b = 2.0 * (values[0] - 2.0 * values[1] + values[2]);
    const double c = values[1] - values[0];
    const double inside = b * b - 4.0 * a * c;
    if (!(inside >= 0.0)) {
        return;
    }

    const double sum = -0.5 * (b + std::copysign(std::sqrt(inside), b));
    addAt(curve, sum, a);
    addAt(curve, c, sum);
}

void PathBounds2D::addAt(const Cubic& curve, double numerator, double denominator) noexcept {
    const double share = denominator == 0.0 ? 0.0 : numerator / denominator;
    if (!(share > 0.0 && share < 1.0)) {
        return;
    }

    const auto t = static_cast<float>(share);
    const float rest = 1.0F - t;
    add(curve[0] * (rest * rest * rest) + curve[1] * (3.0F * rest * rest * t) + curve[2] * (3.0F * rest * t * t) + curve[3] * (t * t * t));
}

} // namespace haylen::graphics2d
