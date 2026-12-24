#include "text/DistanceField.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include <core/Shape.h>

#include "haylen/platform/BoundaryGuard.hpp"
#include "math/CurveFlattener.hpp"
#include "math/HalfFloat.hpp"
#include "text/FontFile.hpp"
#include "text/OutlineDistances.hpp"

namespace haylen::text {

// The functions never change once made, so every thread shares them for as long as the process runs.
hb_draw_funcs_t* DistanceField::getOutlineFuncs() {
    static hb_draw_funcs_t* const funcs = makeOutlineFuncs();
    return funcs;
}

hb_draw_funcs_t* DistanceField::makeOutlineFuncs() {
    hb_draw_funcs_t* funcs = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(funcs, &moveTo, nullptr, nullptr);
    hb_draw_funcs_set_line_to_func(funcs, &lineTo, nullptr, nullptr);
    hb_draw_funcs_set_quadratic_to_func(funcs, &quadraticTo, nullptr, nullptr);
    hb_draw_funcs_set_cubic_to_func(funcs, &cubicTo, nullptr, nullptr);
    hb_draw_funcs_make_immutable(funcs);
    return funcs;
}

// A move starts a contour, unless the contour before it has no edge yet, and HarfBuzz closes every contour with a line back to its start.
void DistanceField::moveTo(hb_draw_funcs_t*, void* outline, hb_draw_state_t*, float toX, float toY, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& reading = *static_cast<Outline*>(outline);
        if (reading.contour == nullptr || !reading.contour->edges.empty()) {
            reading.contour = &reading.shape.addContour();
        }

        reading.penX = toX * reading.scale;
        reading.penY = -toY * reading.scale;
    });
    // clang-format on
}

void DistanceField::lineTo(hb_draw_funcs_t*, void* outline, hb_draw_state_t*, float toX, float toY, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& reading = *static_cast<Outline*>(outline);
        const msdfgen::Point2 pen(reading.penX, reading.penY);
        const msdfgen::Point2 end(toX * reading.scale, -toY * reading.scale);
        if (end != pen) {
            reading.contour->addEdge(msdfgen::EdgeHolder(pen, end));
        }

        reading.penX = end.x;
        reading.penY = end.y;
    });
    // clang-format on
}

void DistanceField::quadraticTo(hb_draw_funcs_t*, void* outline, hb_draw_state_t*, float controlX, float controlY, float toX, float toY, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& reading = *static_cast<Outline*>(outline);
        const msdfgen::Point2 control(controlX * reading.scale, -controlY * reading.scale);
        const msdfgen::Point2 end(toX * reading.scale, -toY * reading.scale);
        reading.contour->addEdge(msdfgen::EdgeHolder(msdfgen::Point2(reading.penX, reading.penY), control, end));
        reading.penX = end.x;
        reading.penY = end.y;
    });
    // clang-format on
}

void DistanceField::cubicTo(hb_draw_funcs_t*, void* outline, hb_draw_state_t*, float firstX, float firstY, float secondX, float secondY, float toX, float toY, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& reading = *static_cast<Outline*>(outline);
        const msdfgen::Point2 first(firstX * reading.scale, -firstY * reading.scale);
        const msdfgen::Point2 second(secondX * reading.scale, -secondY * reading.scale);
        const msdfgen::Point2 end(toX * reading.scale, -toY * reading.scale);
        const msdfgen::Point2 pen(reading.penX, reading.penY);
        // The holder takes a cubic curve whose two control points are one for a straight line, so such a curve is made as it is.
        reading.contour->addEdge(first == second ? msdfgen::EdgeHolder(std::make_unique<msdfgen::CubicSegment>(pen, first, second, end).release()) : msdfgen::EdgeHolder(pen, first, second, end));
        reading.penX = end.x;
        reading.penY = end.y;
    });
    // clang-format on
}

// The outline in pixels, with y pointing down like the rows of the field. Lines, quadratic curves and cubic curves keep their exact shape.
msdfgen::Shape DistanceField::readShape(const FontFile& font, std::uint32_t glyph, float scale) {
    msdfgen::Shape shape;
    Outline outline{.shape = shape, .scale = scale};
    hb_font_draw_glyph(&font.getFont(), glyph, getOutlineFuncs(), &outline);

    if (!shape.contours.empty() && shape.contours.back().edges.empty()) {
        shape.contours.pop_back();
    }

    return shape;
}

// TrueType and CFF outlines wind their contours in opposite directions, which the sign of the area of the outline tells.
msdfgen::Shape DistanceField::readFilledShape(const FontFile& font, std::uint32_t glyph, float scale) {
    msdfgen::Shape shape = readShape(font, glyph, scale);
    shape.normalize();
    if (fillsBackward(shape)) {
        for (msdfgen::Contour& outline : shape.contours) {
            outline.reverse();
        }
    }

    return shape;
}

// The box of the outline rounds out to whole pixels, with y pointing down.
std::optional<DistanceField> DistanceField::measure(const FontFile& font, std::uint32_t glyph, float scale, int spread) {
    const std::optional<hb_glyph_extents_t> extents = font.getExtents(glyph);
    if (!extents) {
        return std::nullopt;
    }

    const auto left = static_cast<int>(std::floor(static_cast<float>(extents->x_bearing) * scale));
    const auto top = static_cast<int>(std::floor(static_cast<float>(-extents->y_bearing) * scale));
    const auto right = static_cast<int>(std::ceil(static_cast<float>(extents->x_bearing + extents->width) * scale));
    const auto bottom = static_cast<int>(std::ceil(static_cast<float>(-(extents->y_bearing + extents->height)) * scale));
    if (left == right || top == bottom) {
        return std::nullopt;
    }

    return DistanceField{.width = right - left + spread * 2, .height = bottom - top + spread * 2, .offsetX = left - spread, .offsetY = top - spread};
}

std::optional<DistanceField> DistanceField::build(const FontFile& font, std::uint32_t glyph, float scale, int spread) {
    std::optional<DistanceField> field = measure(font, glyph, scale, spread);
    if (field) {
        field->distances.resize(static_cast<std::size_t>(field->width) * static_cast<std::size_t>(field->height));
        write(font, glyph, scale, spread, *field, field->distances, field->width);
    }

    return field;
}

// Each pixel samples its center, and distances across twice the spread fill the range from 0 to 1.
void DistanceField::write(const FontFile& font, std::uint32_t glyph, float scale, int spread, const DistanceField& box, std::span<std::uint16_t> image, int rowPixels) {
    const msdfgen::Shape shape = readFilledShape(font, glyph, scale);
    std::vector<float> samples(static_cast<std::size_t>(box.width) * static_cast<std::size_t>(box.height));
    if (!shape.contours.empty()) {
        OutlineDistances(shape, spread).write(samples, box.width, box.height, box.offsetX, box.offsetY);
    }

    const std::span<const float> rows(samples);
    for (int row = 0; row < box.height; ++row) {
        const std::span<const float> from = rows.subspan(static_cast<std::size_t>(row) * static_cast<std::size_t>(box.width), static_cast<std::size_t>(box.width));
        const std::span<std::uint16_t> to = image.subspan(static_cast<std::size_t>(row) * static_cast<std::size_t>(rowPixels), from.size());
        std::ranges::transform(from, to.begin(), [](float distance) { return math::HalfFloat::fromFloat(std::clamp(distance, 0.0F, 1.0F)); });
    }
}

std::size_t DistanceField::countEdges(const FontFile& font, std::uint32_t glyph) {
    return static_cast<std::size_t>(readShape(font, glyph, 1.0F).edgeCount());
}

float DistanceField::measureHole(const FontFile& font, std::uint32_t glyph, float scale) {
    const msdfgen::Shape shape = readFilledShape(font, glyph, scale);
    if (shape.contours.empty()) {
        return 0.0F;
    }

    const msdfgen::Shape::Bounds bounds = shape.getBounds();
    const double middle = OutlineDistances(shape, 1).measure({(bounds.l + bounds.r) * 0.5, (bounds.b + bounds.t) * 0.5});
    return middle < 0.0 ? static_cast<float>(middle * -2.0) : 0.0F;
}

math::Vec2 DistanceField::toVec2(const msdfgen::Vector2& point) noexcept {
    return {static_cast<float>(point.x), static_cast<float>(point.y)};
}

std::vector<std::vector<math::Vec2>> DistanceField::readOutlines(const FontFile& font, std::uint32_t glyph, float scale, float tolerance) {
    const msdfgen::Shape shape = readShape(font, glyph, scale);
    const bool backward = fillsBackward(shape);
    std::vector<std::vector<math::Vec2>> outlines;
    outlines.reserve(shape.contours.size());
    for (const msdfgen::Contour& contour : shape.contours) {
        std::vector<math::Vec2> points{toVec2(contour.edges.front()->point(0.0))};
        for (const msdfgen::EdgeHolder& edge : contour.edges) {
            const msdfgen::Point2* controls = edge->controlPoints();
            const math::Vec2 start = toVec2(controls[0]);
            switch (edge->type()) {
            case msdfgen::QuadraticSegment::EDGE_TYPE:
                math::CurveFlattener::appendQuadratic(start, toVec2(controls[1]), toVec2(controls[2]), tolerance, points);
                break;
            case msdfgen::CubicSegment::EDGE_TYPE:
                math::CurveFlattener::appendCubic(start, toVec2(controls[1]), toVec2(controls[2]), toVec2(controls[3]), tolerance, points);
                break;
            default:
                points.push_back(toVec2(controls[1]));
                break;
            }
        }

        // The last point closes the outline where it started.
        if (points.back() == points.front()) {
            points.pop_back();
        }

        if (points.size() > 2) {
            if (!backward) {
                std::ranges::reverse(points);
            }

            outlines.push_back(std::move(points));
        }
    }

    return outlines;
}

// The outer contours of a glyph enclose more than the holes inside them, so the sign of the summed area tells the way it fills, which the nearest edge of a point outside the glyph cannot when that edge ends in a corner. Each edge counts through points along its curve.
bool DistanceField::fillsBackward(const msdfgen::Shape& shape) {
    double area = 0.0;
    for (const msdfgen::Contour& contour : shape.contours) {
        for (const msdfgen::EdgeHolder& edge : contour.edges) {
            msdfgen::Point2 from = edge->point(0.0);
            for (int step = 1; step <= kAreaSteps; ++step) {
                const msdfgen::Point2 to = edge->point(static_cast<double>(step) / kAreaSteps);
                area += (to.x - from.x) * (to.y + from.y);
                from = to;
            }
        }
    }

    return area < 0.0;
}

} // namespace haylen::text
