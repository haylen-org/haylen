#include "2d/physics/TileLayerCollision2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <utility>
#include <variant>

#include "2d/physics/OutlineJoiner2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

TileLayerCollision2D::TileLayerCollision2D(Body2D owner, std::uint32_t layerId, TileLattice2D cellLattice) : body(owner), layer(layerId), lattice(cellLattice), shortest(owner.getWorld()->getPixelsPerMeter() * OutlineJoiner2D::kGap) {}

std::int64_t TileLayerCollision2D::key(int column, int row) noexcept {
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(static_cast<std::uint32_t>(row)) << 32U | static_cast<std::uint32_t>(column));
}

int TileLayerCollision2D::columnOf(std::int64_t cell) noexcept {
    return static_cast<int>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(cell)));
}

int TileLayerCollision2D::rowOf(std::int64_t cell) noexcept {
    return static_cast<int>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(cell) >> 32U));
}

bool TileLayerCollision2D::isSolid(const Cell& cell) noexcept {
    return cell.full || !cell.outlines.empty();
}

math::Rect2D TileLayerCollision2D::getReach(const math::Rect2D& area) const noexcept {
    const math::Vec2 reach = lattice.getTileSize() * kBeside + math::Vec2{extent, extent};
    return math::Rect2D::fromMinMax(area.getMin() - reach, area.getMax() + reach);
}

math::Rect2D TileLayerCollision2D::getArea(std::int64_t block) const noexcept {
    const math::Vec2 size = lattice.getBlockSize();
    const math::Vec2 corner = lattice.getOrigin() + size * math::Vec2{static_cast<float>(columnOf(block)), static_cast<float>(rowOf(block))};
    return {corner.x, corner.y, size.x, size.y};
}

void TileLayerCollision2D::markBlocks(int column, int row) {
    const math::Rect2D reached = getReach(lattice.getBounds(column, row));
    const math::Vec2 size = lattice.getBlockSize();
    const math::Vec2 first = (reached.getMin() - lattice.getOrigin()) / size;
    const math::Vec2 last = (reached.getMax() - lattice.getOrigin()) / size;
    const auto left = static_cast<int>(std::floor(first.x));
    const auto right = static_cast<int>(std::floor(last.x));
    const auto bottom = static_cast<int>(std::floor(last.y));
    for (auto blockRow = static_cast<int>(std::floor(first.y)); blockRow <= bottom; ++blockRow) {
        for (int blockColumn = left; blockColumn <= right; ++blockColumn) {
            changed.insert(key(blockColumn, blockRow));
        }
    }
}

void TileLayerCollision2D::setCell(int column, int row, Cell value) {
    const std::int64_t cell = key(column, row);
    if (const auto found = cells.find(cell); found != cells.end()) {
        detach(found->second.children);
        cells.erase(found);
    }

    if (!isSolid(value) && value.parts.empty()) {
        markBlocks(column, row);
        return;
    }

    // Every outline winds the same way, so overlapping shapes add up instead of cutting holes into each other.
    for (math::Polygon2D::Outline& outline : value.outlines) {
        if (math::Geometry2D::signedArea(outline) < 0.0F) {
            std::reverse(outline.begin(), outline.end());
        }

        widen(outline);
    }

    // Shapes that stand out of their cell widen the area that a block looks at around it.
    for (const math::Polygon2D::Outline& outline : value.outlines) {
        const math::Rect2D own = lattice.getBounds(column, row);
        const math::Rect2D bounds = math::Geometry2D::bounds(outline);
        const float over = std::max({own.getLeft() - bounds.getLeft(), bounds.getRight() - own.getRight(), own.getTop() - bounds.getTop(), bounds.getBottom() - own.getBottom()});
        extent = std::max(extent, over > kTouch ? over : 0.0F);
    }

    markBlocks(column, row);
    Stored& stored = cells.emplace(cell, Stored{.cell = std::move(value)}).first->second;
    for (const CollisionShape2D::Child& part : stored.cell.parts) {
        attach(part, stored.children);
    }
}

void TileLayerCollision2D::dropRepeats(math::Polygon2D::Outline& outline) {
    outline.erase(std::ranges::unique(outline).begin(), outline.end());
    while (outline.size() > 1 && outline.front() == outline.back()) {
        outline.pop_back();
    }
}

// Rounding cannot tell whether two shapes that only touch leave a gap between them, cross or share a side, and shapes that overlap by a hair leave it no such choice.
void TileLayerCollision2D::widen(math::Polygon2D::Outline& outline) {
    dropRepeats(outline);

    const std::size_t count = outline.size();
    if (count < 3) {
        return;
    }

    math::Polygon2D::Outline wide;
    wide.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        const math::Vec2 before = outline[index] - outline[(index + count - 1) % count];
        const math::Vec2 after = outline[(index + 1) % count] - outline[index];
        const math::Vec2 first = math::Vec2{before.y, -before.x} / before.getLength();
        const math::Vec2 second = math::Vec2{after.y, -after.x} / after.getLength();
        wide.push_back(outline[index] + (first + second) * (kOverlap / std::max(1.0F + math::Vec2::dot(first, second), kSharpest)));
    }

    outline = std::move(wide);
}

void TileLayerCollision2D::attach(const CollisionShape2D::Child& child, std::vector<std::uint64_t>& children) {
    attached.push_back({.id = nextChild, .shape = child.shape});
    arriving.push_back(child);
    children.push_back(nextChild++);
}

void TileLayerCollision2D::detach(std::vector<std::uint64_t>& children) {
    departing.insert(departing.end(), children.begin(), children.end());
    children.clear();
}

std::size_t TileLayerCollision2D::update() {
    if (changed.empty()) {
        return 0;
    }

    // The blocks go in the order of their places, so the body holds the same children in the same order on every platform.
    std::vector<std::int64_t> traced(changed.begin(), changed.end());
    std::ranges::sort(traced);
    changed.clear();
    for (const std::int64_t block : traced) {
        release(block);
    }

    for (const std::int64_t block : traced) {
        trace(block);
    }

    for (const auto& [points, child] : leaving) {
        departing.push_back(child);
    }

    leaving.clear();
    changeBody();
    return traced.size();
}

// A child that came and went since the last change never reaches the body.
void TileLayerCollision2D::changeBody() {
    std::ranges::sort(departing);
    std::vector<std::uint32_t> removed;
    std::vector<CollisionShape2D::Child> added;
    std::vector<Attached> kept;
    kept.reserve(attached.size() - departing.size());
    const std::size_t standing = attached.size() - arriving.size();
    auto next = departing.begin();
    for (std::size_t place = 0; place < attached.size(); ++place) {
        Attached& child = attached[place];
        const bool leaves = next != departing.end() && *next == child.id;
        next += leaves ? 1 : 0;
        if (place >= standing && !leaves) {
            added.push_back(std::move(arriving[place - standing]));
        } else if (place < standing && leaves) {
            removed.push_back(child.index);
        } else if (place < standing) {
            child.index -= static_cast<std::uint32_t>(removed.size());
        }

        if (!leaves) {
            kept.push_back(std::move(child));
        }
    }

    departing.clear();
    arriving.clear();
    attached = std::move(kept);
    if (removed.empty() && added.empty()) {
        return;
    }

    auto index = static_cast<std::uint32_t>(body.changeChildren(removed, added));
    for (std::size_t place = attached.size() - added.size(); place < attached.size(); ++place) {
        attached[place].index = index++;
    }
}

void TileLayerCollision2D::release(std::int64_t block) {
    const auto found = blocks.find(block);
    if (found == blocks.end()) {
        return;
    }

    for (const std::uint64_t child : found->second) {
        leaving.emplace(hash(std::ranges::lower_bound(attached, child, {}, &Attached::id)->shape->getGeometry()), child);
    }

    blocks.erase(found);
}

// The block traces its cells with those around it that touch it, so an outline goes on past its lines the way the block beside it traces it, and keeps only its own part.
void TileLayerCollision2D::trace(std::int64_t block) {
    const math::Rect2D reached = getReach(getArea(block));
    const tiled::Map2D::CellArea around = lattice.findCells(reached);
    Window window{.area = around, .width = around.right - around.left + 2};
    window.full.resize(static_cast<std::size_t>(window.width) * static_cast<std::size_t>(around.bottom - around.top + 2));
    std::vector<math::Polygon2D::Outline> partial;
    for (int row = around.top; row < around.bottom; ++row) {
        for (int column = around.left; column < around.right; ++column) {
            const auto found = cells.find(key(column, row));
            if (found != cells.end() && lattice.isReached(column, row, reached)) {
                window.full[window.find(column, row)] = found->second.cell.full ? 1 : 0;
                partial.insert(partial.end(), found->second.cell.outlines.begin(), found->second.cell.outlines.end());
            }
        }
    }

    std::vector<math::Polygon2D::Outline> outlines;
    if (std::vector<Side> found = collectSides(window); !found.empty()) {
        Sides sides = linkSides(std::move(found));
        outlines = traceSides(sides);
    }

    if (!partial.empty()) {
        outlines = math::Polygon2D::unite(outlines, partial);
    }

    for (math::Polygon2D::Outline& outline : outlines) {
        place(std::move(outline), block);
    }
}

std::vector<TileLayerCollision2D::Side> TileLayerCollision2D::collectSides(const Window& window) const {
    std::vector<Side> found;
    for (int row = window.area.top; row < window.area.bottom; ++row) {
        for (int column = window.area.left; column < window.area.right; ++column) {
            if (window.full[window.find(column, row)] == 0) {
                continue;
            }

            const std::span<const TileLattice2D::Cell> beside = lattice.getBeside(column, row);
            for (std::size_t side = 0; side < beside.size(); ++side) {
                if (window.full[window.find(column + beside[side].column, row + beside[side].row)] == 0) {
                    const TileLattice2D::Outline outline = lattice.getOutline(column, row);
                    found.push_back({.start = outline.corners[side], .end = outline.corners[(side + 1) % outline.count]});
                }
            }
        }
    }

    return found;
}

TileLayerCollision2D::Sides TileLayerCollision2D::linkSides(std::vector<Side> found) {
    TileLattice2D::Corner low = found.front().start;
    TileLattice2D::Corner high = low;
    for (const Side& side : found) {
        low = {std::min(low.x, side.start.x), std::min(low.y, side.start.y)};
        high = {std::max(high.x, side.start.x), std::max(high.y, side.start.y)};
    }

    Sides sides{.left = low.x, .top = low.y, .width = high.x - low.x + 1, .sides = std::move(found)};
    sides.first.assign(static_cast<std::size_t>(sides.width) * static_cast<std::size_t>(high.y - low.y + 1), -1);
    for (std::size_t index = 0; index < sides.sides.size(); ++index) {
        Side& side = sides.sides[index];
        side.next = std::exchange(sides.first[sides.find(side.start)], static_cast<int>(index));
    }

    return sides;
}

// Where cells touch only at a corner, the turn to the right keeps each outline around its own cells, so outlines never cross themselves.
int TileLayerCollision2D::pickSide(const Sides& sides, TileLattice2D::Corner before, TileLattice2D::Corner corner) const noexcept {
    const int first = sides.first[sides.find(corner)];
    if (sides.sides[static_cast<std::size_t>(first)].next < 0) {
        return first;
    }

    int best = -1;
    float most = 0.0F;
    const math::Vec2 way = lattice.place(corner) - lattice.place(before);
    for (int side = first; side >= 0; side = sides.sides[static_cast<std::size_t>(side)].next) {
        const Side& next = sides.sides[static_cast<std::size_t>(side)];
        if (next.taken) {
            continue;
        }

        const math::Vec2 onward = lattice.place(next.end) - lattice.place(corner);
        const float turn = math::Math::atan2(math::Vec2::cross(way, onward), math::Vec2::dot(way, onward));
        if (best < 0 || turn > most) {
            best = side;
            most = turn;
        }
    }

    return best;
}

std::vector<math::Polygon2D::Outline> TileLayerCollision2D::traceSides(Sides& sides) const {
    std::vector<math::Polygon2D::Outline> outlines;
    for (std::size_t start = 0; start < sides.first.size(); ++start) {
        for (int first = sides.first[start]; first >= 0; first = sides.sides[static_cast<std::size_t>(first)].next) {
            if (sides.sides[static_cast<std::size_t>(first)].taken) {
                continue;
            }

            const TileLattice2D::Corner begin{sides.left + static_cast<int>(start % static_cast<std::size_t>(sides.width)), sides.top + static_cast<int>(start / static_cast<std::size_t>(sides.width))};
            TileLattice2D::Corner before = begin;
            std::vector<TileLattice2D::Corner> corners{begin};
            for (int side = first; side >= 0;) {
                Side& walked = sides.sides[static_cast<std::size_t>(side)];
                walked.taken = true;
                const TileLattice2D::Corner corner = walked.end;
                side = corner == begin ? -1 : pickSide(sides, before, corner);
                before = corner;
                if (corner != begin) {
                    corners.push_back(corner);
                }
            }

            math::Polygon2D::Outline outline;
            outline.reserve(corners.size());
            for (std::size_t index = 0; index < corners.size(); ++index) {
                const TileLattice2D::Corner last = corners[(index + corners.size() - 1) % corners.size()];
                const TileLattice2D::Corner corner = corners[index];
                const TileLattice2D::Corner next = corners[(index + 1) % corners.size()];

                // A corner between two sides of one direction lies on a straight line.
                if (corner.x - last.x != next.x - corner.x || corner.y - last.y != next.y - corner.y) {
                    outline.push_back(lattice.place(corner));
                }
            }

            outlines.push_back(std::move(outline));
        }
    }

    return outlines;
}

std::optional<std::int64_t> TileLayerCollision2D::findBlock(const math::Rect2D& bounds, math::Vec2 inside) const noexcept {
    const math::Vec2 size = lattice.getBlockSize();
    const math::Vec2 margin = lattice.getTileSize() * kCutMargin;
    const math::Vec2 first = (bounds.getMin() - lattice.getOrigin() + margin) / size;
    const math::Vec2 last = (bounds.getMax() - lattice.getOrigin() - margin) / size;
    const math::Vec2 middle = (inside - lattice.getOrigin()) / size;
    std::array<int, 2> found{};
    // clang-format off
    const auto find = [](float low, float high, float point, int& at) {
        const float start = std::floor(low);
        const float end = std::floor(high);
        at = static_cast<int>(start == end ? start : std::floor(point));
        return start >= end;
    };
    // clang-format on
    if (!find(first.x, last.x, middle.x, found[0]) || !find(first.y, last.y, middle.y, found[1])) {
        return std::nullopt;
    }

    return key(found[0], found[1]);
}

std::int64_t TileLayerCollision2D::findPieceBlock(std::span<const math::Vec2> piece) const noexcept {
    // The longest segment tells the solid side, since rounding may leave two points of a piece so close that the way between them tells nothing.
    std::size_t start = 0;
    float longest = 0.0F;
    for (std::size_t index = 0; index + 1 < piece.size(); ++index) {
        if (const float length = math::Vec2::distance(piece[index], piece[index + 1]); length > longest) {
            longest = length;
            start = index;
        }
    }

    const math::Vec2 way = piece[start + 1] - piece[start];
    const math::Vec2 solid = math::Vec2{-way.y, way.x} * (std::min(lattice.getTileSize().x, lattice.getTileSize().y) * 0.25F / longest);
    const math::Vec2 inside = math::Vec2::lerp(piece[start], piece[start + 1], 0.5F) + solid;
    if (const std::optional<std::int64_t> block = findBlock(math::Geometry2D::bounds(piece), inside)) {
        return *block;
    }

    // A piece passes a line between two blocks only next to a corner of the grid of blocks, where its point decides.
    return *findBlock({inside.x, inside.y, 0.0F, 0.0F}, inside);
}

// An outline that stays within a block is one loop. A longer one is cut where it leaves a block into open chains that know how the outline goes on, so a change of a cell makes only the chains near it again, and what rests on the others sleeps on with its contacts. An outline with a part that the block across a line holds, such as a hole along that line, is cut too, since that block sees no more of it.
void TileLayerCollision2D::place(math::Polygon2D::Outline points, std::int64_t block) {
    // Far from the origin two points of an outline may round to the same place.
    dropRepeats(points);

    const math::Rect2D bounds = math::Geometry2D::bounds(points);
    const std::optional<std::int64_t> holder = findBlock(bounds, bounds.getCenter());
    std::vector<Piece> pieces = cut(points);
    if (!holder || !std::ranges::all_of(pieces, [&holder](const Piece& piece) { return piece.block == *holder; })) {
        for (Piece& piece : pieces) {
            mergePoints(piece.chain.points, false);
            if (piece.block == block && piece.chain.points.size() > 1) {
                place(std::move(piece.chain), blocks[block]);
            }
        }

        return;
    }

    if (*holder != block) {
        return;
    }

    // A slit or a sliver thinner than the physics keeps apart holds nothing and is left out.
    points = math::Polygon2D::simplify(points, kStraightness);
    mergePoints(points, true);
    if (points.size() < 3) {
        return;
    }

    // The outline starts at the corner that the trace met first, so it turns to its first corner from the top before it is compared.
    std::ranges::rotate(points, std::ranges::min_element(points, [](math::Vec2 lhs, math::Vec2 rhs) { return lhs.y != rhs.y ? lhs.y < rhs.y : lhs.x < rhs.x; }));

    // A chain loop needs four corners, so a lone triangle stays a polygon, while a hole of three corners takes the middle of its longest side as its fourth, since a polygon would fill it.
    if (points.size() == 3 && math::Geometry2D::signedArea(points) > 0.0F) {
        if (body.getWorld()->getSimulation().isSolidPolygon(points)) {
            place(CollisionShape2D::Polygon{.points = std::move(points)}, blocks[block]);
        }

        return;
    }

    if (points.size() == 3) {
        const std::array<float, 3> sides{math::Vec2::distance(points[0], points[1]), math::Vec2::distance(points[1], points[2]), math::Vec2::distance(points[2], points[0])};
        const auto longest = std::ranges::max_element(sides);
        if (*longest * 0.5F <= shortest) {
            return;
        }

        const auto side = static_cast<std::size_t>(longest - sides.begin());
        points.insert(points.begin() + static_cast<std::ptrdiff_t>(side) + 1, math::Vec2::lerp(points[side], points[(side + 1) % 3], 0.5F));
    }

    place(CollisionShape2D::Chain{.points = std::move(points), .loop = true}, blocks[block]);
}

std::vector<TileLayerCollision2D::Piece> TileLayerCollision2D::cut(std::span<const math::Vec2> outline) const {
    std::vector<math::Vec2> points;
    std::vector<std::size_t> cuts;
    for (std::size_t index = 0; index < outline.size(); ++index) {
        const math::Vec2 from = outline[index];
        const math::Vec2 to = outline[(index + 1) % outline.size()];
        if (isOnBlockLine(from)) {
            cuts.push_back(points.size());
        }

        points.push_back(from);
        for (const math::Vec2 crossing : crossBlockLines(from, to)) {
            cuts.push_back(points.size());
            points.push_back(crossing);
        }
    }

    dropShortPieces(points, cuts);

    // Only the way that the outline takes past an end smooths the joint there, so the ghosts stand a cell away and stay when the outline changes farther off.
    const float reach = std::min(lattice.getTileSize().x, lattice.getTileSize().y);
    const std::size_t count = points.size();
    // clang-format off
    const auto ghostOf = [&](std::size_t end, std::size_t next) {
        const math::Vec2 way = points[next % count] - points[end % count];
        return points[end % count] + way * (reach / way.getLength());
    };
    // clang-format on
    std::vector<Piece> pieces;
    for (std::size_t index = 0; index < cuts.size(); ++index) {
        const std::size_t first = cuts[index];
        const std::size_t length = (cuts[(index + 1) % cuts.size()] + count - first - 1) % count + 1;
        math::Polygon2D::Outline piece;
        piece.reserve(length + 1);
        for (std::size_t step = 0; step <= length; ++step) {
            piece.push_back(points[(first + step) % count]);
        }

        const CollisionShape2D::Chain::Ghosts ghosts{.before = ghostOf(first, first + count - 1), .after = ghostOf(first + length, first + length + 1)};
        pieces.push_back({.block = findPieceBlock(piece), .chain = {.points = math::Polygon2D::simplify(piece, kStraightness, false), .ghosts = ghosts}});
    }

    return pieces;
}

// The ends of an open piece stay where they are, since the piece beside it goes on there.
void TileLayerCollision2D::mergePoints(std::vector<math::Vec2>& points, bool closed) const {
    const math::Vec2 end = closed ? points.front() : points.back();
    std::vector<math::Vec2> kept;
    for (const math::Vec2 point : points) {
        if (kept.empty() || math::Vec2::distance(kept.back(), point) > shortest) {
            kept.push_back(point);
        }
    }

    while (kept.size() > 1 && math::Vec2::distance(kept.back(), end) <= shortest) {
        kept.pop_back();
    }

    if (!closed && math::Vec2::distance(kept.back(), end) > shortest) {
        kept.push_back(end);
    }

    // A piece that goes to one place and back is a slit without width.
    if (!closed && kept.size() < 4 && math::Vec2::distance(kept.front(), end) <= shortest) {
        kept.clear();
    }

    points = std::move(kept);
}

void TileLayerCollision2D::dropShortPieces(std::span<const math::Vec2> points, std::vector<std::size_t>& cuts) const {
    // clang-format off
    const auto isShort = [&](std::size_t from, std::size_t to) {
        float length = 0.0F;
        for (std::size_t index = from; index != to && length <= shortest; index = (index + 1) % points.size()) {
            length += math::Vec2::distance(points[index], points[(index + 1) % points.size()]);
        }

        return length <= shortest;
    };
    // clang-format on
    std::vector<std::size_t> kept;
    for (std::size_t index = 0; index < cuts.size(); ++index) {
        const std::size_t before = cuts[(index + cuts.size() - 1) % cuts.size()];
        if (before == cuts[index] || !isShort(before, cuts[index])) {
            kept.push_back(cuts[index]);
        }
    }

    cuts = std::move(kept);
}

bool TileLayerCollision2D::isOnBlockLine(math::Vec2 point) const noexcept {
    const math::Vec2 place = (point - lattice.getOrigin()) / lattice.getBlockSize();
    const math::Vec2 margin = lattice.getTileSize() * kCutMargin / lattice.getBlockSize();
    return std::fabs(place.x - std::round(place.x)) <= margin.x || std::fabs(place.y - std::round(place.y)) <= margin.y;
}

// A crossing next to a corner or to another crossing is left out only where the physics would merge the two. Farther off it stays, since the block across the line may see a corner there and cut the outline at it.
std::vector<math::Vec2> TileLayerCollision2D::crossBlockLines(math::Vec2 from, math::Vec2 to) const {
    const math::Vec2 block = lattice.getBlockSize();
    const math::Vec2 way = to - from;
    std::vector<std::pair<float, math::Vec2>> found;
    // clang-format off
    const auto snap = [](float place) {
        return std::round(place * kCrossingSteps) / kCrossingSteps;
    };
    const auto cross = [&](float start, float length, float corner, float size, auto place) {
        const float low = std::min(start, start + length);
        const float high = std::max(start, start + length);
        for (float line = std::ceil((low - corner) / size); corner + line * size < high; line += 1.0F) {
            const float at = corner + line * size;
            const float share = length != 0.0F ? (at - start) / length : 0.0F;
            if (share > 0.0F && share < 1.0F) {
                found.emplace_back(share, place(at, share));
            }
        }
    };
    // clang-format on
    cross(from.x, way.x, lattice.getOrigin().x, block.x, [&](float at, float share) { return math::Vec2{at, snap(from.y + way.y * share)}; });
    cross(from.y, way.y, lattice.getOrigin().y, block.y, [&](float at, float share) { return math::Vec2{snap(from.x + way.x * share), at}; });
    std::ranges::sort(found, {}, &std::pair<float, math::Vec2>::first);

    std::vector<math::Vec2> crossings;
    math::Vec2 last = from;
    for (const auto& [share, point] : found) {
        if (math::Vec2::distance(last, point) > shortest && math::Vec2::distance(point, to) > shortest) {
            crossings.push_back(point);
            last = point;
        }
    }

    return crossings;
}

void TileLayerCollision2D::place(CollisionShape2D::Geometry geometry, std::vector<std::uint64_t>& children) {
    const auto [first, last] = leaving.equal_range(hash(geometry));
    for (auto kept = first; kept != last; ++kept) {
        const std::uint64_t child = kept->second;
        if (isSame(std::ranges::lower_bound(attached, child, {}, &Attached::id)->shape->getGeometry(), geometry)) {
            children.push_back(child);
            leaving.erase(kept);
            return;
        }
    }

    attach({.shape = CollisionShape2D::make(std::move(geometry))}, children);
}

std::uint64_t TileLayerCollision2D::hash(const CollisionShape2D::Geometry& geometry) noexcept {
    core::Fnv1a<std::uint64_t> value;
    for (const math::Vec2 point : getPoints(geometry)) {
        value.mix(std::uint64_t{std::bit_cast<std::uint32_t>(point.x)} << 32U | std::bit_cast<std::uint32_t>(point.y));
    }

    return value.getValue();
}

bool TileLayerCollision2D::isSame(const CollisionShape2D::Geometry& first, const CollisionShape2D::Geometry& second) noexcept {
    const auto* chain = std::get_if<CollisionShape2D::Chain>(&first);
    const auto* other = std::get_if<CollisionShape2D::Chain>(&second);
    return (chain == nullptr) == (other == nullptr) && (chain == nullptr || (chain->loop == other->loop && chain->ghosts == other->ghosts)) && std::ranges::equal(getPoints(first), getPoints(second));
}

std::span<const math::Vec2> TileLayerCollision2D::getPoints(const CollisionShape2D::Geometry& geometry) {
    const auto* chain = std::get_if<CollisionShape2D::Chain>(&geometry);
    return chain != nullptr ? chain->points : std::get<CollisionShape2D::Polygon>(geometry).points;
}

} // namespace haylen::physics2d
