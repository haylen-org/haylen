#include "graphics/SvgDocument.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <new>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

#include "math/CurveFlattener.hpp"

#include <nanosvg.h>
#include <nanosvgrast.h>

namespace haylen::graphics {

SvgDocument::SvgDocument(std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> parsed, math::Vec2 documentSize) noexcept : VectorImageResource(documentSize), document(std::move(parsed)) {}

// The rasterizer of nanosvg spreads the colors of the edges into the transparent pixels around them as it turns its premultiplied pixels into straight ones.
Image SvgDocument::rasterize(float scale) const {
    const auto [width, height] = VectorImage::getRasterSize(getSize(), scale);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    const std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> rasterizer(nsvgCreateRasterizer(), &nsvgDeleteRasterizer);
    if (!rasterizer) {
        throw std::bad_alloc();
    }

    nsvgRasterize(rasterizer.get(), document.get(), 0.0F, 0.0F, scale, pixels.data(), width, height, width * 4);
    return {width, height, std::move(pixels)};
}

// The shapes are cut from the last that paints to the first, so each keeps only what no later one covers.
std::vector<VectorImage::Area> SvgDocument::getAreas(float tolerance) const {
    const math::Vec2 extent = getSize();
    const float zoom = kCuttingSize / std::max(extent.x, extent.y);
    struct Piece {
        math::Color color;
        std::vector<math::Polygon2D::Outline> outlines;
    };

    std::vector<Piece> pieces;
    for (const NSVGshape* shape = document->shapes; shape != nullptr; shape = shape->next) {
        if ((shape->flags & NSVG_FLAGS_VISIBLE) == 0) {
            continue;
        }

        for (int step = 0; step < 3; ++step) {
            const int order = (shape->paintOrder >> (2 * step)) & 0x03;
            if (order == NSVG_PAINT_FILL && shape->fill.type != NSVG_PAINT_NONE) {
                pieces.push_back({.color = readPaint(shape->fill, shape->opacity), .outlines = fill(*shape, zoom, tolerance)});
            } else if (order == NSVG_PAINT_STROKE && shape->stroke.type != NSVG_PAINT_NONE && shape->strokeWidth > 0.0F) {
                pieces.push_back({.color = readPaint(shape->stroke, shape->opacity), .outlines = stroke(*shape, zoom, tolerance)});
            }
        }
    }

    std::vector<math::Polygon2D::Outline> covered;
    for (std::size_t index = pieces.size(); index-- > 0;) {
        Piece& piece = pieces[index];
        if (piece.color.a <= 0.0F) {
            piece.outlines.clear();
            continue;
        }

        std::vector<math::Polygon2D::Outline> joined = math::Polygon2D::unite(covered, piece.outlines);
        piece.outlines = math::Polygon2D::subtract(piece.outlines, covered);
        covered = std::move(joined);
    }

    // The areas keep the order in which their colors first paint.
    std::vector<VectorImage::Area> areas;
    for (Piece& piece : pieces) {
        const auto found = std::ranges::find(areas, piece.color, &VectorImage::Area::color);
        VectorImage::Area& area = found != areas.end() ? *found : areas.emplace_back(VectorImage::Area{.color = piece.color, .outlines = {}});
        std::ranges::move(piece.outlines, std::back_inserter(area.outlines));
    }

    const math::Polygon2D::Outline frame{{0.0F, 0.0F}, {extent.x * zoom, 0.0F}, {extent.x * zoom, extent.y * zoom}, {0.0F, extent.y * zoom}};
    for (VectorImage::Area& area : areas) {
        area.outlines = math::Polygon2D::intersect(area.outlines, std::span(&frame, 1));
        for (math::Polygon2D::Outline& outline : area.outlines) {
            for (math::Vec2& point : outline) {
                point = point / zoom;
            }
        }
    }

    std::erase_if(areas, [](const VectorImage::Area& area) { return area.outlines.empty(); });
    return areas;
}

// A gradient takes the mean of its colors along the way from its start to its end.
math::Color SvgDocument::readPaint(const NSVGpaint& paint, float opacity) noexcept {
    if (paint.type == NSVG_PAINT_COLOR) {
        math::Color color = readColor(paint.color);
        color.a *= opacity;
        return color;
    }

    const std::span<const NSVGgradientStop> stops(paint.gradient->stops, static_cast<std::size_t>(paint.gradient->nstops));
    math::Color mean{0.0F, 0.0F, 0.0F, 0.0F};
    // clang-format off
    const auto add = [&mean](math::Color color, float share) {
        mean = {mean.r + color.r * share, mean.g + color.g * share, mean.b + color.b * share, mean.a + color.a * share};
    };
    // clang-format on
    add(readColor(stops.front().color), stops.front().offset);
    for (std::size_t index = 0; index + 1 < stops.size(); ++index) {
        const float share = (stops[index + 1].offset - stops[index].offset) * 0.5F;
        add(readColor(stops[index].color), share);
        add(readColor(stops[index + 1].color), share);
    }

    add(readColor(stops.back().color), 1.0F - stops.back().offset);
    mean.a *= opacity;
    return mean;
}

// The colors of nanosvg hold their red in the lowest byte.
math::Color SvgDocument::readColor(std::uint32_t packed) noexcept {
    const auto channel = [packed](std::uint32_t shift) { return static_cast<float>((packed >> shift) & 0xFFU) / 255.0F; };
    return {channel(0), channel(8), channel(16), channel(24)};
}

// The points of a path are its start and three for each cubic curve after it.
std::vector<math::Vec2> SvgDocument::readPath(const NSVGpath& path, float zoom, float tolerance) {
    const std::span<const float> values(path.pts, static_cast<std::size_t>(path.npts) * 2U);
    const auto getPoint = [&](std::size_t index) { return math::Vec2{values[index * 2], values[index * 2 + 1]} * zoom; };
    std::vector<math::Vec2> points{getPoint(0)};
    for (std::size_t index = 0; index + 3 < static_cast<std::size_t>(path.npts); index += 3) {
        math::CurveFlattener::appendCubic(getPoint(index), getPoint(index + 1), getPoint(index + 2), getPoint(index + 3), tolerance * zoom, points);
    }

    if (path.closed != 0 && points.size() > 1 && points.back() == points.front()) {
        points.pop_back();
    }

    return points;
}

std::vector<math::Polygon2D::Outline> SvgDocument::fill(const NSVGshape& shape, float zoom, float tolerance) {
    std::vector<math::Polygon2D::Outline> outlines;
    for (const NSVGpath* path = shape.paths; path != nullptr; path = path->next) {
        outlines.push_back(readPath(*path, zoom, tolerance));
    }

    return math::Polygon2D::resolve(outlines, shape.fillRule == NSVG_FILLRULE_EVENODD ? math::Polygon2D::FillRule::EvenOdd : math::Polygon2D::FillRule::NonZero);
}

std::vector<math::Polygon2D::Outline> SvgDocument::stroke(const NSVGshape& shape, float zoom, float tolerance) {
    math::Polygon2D::Stroke options{.width = shape.strokeWidth * zoom, .miterLimit = shape.miterLimit};
    switch (shape.strokeLineJoin) {
    case NSVG_JOIN_ROUND:
        options.join = math::Polygon2D::Join::Round;
        break;
    case NSVG_JOIN_BEVEL:
        options.join = math::Polygon2D::Join::Bevel;
        break;
    default:
        break;
    }

    switch (shape.strokeLineCap) {
    case NSVG_CAP_ROUND:
        options.cap = math::Polygon2D::Cap::Round;
        break;
    case NSVG_CAP_SQUARE:
        options.cap = math::Polygon2D::Cap::Square;
        break;
    default:
        break;
    }

    // Dashes shorter than the tolerance look like a whole line, which also bounds how many a line takes.
    const std::span<const float> lengths(shape.strokeDashArray, static_cast<std::size_t>(shape.strokeDashCount));
    const bool dashed = std::accumulate(lengths.begin(), lengths.end(), 0.0F) > tolerance;
    std::vector<math::Polygon2D::Outline> open;
    std::vector<math::Polygon2D::Outline> closed;
    for (const NSVGpath* path = shape.paths; path != nullptr; path = path->next) {
        std::vector<math::Vec2> line = readPath(*path, zoom, tolerance);
        if (dashed) {
            if (path->closed != 0) {
                line.push_back(line.front());
            }
            appendDashes(line, shape, zoom, open);
        } else {
            (path->closed != 0 ? closed : open).push_back(std::move(line));
        }
    }

    std::vector<math::Polygon2D::Outline> lines = math::Polygon2D::stroke(open, options);
    options.closed = true;
    return math::Polygon2D::unite(lines, math::Polygon2D::stroke(closed, options));
}

// The lengths alternate between a dash and a gap, start over after the last one and begin at the offset.
void SvgDocument::appendDashes(const std::vector<math::Vec2>& line, const NSVGshape& shape, float zoom, std::vector<math::Polygon2D::Outline>& dashes) {
    const std::span<const float> lengths(shape.strokeDashArray, static_cast<std::size_t>(shape.strokeDashCount));
    const float total = std::accumulate(lengths.begin(), lengths.end(), 0.0F) * (lengths.size() % 2 == 1 ? 2.0F : 1.0F);
    float offset = std::fmod(shape.strokeDashOffset, total);
    offset = offset < 0.0F ? offset + total : offset;
    std::size_t step = 0;
    while (offset > lengths[step % lengths.size()]) {
        offset -= lengths[step % lengths.size()];
        ++step;
    }

    float left = (lengths[step % lengths.size()] - offset) * zoom;
    math::Polygon2D::Outline dash{line.front()};
    for (std::size_t index = 0; index + 1 < line.size(); ++index) {
        math::Vec2 from = line[index];
        const math::Vec2 to = line[index + 1];
        float rest = (to - from).getLength();
        while (rest > left) {
            from = from + (to - from) * (left / rest);
            rest -= left;
            dash.push_back(from);
            if (step % 2 == 0) {
                dashes.push_back(std::move(dash));
            }

            dash = {from};
            ++step;
            left = lengths[step % lengths.size()] * zoom;
        }

        left -= rest;
        dash.push_back(to);
    }

    if (step % 2 == 0) {
        dashes.push_back(std::move(dash));
    }
}

} // namespace haylen::graphics
