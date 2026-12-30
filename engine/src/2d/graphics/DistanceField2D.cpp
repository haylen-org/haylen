#include "haylen/2d/graphics/DistanceField2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics2d {

DistanceField2D::DistanceField2D(const Options& options) : area(options.area), columns(options.columns), rows(options.rows) {
    if (!(area.width > 0.0F && area.height > 0.0F && std::isfinite(area.x) && std::isfinite(area.y) && std::isfinite(area.width) && std::isfinite(area.height))) {
        throw std::invalid_argument("A distance field needs an area with a width and a height.");
    }
    if (columns < kMinSide || columns > kMaxSide || rows < kMinSide || rows > kMaxSide) {
        throw std::invalid_argument(std::format("A distance field has from {} to {} columns and rows, while it was given {} by {}.", kMinSide, kMaxSide, columns, rows));
    }

    cellSize = {area.width / static_cast<float>(columns), area.height / static_cast<float>(rows)};
    const auto cells = static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
    nearest.resize(cells);
    squared.assign(cells, std::numeric_limits<float>::infinity());
    inside.resize(cells);
    values.assign(cells, kFar);
    image->halves.resize(cells);
}

void DistanceField2D::build(const Shapes& shapes) {
    for (const lighting2d::Occluder2D& occluder : shapes.occluders) {
        occluder.validate();
        if (!std::ranges::all_of(occluder.points, [&occluder](math::Vec2 point) { return occluder.toWorld(point).isFinite(); })) {
            throw std::invalid_argument("An occluder of a distance field needs points of finite numbers.");
        }
    }
    for (const math::Circle2D& circle : shapes.circles) {
        if (!(circle.radius > 0.0F && std::isfinite(circle.radius) && circle.center.isFinite())) {
            throw std::invalid_argument("A circle of a distance field needs a center of finite numbers and a positive radius.");
        }
    }
    for (const math::Rect2D& box : shapes.boxes) {
        if (!(box.width > 0.0F && box.height > 0.0F && box.getMin().isFinite() && box.getMax().isFinite())) {
            throw std::invalid_argument("A box of a distance field needs a corner of finite numbers, a width and a height.");
        }
    }

    std::ranges::fill(squared, std::numeric_limits<float>::infinity());
    for (const lighting2d::Occluder2D& occluder : shapes.occluders) {
        const std::size_t count = occluder.points.size();
        const std::size_t edges = occluder.closed ? count : count - 1;
        for (std::size_t edge = 0; edge < edges; ++edge) {
            seedSegment(occluder.toWorld(occluder.points[edge]), occluder.toWorld(occluder.points[(edge + 1) % count]));
        }
    }
    for (const math::Circle2D& circle : shapes.circles) {
        seedCircle(circle);
    }
    for (const math::Rect2D& box : shapes.boxes) {
        const std::array<math::Vec2, 4> corners{box.getMin(), math::Vec2{box.getRight(), box.y}, box.getMax(), math::Vec2{box.x, box.getBottom()}};
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            seedSegment(corners[corner], corners[(corner + 1) % corners.size()]);
        }
    }

    propagate();
    markInside(shapes);

    for (std::size_t cell = 0; cell < values.size(); ++cell) {
        const float distance = std::isfinite(squared[cell]) ? std::sqrt(squared[cell]) : kFar;
        values[cell] = inside[cell] != 0 ? -distance : distance;
    }

    held = ++begun;
}

std::shared_ptr<DistanceField2D> DistanceField2D::beginBuild() {
    ++begun;
    auto built = std::make_shared<DistanceField2D>(*this);
    built->taking = begun;
    return built;
}

bool DistanceField2D::take(DistanceField2D&& built) {
    if (built.taking < held) {
        return false;
    }

    const std::uint64_t latest = begun;
    *this = std::move(built);
    begun = latest;
    held = taking;
    return true;
}

void DistanceField2D::upload(graphics::Device& device) {
    for (std::size_t cell = 0; cell < values.size(); ++cell) {
        image->halves[cell] = math::HalfFloat::fromFloat(std::clamp(values[cell], -math::HalfFloat::kLargest, math::HalfFloat::kLargest));
    }

    if (!image->texture.isValid()) {
        image->texture = device.createDynamicDistanceTexture(columns, rows, image->halves, {.filter = graphics::Texture::Filter::Linear});
        device.follow(image);
        return;
    }

    image->write(device);
}

void DistanceField2D::Image::write(graphics::Device& device) {
    device.updateTexture(texture, std::span(reinterpret_cast<const std::uint8_t*>(halves.data()), halves.size() * sizeof(std::uint16_t)));
}

float DistanceField2D::getDistance(math::Vec2 point) const noexcept {
    const math::Vec2 kept{std::clamp(point.x, area.x, area.getRight()), std::clamp(point.y, area.y, area.getBottom())};
    const float outside = (point - kept).getLength();

    // A point infinitely far away is that far from every shape, and one that is no number lies in no cell.
    if (!std::isfinite(outside)) {
        return outside;
    }

    const float u = std::clamp((kept.x - area.x) / cellSize.x - 0.5F, 0.0F, static_cast<float>(columns - 1));
    const float v = std::clamp((kept.y - area.y) / cellSize.y - 0.5F, 0.0F, static_cast<float>(rows - 1));
    const int left = std::min(static_cast<int>(u), columns - 2);
    const int top = std::min(static_cast<int>(v), rows - 2);
    const float across = u - static_cast<float>(left);
    const float down = v - static_cast<float>(top);

    const auto at = [this](int column, int row) { return values[static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column)]; };
    const float upper = at(left, top) + (at(left + 1, top) - at(left, top)) * across;
    const float lower = at(left, top + 1) + (at(left + 1, top + 1) - at(left, top + 1)) * across;
    return upper + (lower - upper) * down + outside;
}

// A field without shapes has no slope, while the distance to its area would give it one along the border.
math::Vec2 DistanceField2D::getNormal(math::Vec2 point) const noexcept {
    if (!point.isFinite() || getDistance(point) >= kFar) {
        return {};
    }

    const math::Vec2 slope{getDistance(point + math::Vec2{cellSize.x, 0.0F}) - getDistance(point - math::Vec2{cellSize.x, 0.0F}), getDistance(point + math::Vec2{0.0F, cellSize.y}) - getDistance(point - math::Vec2{0.0F, cellSize.y})};
    const float length = slope.getLength();
    return length > 1.0e-6F ? slope / length : math::Vec2{};
}

math::Vec2 DistanceField2D::nearestOnSegment(math::Vec2 point, math::Vec2 from, math::Vec2 to) noexcept {
    const math::Vec2 along = to - from;
    const float lengthSquared = along.getLengthSquared();
    if (lengthSquared <= 0.0F) {
        return from;
    }

    const float share = std::clamp(math::Vec2::dot(point - from, along) / lengthSquared, 0.0F, 1.0F);
    return from + along * share;
}

math::Vec2 DistanceField2D::nearestOnCircle(math::Vec2 point, const math::Circle2D& circle) noexcept {
    const math::Vec2 away = point - circle.center;
    const float length = away.getLength();
    return length > 0.0F ? circle.center + away * (circle.radius / length) : circle.center + math::Vec2{circle.radius, 0.0F};
}

math::Vec2 DistanceField2D::getCenter(int column, int row) const noexcept {
    return {area.x + (static_cast<float>(column) + 0.5F) * cellSize.x, area.y + (static_cast<float>(row) + 0.5F) * cellSize.y};
}

template <typename Nearest> void DistanceField2D::seedAround(math::Vec2 point, const Nearest& nearestOf) {
    const int column = static_cast<int>(std::clamp(std::floor((point.x - area.x) / cellSize.x), 0.0F, static_cast<float>(columns - 1)));
    const int row = static_cast<int>(std::clamp(std::floor((point.y - area.y) / cellSize.y), 0.0F, static_cast<float>(rows - 1)));
    for (int near = std::max(row - 1, 0); near <= std::min(row + 1, rows - 1); ++near) {
        for (int beside = std::max(column - 1, 0); beside <= std::min(column + 1, columns - 1); ++beside) {
            const std::size_t cell = static_cast<std::size_t>(near) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(beside);
            const math::Vec2 center = getCenter(beside, near);
            offer(cell, center, nearestOf(center));
        }
    }
}

template <typename Nearest> void DistanceField2D::seedEvery(const Nearest& nearestOf) {
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const std::size_t cell = static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column);
            const math::Vec2 center = getCenter(column, row);
            offer(cell, center, nearestOf(center));
        }
    }
}

// The steps are half the smaller side of a cell, so a walk along an edge offers its nearest point to every cell it crosses and to every cell beside one. An edge with more steps than the field has cells takes no walk.
std::optional<int> DistanceField2D::countSteps(float length) const noexcept {
    const float steps = std::ceil(length / (std::min(cellSize.x, cellSize.y) * 0.5F));
    if (!(steps <= static_cast<float>(values.size()))) {
        return std::nullopt;
    }

    return static_cast<int>(steps);
}

void DistanceField2D::seedSegment(math::Vec2 from, math::Vec2 to) {
    const auto nearestOf = [from, to](math::Vec2 center) { return nearestOnSegment(center, from, to); };
    const std::optional<int> counted = countSteps((to - from).getLength());
    if (!counted) {
        seedEvery(nearestOf);
        return;
    }

    const int steps = *counted;
    for (int step = 0; step <= steps; ++step) {
        const float share = steps == 0 ? 0.0F : static_cast<float>(step) / static_cast<float>(steps);
        seedAround(from + (to - from) * share, nearestOf);
    }
}

void DistanceField2D::seedCircle(const math::Circle2D& circle) {
    const auto nearestOf = [&circle](math::Vec2 center) { return nearestOnCircle(center, circle); };
    const std::optional<int> counted = countSteps(2.0F * std::numbers::pi_v<float> * circle.radius);
    if (!counted) {
        seedEvery(nearestOf);
        return;
    }

    const int steps = std::max(*counted, 8);
    for (int step = 0; step < steps; ++step) {
        const float angle = 2.0F * std::numbers::pi_v<float> * static_cast<float>(step) / static_cast<float>(steps);
        seedAround(circle.center + math::Vec2{std::cos(angle), std::sin(angle)} * circle.radius, nearestOf);
    }
}

void DistanceField2D::offer(std::size_t cell, math::Vec2 center, math::Vec2 point) noexcept {
    const float distance = math::Vec2::distanceSquared(center, point);
    if (distance < squared[cell]) {
        squared[cell] = distance;
        nearest[cell] = point;
    }
}

// Each cell takes the nearest point of a neighbor when that point lies nearer to it than its own, which carries the exact points of the edges across the grid in two sweeps.
void DistanceField2D::propagate() noexcept {
    for (int row = 0; row < rows; ++row) {
        const std::size_t first = static_cast<std::size_t>(row) * static_cast<std::size_t>(columns);
        for (int column = 0; column < columns; ++column) {
            const std::size_t cell = first + static_cast<std::size_t>(column);
            const math::Vec2 center = getCenter(column, row);
            carry(cell, center, column - 1, row);
            carry(cell, center, column - 1, row - 1);
            carry(cell, center, column, row - 1);
            carry(cell, center, column + 1, row - 1);
        }
        for (int column = columns - 1; column >= 0; --column) {
            carry(first + static_cast<std::size_t>(column), getCenter(column, row), column + 1, row);
        }
    }

    for (int row = rows - 1; row >= 0; --row) {
        const std::size_t first = static_cast<std::size_t>(row) * static_cast<std::size_t>(columns);
        for (int column = columns - 1; column >= 0; --column) {
            const std::size_t cell = first + static_cast<std::size_t>(column);
            const math::Vec2 center = getCenter(column, row);
            carry(cell, center, column + 1, row);
            carry(cell, center, column + 1, row + 1);
            carry(cell, center, column, row + 1);
            carry(cell, center, column - 1, row + 1);
        }
        for (int column = 0; column < columns; ++column) {
            carry(first + static_cast<std::size_t>(column), getCenter(column, row), column - 1, row);
        }
    }
}

void DistanceField2D::carry(std::size_t cell, math::Vec2 center, int column, int row) noexcept {
    if (column < 0 || column >= columns || row < 0 || row >= rows) {
        return;
    }

    const std::size_t from = static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column);
    if (std::isfinite(squared[from])) {
        offer(cell, center, nearest[from]);
    }
}

// A closed occluder holds the cells between each pair of the crossings of a row with its edges, by the even-odd rule, and the shapes join.
void DistanceField2D::markInside(const Shapes& shapes) {
    std::ranges::fill(inside, std::uint8_t{0});
    for (int row = 0; row < rows; ++row) {
        const float y = area.y + (static_cast<float>(row) + 0.5F) * cellSize.y;
        for (const lighting2d::Occluder2D& occluder : shapes.occluders) {
            if (!occluder.closed) {
                continue;
            }

            crossings.clear();
            const std::size_t count = occluder.points.size();
            for (std::size_t edge = 0; edge < count; ++edge) {
                const math::Vec2 from = occluder.toWorld(occluder.points[edge]);
                const math::Vec2 to = occluder.toWorld(occluder.points[(edge + 1) % count]);
                if ((from.y <= y) != (to.y <= y)) {
                    crossings.push_back(from.x + (y - from.y) * (to.x - from.x) / (to.y - from.y));
                }
            }

            std::ranges::sort(crossings);
            for (std::size_t crossing = 0; crossing + 1 < crossings.size(); crossing += 2) {
                markSpan(row, crossings[crossing], crossings[crossing + 1]);
            }
        }

        for (const math::Circle2D& circle : shapes.circles) {
            const float height = y - circle.center.y;
            if (height * height < circle.radius * circle.radius) {
                const float half = std::sqrt(circle.radius * circle.radius - height * height);
                markSpan(row, circle.center.x - half, circle.center.x + half);
            }
        }

        for (const math::Rect2D& box : shapes.boxes) {
            if (y >= box.y && y < box.getBottom()) {
                markSpan(row, box.x, box.getRight());
            }
        }
    }
}

// The span holds the cells whose centers lie from `from` up to `to`.
void DistanceField2D::markSpan(int row, float from, float to) noexcept {
    const float last = static_cast<float>(columns);
    const auto first = static_cast<int>(std::clamp(std::ceil((from - area.x) / cellSize.x - 0.5F), 0.0F, last));
    const auto end = static_cast<int>(std::clamp(std::ceil((to - area.x) / cellSize.x - 0.5F), 0.0F, last));
    const auto begin = inside.begin() + static_cast<std::ptrdiff_t>(row) * columns;
    std::fill(begin + first, begin + std::max(first, end), std::uint8_t{1});
}

} // namespace haylen::graphics2d
