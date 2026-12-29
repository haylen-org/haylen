#include "haylen/2d/physics/Terrain2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/MarchingSquares.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"

namespace haylen::physics2d {

Terrain2D::Terrain2D(PhysicsWorld2D& owner, const Options& settings) : world(owner), options(settings) {
    ValueValidator2D::checkFinite({settings.cellSize, settings.position.x, settings.position.y, settings.simplifyTolerance}, kFiniteMessage);
    if (settings.columns < 2 || settings.rows < 2 || settings.cellSize <= 0.0F || settings.chunkSize < 1 || settings.simplifyTolerance < 0.0F) {
        throw std::invalid_argument("A terrain needs at least 2 by 2 samples, a positive cell size and chunk size, and a tolerance of at least zero.");
    }

    if (static_cast<std::int64_t>(settings.columns) * settings.rows > kMaxSamples) {
        throw std::invalid_argument("A terrain holds at most " + std::to_string(kMaxSamples) + " samples.");
    }

    settings.material.validate();
    samples.assign(static_cast<std::size_t>(settings.columns) * static_cast<std::size_t>(settings.rows), 0);
    chunkColumns = (settings.columns - 2) / settings.chunkSize + 1;
    chunkRows = (settings.rows - 2) / settings.chunkSize + 1;
    chunks.resize(static_cast<std::size_t>(chunkColumns) * static_cast<std::size_t>(chunkRows));
}

Terrain2D::~Terrain2D() {
    for (Chunk& chunk : chunks) {
        chunk.body.destroy();
    }
}

math::Rect2D Terrain2D::getBounds() const noexcept {
    return {options.position.x, options.position.y, static_cast<float>(options.columns - 1) * options.cellSize, static_cast<float>(options.rows - 1) * options.cellSize};
}

void Terrain2D::setSamples(std::span<const std::uint8_t> values) {
    if (values.size() != samples.size()) {
        throw std::invalid_argument("The terrain needs one value per sample.");
    }

    std::copy(values.begin(), values.end(), samples.begin());
    markDirty({0, 0, options.columns - 1, options.rows - 1});
}

std::uint8_t Terrain2D::getSample(int column, int row) const {
    if (column < 0 || row < 0 || column >= options.columns || row >= options.rows) {
        throw std::out_of_range("The sample is outside the terrain.");
    }

    return samples[static_cast<std::size_t>(row) * static_cast<std::size_t>(options.columns) + static_cast<std::size_t>(column)];
}

bool Terrain2D::isSolid(math::Vec2 point) const noexcept {
    const math::Vec2 local = (point - options.position) / options.cellSize;
    const bool inside = local.x >= 0.0F && local.y >= 0.0F && local.x <= static_cast<float>(options.columns - 1) && local.y <= static_cast<float>(options.rows - 1);
    if (!inside) {
        return false;
    }

    const int column = std::min(static_cast<int>(local.x), options.columns - 2);
    const int row = std::min(static_cast<int>(local.y), options.rows - 2);
    const float across = local.x - static_cast<float>(column);
    const float down = local.y - static_cast<float>(row);
    const auto at = [this](int x, int y) { return static_cast<float>(samples[static_cast<std::size_t>(y) * static_cast<std::size_t>(options.columns) + static_cast<std::size_t>(x)]); };
    const float top = math::Math::lerp(at(column, row), at(column + 1, row), across);
    const float bottom = math::Math::lerp(at(column, row + 1), at(column + 1, row + 1), across);
    return math::Math::lerp(top, bottom, down) >= 127.5F;
}

Terrain2D::Span Terrain2D::spanAround(const math::Rect2D& area) const noexcept {
    const math::Rect2D grown = area.expanded(options.cellSize);
    // clang-format off
    const auto sample = [this](float position, float origin, int count, bool upward) {
        const float at = (position - origin) / options.cellSize;
        return static_cast<int>(std::clamp(upward ? std::ceil(at) : std::floor(at), 0.0F, static_cast<float>(count - 1)));
    };
    // clang-format on
    return {sample(grown.getLeft(), options.position.x, options.columns, false), sample(grown.getTop(), options.position.y, options.rows, false), sample(grown.getRight(), options.position.x, options.columns, true), sample(grown.getBottom(), options.position.y, options.rows, true)};
}

// A sample lies on the edge shared by two chunks when it sits on a multiple of the chunk size, so both chunks change.
void Terrain2D::markDirty(const Span& span) noexcept {
    const int size = options.chunkSize;
    const int firstChunkColumn = std::max(0, (std::max(0, span.firstColumn - 1)) / size);
    const int lastChunkColumn = std::min(chunkColumns - 1, span.lastColumn / size);
    const int firstChunkRow = std::max(0, (std::max(0, span.firstRow - 1)) / size);
    const int lastChunkRow = std::min(chunkRows - 1, span.lastRow / size);
    for (int chunkRow = firstChunkRow; chunkRow <= lastChunkRow; ++chunkRow) {
        for (int chunkColumn = firstChunkColumn; chunkColumn <= lastChunkColumn; ++chunkColumn) {
            chunks[static_cast<std::size_t>(chunkRow) * static_cast<std::size_t>(chunkColumns) + static_cast<std::size_t>(chunkColumn)].dirty = true;
        }
    }
}

// The coverage of a sample runs from 1 half a cell inside the shape to 0 half a cell outside, so the outline lands on the shape edge.
template <typename Distance> void Terrain2D::stamp(const math::Rect2D& area, bool adding, Distance&& signedDistance) {
    const Span span = spanAround(area);
    for (int row = span.firstRow; row <= span.lastRow; ++row) {
        for (int column = span.firstColumn; column <= span.lastColumn; ++column) {
            const math::Vec2 point = options.position + math::Vec2{static_cast<float>(column), static_cast<float>(row)} * options.cellSize;
            const float coverage = math::Math::saturate(0.5F - signedDistance(point) / options.cellSize);
            const auto value = static_cast<std::uint8_t>(std::lround(coverage * 255.0F));
            std::uint8_t& sample = samples[static_cast<std::size_t>(row) * static_cast<std::size_t>(options.columns) + static_cast<std::size_t>(column)];
            sample = adding ? std::max(sample, value) : std::min(sample, static_cast<std::uint8_t>(255 - value));
        }
    }

    markDirty(span);
}

float Terrain2D::distanceToPolygon(std::span<const math::Vec2> polygon, math::Vec2 point) noexcept {
    float nearest = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index < polygon.size(); ++index) {
        nearest = std::min(nearest, math::Geometry2D::distanceToSegment({polygon[index], polygon[(index + 1) % polygon.size()]}, point));
    }

    return math::Geometry2D::contains(polygon, point) ? -nearest : nearest;
}

void Terrain2D::stamp(const math::Circle2D& circle, bool adding) {
    ValueValidator2D::checkFinite({circle.center.x, circle.center.y, circle.radius}, kFiniteMessage);
    stamp(circle.getBounds(), adding, [&circle](math::Vec2 point) { return math::Vec2::distance(point, circle.center) - circle.radius; });
}

void Terrain2D::stamp(std::span<const math::Vec2> polygon, bool adding) {
    for (const math::Vec2 point : polygon) {
        ValueValidator2D::checkFinite(point, kFiniteMessage);
    }

    stamp(math::Geometry2D::bounds(polygon), adding, [polygon](math::Vec2 point) { return distanceToPolygon(polygon, point); });
}

void Terrain2D::fill(const math::Circle2D& circle) {
    stamp(circle, true);
}

void Terrain2D::fill(std::span<const math::Vec2> polygon) {
    stamp(polygon, true);
}

void Terrain2D::carve(const math::Circle2D& circle) {
    stamp(circle, false);
}

void Terrain2D::carve(std::span<const math::Vec2> polygon) {
    stamp(polygon, false);
}

std::vector<Explosion2D::Hit> Terrain2D::explode(const math::Circle2D& crater, const Explosion2D::Options& blast) {
    Explosion2D::validate(world, blast);
    carve(crater);
    return Explosion2D::apply(world, blast);
}

std::vector<std::vector<math::Vec2>> Terrain2D::getOutlines() const {
    std::vector<std::vector<math::Vec2>> outlines;
    for (const Chunk& chunk : chunks) {
        outlines.insert(outlines.end(), chunk.outlines.begin(), chunk.outlines.end());
    }

    return outlines;
}

std::vector<Body2D> Terrain2D::getBodies() const {
    std::vector<Body2D> bodies;
    for (const Chunk& chunk : chunks) {
        if (chunk.body.isValid()) {
            bodies.push_back(chunk.body);
        }
    }

    return bodies;
}

std::size_t Terrain2D::getDirtyChunkCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(chunks.begin(), chunks.end(), [](const Chunk& chunk) { return chunk.dirty; }));
}

std::size_t Terrain2D::update() {
    std::size_t rebuilt = 0;
    for (std::size_t chunk = 0; chunk < chunks.size(); ++chunk) {
        if (chunks[chunk].dirty) {
            rebuild(chunk);
            ++rebuilt;
        }
    }

    return rebuilt;
}

Terrain2D::Span Terrain2D::spanOf(std::size_t index) const noexcept {
    const int column = static_cast<int>(index % static_cast<std::size_t>(chunkColumns)) * options.chunkSize;
    const int row = static_cast<int>(index / static_cast<std::size_t>(chunkColumns)) * options.chunkSize;
    return {column, row, std::min(column + options.chunkSize, options.columns - 1), std::min(row + options.chunkSize, options.rows - 1)};
}

// Chunks share their edge samples, and outlines close along them, so neighboring chunks meet exactly at their common edge.
void Terrain2D::rebuild(std::size_t index) {
    Chunk& chunk = chunks[index];
    const Span span = spanOf(index);
    const int width = span.lastColumn - span.firstColumn + 1;
    const int height = span.lastRow - span.firstRow + 1;
    std::vector<float> field;
    field.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int row = span.firstRow; row <= span.lastRow; ++row) {
        for (int column = span.firstColumn; column <= span.lastColumn; ++column) {
            field.push_back(static_cast<float>(samples[static_cast<std::size_t>(row) * static_cast<std::size_t>(options.columns) + static_cast<std::size_t>(column)]) / 255.0F);
        }
    }

    const math::Vec2 corner = options.position + math::Vec2{static_cast<float>(span.firstColumn), static_cast<float>(span.firstRow)} * options.cellSize;
    const math::Rect2D area{corner.x, corner.y, static_cast<float>(width - 1) * options.cellSize, static_cast<float>(height - 1) * options.cellSize};
    chunk.outlines.clear();

    for (const std::vector<math::Vec2>& traced : math::MarchingSquares::trace(field, width, height, {.threshold = 0.5F, .spacing = options.cellSize, .origin = corner})) {
        std::vector<math::Vec2> outline = simplify(smooth(traced, area, field, width), area);
        // Specks smaller than a quarter cell carry no useful collision.
        if (outline.size() < 3 || std::fabs(math::Geometry2D::signedArea(outline)) < options.cellSize * options.cellSize * 0.25F) {
            continue;
        }

        // Chain loops need four points, so a triangle gains the middle of its longest edge.
        if (outline.size() == 3) {
            std::size_t longest = 0;
            for (std::size_t edge = 1; edge < 3; ++edge) {
                if (math::Vec2::distanceSquared(outline[edge], outline[(edge + 1) % 3]) > math::Vec2::distanceSquared(outline[longest], outline[(longest + 1) % 3])) {
                    longest = edge;
                }
            }

            outline.insert(outline.begin() + static_cast<std::ptrdiff_t>(longest) + 1, (outline[longest] + outline[(longest + 1) % 3]) * 0.5F);
        }

        chunk.outlines.push_back(std::move(outline));
    }

    chunk.dirty = false;
    if (chunk.outlines.empty()) {
        chunk.body.destroy();
        return;
    }

    CollisionShape2D::Compound compound;
    for (const std::vector<math::Vec2>& outline : chunk.outlines) {
        addChains(outline, area, span, compound);
    }

    // The body stays while its chunk holds ground, so it keeps what the app set on it.
    std::shared_ptr<const CollisionShape2D> shape = CollisionShape2D::make(std::move(compound));
    if (chunk.body.isValid()) {
        chunk.body.setShape(std::move(shape));
        return;
    }

    chunk.body = world.addBody({.type = Body2D::Type::Static, .shape = std::move(shape), .material = options.material, .filter = options.filter});
}

// Both chunks at an edge that they share hold the ground on it, so that part of an outline lies inside the ground, where a body that slides over the joint would catch on it. It stays out of the collision, and what is left of the outline becomes open chains.
void Terrain2D::addChains(const std::vector<math::Vec2>& outline, const math::Rect2D& area, const Span& span, CollisionShape2D::Compound& compound) const {
    const float epsilon = options.cellSize * 1e-3F;
    // clang-format off
    const auto isShared = [&](math::Vec2 from, math::Vec2 to) {
        const auto lieOn = [epsilon](float first, float second, float line) { return std::fabs(first - line) < epsilon && std::fabs(second - line) < epsilon; };
        const bool across = (span.firstColumn > 0 && lieOn(from.x, to.x, area.getLeft())) || (span.lastColumn < options.columns - 1 && lieOn(from.x, to.x, area.getRight()));
        const bool along = (span.firstRow > 0 && lieOn(from.y, to.y, area.getTop())) || (span.lastRow < options.rows - 1 && lieOn(from.y, to.y, area.getBottom()));
        return across || along;
    };
    // clang-format on
    const std::size_t count = outline.size();
    std::vector<bool> shared(count);
    for (std::size_t edge = 0; edge < count; ++edge) {
        shared[edge] = isShared(outline[edge], outline[(edge + 1) % count]);
    }

    const auto cut = std::ranges::find(shared, true);
    if (cut == shared.end()) {
        compound.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = outline, .loop = true})});
        return;
    }

    // The walk starts past a shared edge, so no chain wraps around the start of the outline.
    const auto first = static_cast<std::size_t>(cut - shared.begin()) + 1;
    std::vector<math::Vec2> points;
    for (std::size_t step = 0; step < count; ++step) {
        const std::size_t edge = (first + step) % count;
        if (!shared[edge]) {
            points.push_back(outline[edge]);
        } else if (!points.empty()) {
            points.push_back(outline[edge]);
            // A sliver between two shared edges holds nothing up.
            if (math::Geometry2D::bounds(points).getSize().getLength() < options.cellSize * 0.25F) {
                points.clear();
                continue;
            }

            compound.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = std::exchange(points, {})})});
        }
    }
}

// A point traced between two hard samples, one empty and one solid, lies in the middle of their cell edge whatever the true ground there, so it may move up to half a cell. A point between softer samples lies where they put the ground, and a point on the edge of the chunk keeps the chunks beside it joined, so neither moves.
float Terrain2D::getFreedom(math::Vec2 point, const math::Rect2D& area, std::span<const float> field, int width) const noexcept {
    const float epsilon = options.cellSize * 1e-3F;
    if (std::fabs(point.x - area.getLeft()) < epsilon || std::fabs(point.x - area.getRight()) < epsilon || std::fabs(point.y - area.getTop()) < epsilon || std::fabs(point.y - area.getBottom()) < epsilon) {
        return 0.0F;
    }

    const math::Vec2 cell = (point - area.getMin()) / options.cellSize;
    const bool onRow = std::fabs(cell.y - std::round(cell.y)) * options.cellSize < epsilon;
    const int column = static_cast<int>(onRow ? std::floor(cell.x) : std::round(cell.x));
    const int row = static_cast<int>(onRow ? std::round(cell.y) : std::floor(cell.y));
    const std::size_t first = static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column);
    const std::size_t second = first + (onRow ? 1U : static_cast<std::size_t>(width));
    const auto hard = [](float sample) { return sample == 0.0F || sample == 1.0F; };
    return second < field.size() && hard(field[first]) && hard(field[second]) ? options.cellSize * 0.5F : 0.0F;
}

// Hard samples, such as the mask of an image or samples of only 0 and 1, put every point of an outline in the middle of the edge of a cell, so a gentle slope traces as stairs. The outline relaxes toward the curve through its neighbors, and every point stays within the room `getFreedom` gives it, where the edge between its samples may lie, so slopes come out straight and bends round while the ground stays where its samples put it.
std::vector<math::Vec2> Terrain2D::smooth(const std::vector<math::Vec2>& outline, const math::Rect2D& area, std::span<const float> field, int width) const {
    const std::size_t count = outline.size();
    std::vector<float> freedom(count);
    for (std::size_t index = 0; index < count; ++index) {
        freedom[index] = getFreedom(outline[index], area, field, width);
    }

    std::vector<math::Vec2> current = outline;
    std::vector<math::Vec2> next(count);
    for (int pass = 0; pass < kSmoothingPasses; ++pass) {
        for (std::size_t index = 0; index < count; ++index) {
            const math::Vec2 relaxed = (current[(index + count - 1) % count] + current[index] * 2.0F + current[(index + 1) % count]) * 0.25F;
            next[index] = outline[index] + (relaxed - outline[index]).clampedLength(freedom[index]);
        }

        std::swap(current, next);
    }

    return current;
}

std::vector<math::Vec2> Terrain2D::simplify(const std::vector<math::Vec2>& outline, const math::Rect2D& area) const {
    const float epsilon = options.cellSize * 1e-3F;
    // clang-format off
    const auto edges = [&](math::Vec2 point) {
        return (std::fabs(point.x - area.getLeft()) < epsilon ? 1 : 0) + (std::fabs(point.x - area.getRight()) < epsilon ? 1 : 0) + (std::fabs(point.y - area.getTop()) < epsilon ? 1 : 0) + (std::fabs(point.y - area.getBottom()) < epsilon ? 1 : 0);
    };
    // clang-format on

    // Points where the outline enters or leaves the chunk edge, and chunk corners, stay where they are.
    std::vector<std::size_t> anchors;
    const std::size_t count = outline.size();
    for (std::size_t index = 0; index < count; ++index) {
        const int here = edges(outline[index]);
        const bool entering = here > 0 && (edges(outline[(index + count - 1) % count]) == 0 || edges(outline[(index + 1) % count]) == 0);
        if (entering || here > 1) {
            anchors.push_back(index);
        }
    }

    if (anchors.empty()) {
        return math::Polygon2D::simplify(outline, options.simplifyTolerance, true);
    }

    std::vector<math::Vec2> result;
    for (std::size_t anchor = 0; anchor < anchors.size(); ++anchor) {
        const std::size_t from = anchors[anchor];
        const std::size_t to = anchor + 1 < anchors.size() ? anchors[anchor + 1] : anchors.front() + count;
        std::vector<math::Vec2> run;
        for (std::size_t index = from; index <= to; ++index) {
            run.push_back(outline[index % count]);
        }

        const std::vector<math::Vec2> simplified = math::Polygon2D::simplify(run, options.simplifyTolerance, false);
        result.insert(result.end(), simplified.begin(), simplified.end() - 1);
    }

    return result;
}

} // namespace haylen::physics2d
