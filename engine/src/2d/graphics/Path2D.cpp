#include "haylen/2d/graphics/Path2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "2d/graphics/PathBounds2D.hpp"
#include "2d/graphics/PathTessellation2D.hpp"
#include "haylen/math/Math.hpp"
#include "math/CurveFlattener.hpp"

namespace haylen::graphics2d {

// Collects the lines of the outlines of a path as it walks its commands, where an outline starts at a move, at its first point for an arc, and otherwise at the point the command continues from.
class Path2D::Flattener final {
  public:
    Flattener(float limit, Outlines& target) : tolerance(limit), outlines(target) {}

    void moveTo(math::Vec2 point) {
        finish(false);
        from = point;
        begin();
    }

    void lineTo(math::Vec2 point) {
        begin();
        add(point);
    }

    void quadraticTo(math::Vec2 control, math::Vec2 point) {
        begin();
        math::CurveFlattener::appendQuadratic(from, control, point, tolerance, outlines.points);
        from = point;
    }

    void cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 point) {
        begin();
        math::CurveFlattener::appendCubic(from, first, second, point, tolerance, outlines.points);
        from = point;
    }

    // Every step of an arc turns by the angle whose chord strays from the circle by the tolerance. An arc of whole turns ends exactly at its first point, since an end that the rounding of its angle moved past that point would close with an edge that runs back over the first one.
    void arc(const Arc& part) {
        const math::Vec2 first = getPoint(part, part.startAngle);
        if (!active) {
            from = first;
        }

        begin();
        add(first);

        const float share = part.radius > 0.0F ? std::min(tolerance / part.radius, 1.0F) : 1.0F;
        const int count = math::CurveFlattener::getSteps(std::fabs(part.sweep) / (2.0F * std::acos(1.0F - share)));
        for (int step = 1; step < count; ++step) {
            add(getPoint(part, part.startAngle + part.sweep * static_cast<float>(step) / static_cast<float>(count)));
        }

        const bool turnsWhole = std::fabs(part.sweep) > math::Math::kPi && std::fabs(std::remainder(part.sweep, math::Math::kTau)) < kTurnRounding;
        add(turnsWhole ? first : getPoint(part, part.startAngle + part.sweep));
    }

    // A closed outline drops its last point when it returns to the first, and the next line starts from the first point again.
    void close() {
        const math::Vec2 origin = outlines.points[opening];
        finish(true);
        from = origin;
    }

    // Keeps the open outline when it has a line, and drops it otherwise.
    void finish(bool closes) {
        if (!active) {
            return;
        }

        active = false;
        std::vector<math::Vec2>& line = outlines.points;
        if (closes && line.size() - opening > 2 && line.back() == line[opening]) {
            line.pop_back();
        }

        const std::size_t count = line.size() - opening;
        if (count < 2) {
            line.resize(opening);
            return;
        }

        outlines.counts.push_back(static_cast<std::uint32_t>(count));
        outlines.closed.push_back(closes ? 1U : 0U);
    }

  private:
    // How far in radians a sweep may stray from whole turns by the rounding of the angles that an app takes it from.
    static constexpr float kTurnRounding = 1.0e-5F;

    [[nodiscard]] static math::Vec2 getPoint(const Arc& arc, float angle) noexcept {
        return arc.center + math::Vec2{std::cos(angle), std::sin(angle)} * arc.radius;
    }

    void begin() {
        if (active) {
            return;
        }

        active = true;
        opening = outlines.points.size();
        outlines.points.push_back(from);
    }

    void add(math::Vec2 point) {
        if (point != outlines.points.back()) {
            outlines.points.push_back(point);
        }

        from = point;
    }

    float tolerance = 1.0F;
    Outlines& outlines;
    math::Vec2 from{};
    std::size_t opening = 0;
    bool active = false;
};

Path2D::Path2D() : tessellation(std::make_unique<PathTessellation2D>()) {}

Path2D::~Path2D() = default;

Path2D::Path2D(const Path2D& other) : verbs(other.verbs), points(other.points), arcs(other.arcs), hasCurrent(other.hasCurrent), open(other.open), tessellation(std::make_unique<PathTessellation2D>()) {}

// The tessellation stays with the path it belongs to, and builds again on its next draw only if the commands it takes differ.
Path2D& Path2D::operator=(const Path2D& other) {
    verbs = other.verbs;
    points = other.points;
    arcs = other.arcs;
    hasCurrent = other.hasCurrent;
    open = other.open;
    return *this;
}

void Path2D::requireFinite(math::Vec2 point) {
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        throw std::invalid_argument("A path takes finite coordinates.");
    }
}

void Path2D::requireCurrent() const {
    if (!hasCurrent) {
        throw std::logic_error("A path has no point to continue from, so \"moveTo\" comes before its first line or curve.");
    }
}

void Path2D::moveTo(math::Vec2 point) {
    requireFinite(point);
    verbs.push_back(Verb::Move);
    points.push_back(point);
    hasCurrent = true;
    open = true;
}

void Path2D::lineTo(math::Vec2 point) {
    requireFinite(point);
    requireCurrent();
    verbs.push_back(Verb::Line);
    points.push_back(point);
    open = true;
}

void Path2D::quadraticTo(math::Vec2 control, math::Vec2 point) {
    requireFinite(control);
    requireFinite(point);
    requireCurrent();
    verbs.push_back(Verb::Quadratic);
    points.insert(points.end(), {control, point});
    open = true;
}

void Path2D::cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 point) {
    requireFinite(first);
    requireFinite(second);
    requireFinite(point);
    requireCurrent();
    verbs.push_back(Verb::Cubic);
    points.insert(points.end(), {first, second, point});
    open = true;
}

void Path2D::arc(math::Vec2 center, float radius, float startAngle, float sweep) {
    requireFinite(center);

    if (!(radius >= 0.0F) || !std::isfinite(radius) || !std::isfinite(startAngle) || !std::isfinite(sweep)) {
        throw std::invalid_argument("An arc of a path takes a finite radius of zero or more and finite angles.");
    }

    verbs.push_back(Verb::Arc);
    arcs.push_back({.center = center, .radius = radius, .startAngle = startAngle, .sweep = sweep});

    hasCurrent = true;
    open = true;
}

void Path2D::close() {
    if (!open) {
        throw std::logic_error("A path closes only an outline it has open, so \"close\" follows a move, a line, a curve or an arc.");
    }

    verbs.push_back(Verb::Close);
    open = false;
}

void Path2D::clear() noexcept {
    verbs.clear();
    points.clear();
    arcs.clear();
    hasCurrent = false;
    open = false;
}

math::Rect2D Path2D::getBounds() const {
    return PathBounds2D::measure(*this);
}

void Path2D::flatten(float tolerance, Outlines& outlines) const {
    if (!(tolerance > 0.0F) || !std::isfinite(tolerance)) {
        throw std::invalid_argument("A path flattens within a positive and finite tolerance.");
    }

    outlines.points.clear();
    outlines.counts.clear();
    outlines.closed.clear();

    Flattener flattener(tolerance, outlines);
    std::size_t point = 0;
    std::size_t arc = 0;
    for (const Verb verb : verbs) {
        switch (verb) {
        case Verb::Move:
            flattener.moveTo(points[point++]);
            break;
        case Verb::Line:
            flattener.lineTo(points[point++]);
            break;
        case Verb::Quadratic:
            flattener.quadraticTo(points[point], points[point + 1]);
            point += 2;
            break;
        case Verb::Cubic:
            flattener.cubicTo(points[point], points[point + 1], points[point + 2]);
            point += 3;
            break;
        case Verb::Arc:
            flattener.arc(arcs[arc++]);
            break;
        case Verb::Close:
            flattener.close();
            break;
        }
    }

    flattener.finish(false);
}

} // namespace haylen::graphics2d
