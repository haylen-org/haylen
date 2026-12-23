#include "haylen/3d/procedural/BuildingMesher3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/procedural/ConvexPlan3D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

class BuildingMesher3D::Builder final {
  public:
    Builder(std::span<const std::vector<math::Vec2>> plan, const Options& buildingOptions) : options(buildingOptions) {
        const float groundFloor = options.groundFloorHeight.value_or(options.floorHeight);
        top = groundFloor + static_cast<float>(options.floors - 1) * options.floorHeight;
        slope = static_cast<float>(math::Math::tan(static_cast<double>(options.roof.pitch)));
        readPlan(plan);
        if (options.roof.shape != RoofShape::Flat) {
            findSlopes();
        }
        placeWindows(groundFloor);
    }

    [[nodiscard]] Geometry3D build() {
        const bool flat = options.roof.shape == RoofShape::Flat;
        std::vector<ConvexPlan3D> roof = loops;
        for (const Wall& wall : walls) {
            addWall(wall);
        }
        if (flat && options.roof.parapetHeight > 0.0F) {
            roof = addParapet();
        }
        geometry.closeGroup(0);

        for (const Wall& wall : walls) {
            addGlass(wall);
        }
        geometry.closeGroup(1);

        if (flat) {
            addFlatRoof(roof);
        } else {
            addSlopes();
        }
        geometry.closeGroup(2);
        return std::move(geometry);
    }

  private:
    using Line = ConvexPlan3D::Line;

    // How near two sides lie to one line to slope as one, and how near two corners of the roof lie to be one, in meters.
    static constexpr float kNearLine = 0.01F;
    static constexpr float kNearCorner = 0.005F;
    static constexpr float kSameDirection = 0.9999F;

    // A wall as somebody outside sees it, from its left end to its right one, with the way out of it and the count of the windows of a floor.
    struct Wall {
        math::Vec2 left{};
        math::Vec2 right{};
        math::Vec2 along{};
        math::Vec3 normal{};
        float length = 0.0F;
        bool gable = false;
        std::size_t windows = 0;
        float firstWindow = 0.0F;

        // The ends keep the corners of the plan to the bit, so the walls beside each other share them.
        [[nodiscard]] math::Vec3 getPoint(math::Vec2 place) const noexcept {
            const math::Vec2 point = place.x <= 0.0F ? left : (place.x >= length ? right : left + along * place.x);
            return {point.x, place.y, point.y};
        }
    };

    [[nodiscard]] static bool isSameLine(const Line& first, const Line& second) noexcept {
        return math::Vec2::dot(first.normal, second.normal) > kSameDirection && std::fabs(first.getDistance(second.point)) <= kNearLine;
    }

    [[nodiscard]] std::uint32_t getVertexCount() const noexcept {
        return static_cast<std::uint32_t>(geometry.positions.size());
    }

    std::uint32_t addVertex(math::Vec3 position, math::Vec3 normal, math::Vec2 picture) {
        geometry.positions.push_back(position);
        geometry.normals.push_back(normal);
        geometry.uvs.push_back(picture);
        return getVertexCount() - 1;
    }

    // Adds a rectangle whose corners run counter-clockwise from the lower left one of its picture.
    void addQuad(const std::array<math::Vec3, 4>& corners, math::Vec3 normal, math::Vec2 low, math::Vec2 high) {
        const std::uint32_t first = getVertexCount();
        addVertex(corners[0], normal, low);
        addVertex(corners[1], normal, {high.x, low.y});
        addVertex(corners[2], normal, high);
        addVertex(corners[3], normal, {low.x, high.y});
        geometry.addTriangle({first, first + 1, first + 2});
        geometry.addTriangle({first, first + 2, first + 3});
    }

    // An outline inside an odd count of others is a courtyard, which winds the other way, so the building lies on the left of every side.
    void readPlan(std::span<const std::vector<math::Vec2>> plan) {
        for (const std::vector<math::Vec2>& outline : plan) {
            ConvexPlan3D loop = ConvexPlan3D::fromOutline(outline, 0);
            if (loop.isEmpty() || loop.getArea() <= ConvexPlan3D::kTolerance) {
                throw std::invalid_argument("The floor plan of a building needs outlines of at least 3 corners that hold an area.");
            }

            const auto around = std::ranges::count_if(plan, [&](const std::vector<math::Vec2>& other) { return &other != &outline && math::Geometry2D::contains(other, outline.front()); });
            if (around % 2 == 1) {
                std::ranges::reverse(loop.corners);
            }
            loops.push_back(std::move(loop));
        }

        for (const ConvexPlan3D& loop : loops) {
            for (std::size_t corner = 0; corner < loop.corners.size(); ++corner) {
                const math::Vec2 start = loop.corners[corner].point;
                const math::Vec2 end = loop.getEnd(corner);
                const math::Vec2 normal = loop.getLine(corner).normal;
                walls.push_back({.left = end, .right = start, .along = (start - end).getNormalized(), .normal = {normal.x, 0.0F, normal.y}, .length = (start - end).getLength()});
            }
        }
    }

    // Finds the lines that the roof rises from. The two ends of a gable roof are the sides that face along the longer way of the plan.
    void findSlopes() {
        ConvexPlan3D& loop = loops.front();
        if (loops.size() > 1 || loop.corners.size() > kMaxSlopedCorners || !loop.isConvex()) {
            throw std::invalid_argument(std::format("A roof that slopes needs a floor plan of one convex outline with up to {} corners. Give the building a flat roof or split its plan.", kMaxSlopedCorners));
        }

        std::vector<Line> lines;
        for (std::size_t corner = 0; corner < loop.corners.size(); ++corner) {
            loop.corners[corner].side = static_cast<int>(corner);
            lines.push_back(loop.getLine(corner));
        }

        std::vector<Line> ends;
        if (options.roof.shape == RoofShape::Gable) {
            const math::Vec2 along = loop.getFrame().along;
            for (const math::Vec2 way : {along, -along}) {
                ends.push_back(*std::ranges::max_element(lines, {}, [way](const Line& line) { return math::Vec2::dot(line.normal, way); }));
            }
        }

        for (std::size_t side = 0; side < lines.size(); ++side) {
            const Line& line = lines[side];
            walls[side].gable = std::ranges::any_of(ends, [&line](const Line& end) { return isSameLine(end, line); });
            if (!walls[side].gable && std::ranges::none_of(slopes, [&line](const Line& other) { return isSameLine(other, line); })) {
                slopes.push_back(line);
            }
        }
    }

    // Counts the windows of every wall and lists the heights where rows of windows start and end, from the ground to the top.
    void placeWindows(float groundFloor) {
        rows.push_back(0.0F);
        double vertices = 0.0;
        if (options.windows) {
            const Windows& windows = *options.windows;
            for (int floor = windows.groundFloor ? 0 : 1; floor < options.floors; ++floor) {
                const float base = floor == 0 ? 0.0F : groundFloor + static_cast<float>(floor - 1) * options.floorHeight;
                rows.push_back(base + windows.sill);
                rows.push_back(base + windows.sill + windows.size.y);
            }

            const auto floors = static_cast<double>(rows.size() / 2);
            for (Wall& wall : walls) {
                const float room = wall.length - 2.0F * windows.margin - windows.size.x;
                const double count = room >= 0.0F && floors > 0.0 ? std::floor(static_cast<double>(room) / static_cast<double>(windows.spacing)) + 1.0 : 0.0;
                vertices += (count * 2.0 + 2.0) * (floors * 2.0 + 2.0) + count * floors * 20.0;
                if (vertices > static_cast<double>(kMaxVertices)) {
                    throw std::invalid_argument(std::format("The building needs more than {} vertices. Give it fewer windows or floors.", kMaxVertices));
                }

                wall.windows = static_cast<std::size_t>(count);
                wall.firstWindow = (wall.length - static_cast<float>(count - 1.0) * windows.spacing - windows.size.x) * 0.5F;
            }
        }
        rows.push_back(options.roof.shape == RoofShape::Flat ? top + options.roof.parapetHeight : top);
    }

    [[nodiscard]] float getWindowLeft(const Wall& wall, std::size_t window) const noexcept {
        return wall.firstWindow + static_cast<float>(window) * options.windows->spacing;
    }

    // The places along a wall where its windows start and end, between its two ends.
    [[nodiscard]] std::vector<float> getColumns(const Wall& wall) const {
        std::vector<float> columns{0.0F};
        for (std::size_t window = 0; window < wall.windows; ++window) {
            const float left = getWindowLeft(wall, window);
            columns.push_back(left);
            columns.push_back(left + options.windows->size.x);
        }
        columns.push_back(wall.length);
        return columns;
    }

    [[nodiscard]] static std::vector<math::Vec2> getRow(std::span<const float> columns, float height) {
        std::vector<math::Vec2> places;
        places.reserve(columns.size());
        for (const float column : columns) {
            places.push_back({column, height});
        }
        return places;
    }

    std::uint32_t addRow(const Wall& wall, std::span<const math::Vec2> places) {
        const std::uint32_t first = getVertexCount();
        for (const math::Vec2 place : places) {
            addVertex(wall.getPoint(place), wall.normal, place);
        }
        return first;
    }

    // Every wall has vertices at the same heights at its ends, so the walls close at the corners. The parts below the first windows and above the last ones are fans, which need vertices only along the windows.
    void addWall(const Wall& wall) {
        const std::vector<float> columns = getColumns(wall);
        // The rows stand one after another among the vertices, so a strip finds the row below it one row back.
        const auto count = static_cast<std::uint32_t>(columns.size());
        std::vector<math::Vec2> lower{{0.0F, rows.front()}, {wall.length, rows.front()}};
        const std::uint32_t ground = rows.size() > 2 ? addRow(wall, lower) : 0;
        for (std::size_t row = 1; row + 1 < rows.size(); ++row) {
            lower = getRow(columns, rows[row]);
            const std::uint32_t first = addRow(wall, lower);
            if (row == 1 && rows[1] > rows[0]) {
                geometry.addTriangle({ground, ground + 1, first + count - 1});
                for (std::uint32_t column = count - 1; column > 0; --column) {
                    geometry.addTriangle({ground, first + column, first + column - 1});
                }
            }
            if (row > 1 && rows[row] > rows[row - 1]) {
                // The strips of the windows leave out every second part.
                const std::uint32_t below = first - count;
                const std::uint32_t step = row % 2 == 0 ? 2 : 1;
                for (std::uint32_t column = 0; column + 1 < count; column += step) {
                    geometry.addTriangle({below + column, below + column + 1, first + column + 1});
                    geometry.addTriangle({below + column, first + column + 1, first + column});
                }
            }
        }
        addWallTop(wall, lower);
        addReveals(wall);
    }

    void addWallTop(const Wall& wall, std::vector<math::Vec2> outline) {
        const std::vector<math::Vec2> profile = wall.gable ? getGable(wall) : std::vector<math::Vec2>{{0.0F, rows.back()}, {wall.length, rows.back()}};
        const auto peak = std::ranges::max_element(profile, {}, &math::Vec2::y);
        if (peak->y <= outline.front().y) {
            return;
        }

        const auto apex = static_cast<std::uint32_t>(outline.size()) + static_cast<std::uint32_t>(std::distance(peak, profile.end())) - 1;
        outline.insert(outline.end(), profile.rbegin(), profile.rend());
        const auto count = static_cast<std::uint32_t>(outline.size());
        const std::uint32_t first = addRow(wall, outline);
        for (std::uint32_t step = 1; step + 1 < count; ++step) {
            geometry.addTriangle({first + apex, first + (apex + step) % count, first + (apex + step + 1) % count});
        }
    }

    void addReveals(const Wall& wall) {
        const float depth = wall.windows > 0 ? options.windows->depth : 0.0F;
        if (depth <= 0.0F) {
            return;
        }

        const math::Vec3 back = wall.normal * -depth;
        const math::Vec3 along{wall.along.x, 0.0F, wall.along.y};
        for (std::size_t row = 1; row + 2 < rows.size(); row += 2) {
            for (std::size_t window = 0; window < wall.windows; ++window) {
                const math::Vec2 low{getWindowLeft(wall, window), rows[row]};
                const math::Vec2 high{low.x + options.windows->size.x, rows[row + 1]};
                const math::Vec3 lowLeft = wall.getPoint(low);
                const math::Vec3 lowRight = wall.getPoint({high.x, low.y});
                const math::Vec3 highRight = wall.getPoint(high);
                const math::Vec3 highLeft = wall.getPoint({low.x, high.y});
                addQuad({lowLeft, lowRight, lowRight + back, lowLeft + back}, math::Vec3::up(), low, {high.x, low.y + depth});
                addQuad({highLeft + back, highRight + back, highRight, highLeft}, -math::Vec3::up(), {low.x, high.y - depth}, high);
                addQuad({lowLeft, lowLeft + back, highLeft + back, highLeft}, along, low, {low.x + depth, high.y});
                addQuad({lowRight + back, lowRight, highRight, highRight + back}, -along, {high.x - depth, low.y}, high);
            }
        }
    }

    void addGlass(const Wall& wall) {
        if (wall.windows == 0) {
            return;
        }

        const math::Vec3 back = wall.normal * -options.windows->depth;
        for (std::size_t row = 1; row + 2 < rows.size(); row += 2) {
            for (std::size_t window = 0; window < wall.windows; ++window) {
                const float left = getWindowLeft(wall, window);
                const float right = left + options.windows->size.x;
                addQuad({wall.getPoint({left, rows[row]}) + back, wall.getPoint({right, rows[row]}) + back, wall.getPoint({right, rows[row + 1]}) + back, wall.getPoint({left, rows[row + 1]}) + back}, wall.normal, {0.0F, 0.0F}, {1.0F, 1.0F});
            }
        }
    }

    // Closes the parapet on its top and inside and returns the outlines that it leaves for the roof.
    [[nodiscard]] std::vector<ConvexPlan3D> addParapet() {
        std::vector<std::vector<math::Vec2>> ways;
        float width = options.roof.parapetWidth;
        for (const ConvexPlan3D& loop : loops) {
            const std::size_t count = loop.corners.size();
            std::vector<math::Vec2>& way = ways.emplace_back();
            for (std::size_t corner = 0; corner < count; ++corner) {
                // The way in along which both sides at the corner move by one meter.
                const math::Vec2 before = -loop.getLine((corner + count - 1) % count).normal;
                const math::Vec2 after = -loop.getLine(corner).normal;
                way.push_back((before + after) / std::max(1.0F + math::Vec2::dot(before, after), kNearCorner));
            }
            for (std::size_t corner = 0; corner < count; ++corner) {
                // A side that gets shorter inside keeps half of its length.
                const math::Vec2 side = loop.getEnd(corner) - loop.corners[corner].point;
                const float shrink = math::Vec2::dot(way[corner] - way[(corner + 1) % count], side.getNormalized());
                if (shrink > 0.0F) {
                    width = std::min(width, side.getLength() / (2.0F * shrink));
                }
            }
        }

        std::vector<ConvexPlan3D> inside = loops;
        for (std::size_t loop = 0; loop < loops.size(); ++loop) {
            for (std::size_t corner = 0; corner < loops[loop].corners.size(); ++corner) {
                inside[loop].corners[corner].point += ways[loop][corner] * width;
            }
            for (std::size_t corner = 0; corner < loops[loop].corners.size(); ++corner) {
                addParapetSide(loops[loop], inside[loop], corner);
            }
        }
        return inside;
    }

    void addParapetSide(const ConvexPlan3D& outer, const ConvexPlan3D& inner, std::size_t corner) {
        const float height = rows.back();
        const math::Vec2 start = outer.corners[corner].point;
        const math::Vec2 end = outer.getEnd(corner);
        const math::Vec2 innerStart = inner.corners[corner].point;
        const math::Vec2 innerEnd = inner.getEnd(corner);
        const math::Vec2 normal = outer.getLine(corner).normal;
        const float width = -outer.getLine(corner).getDistance(innerStart);
        addQuad({math::Vec3{end.x, height, end.y}, {start.x, height, start.y}, {innerStart.x, height, innerStart.y}, {innerEnd.x, height, innerEnd.y}}, math::Vec3::up(), {0.0F, 0.0F}, {(end - start).getLength(), width});
        addQuad({math::Vec3{innerStart.x, top, innerStart.y}, {innerEnd.x, top, innerEnd.y}, {innerEnd.x, height, innerEnd.y}, {innerStart.x, height, innerStart.y}}, {-normal.x, 0.0F, -normal.y}, {0.0F, top}, {(innerEnd - innerStart).getLength(), height});
    }

    void addFlatRoof(std::span<const ConvexPlan3D> outlines) {
        const std::uint32_t first = getVertexCount();
        std::vector<std::vector<math::Vec2>> shape;
        for (const ConvexPlan3D& outline : outlines) {
            shape.push_back(outline.getOutline());
            for (const math::Vec2 point : shape.back()) {
                addVertex({point.x, top, point.y}, math::Vec3::up(), point);
            }
        }

        // The roof is seen from the side of `y` where its outlines wind the other way.
        const std::vector<std::uint32_t> triangles = math::Geometry2D::triangulate(shape);
        for (std::size_t corner = 0; corner + 2 < triangles.size(); corner += 3) {
            geometry.addTriangle({first + triangles[corner], first + triangles[corner + 2], first + triangles[corner + 1]});
        }
    }

    // How high the underside of the roof stands over the top of the walls: every line lifts it by its distance, and the lowest one counts.
    [[nodiscard]] float getRise(math::Vec2 point) const noexcept {
        float nearest = std::numeric_limits<float>::max();
        for (const Line& line : slopes) {
            nearest = std::min(nearest, -line.getDistance(point));
        }
        return std::fabs(nearest) <= ConvexPlan3D::kTolerance ? 0.0F : nearest * slope;
    }

    // The line of the underside of the roof along a wall that does not carry it, from its left end to its right one.
    [[nodiscard]] std::vector<math::Vec2> getGable(const Wall& wall) const {
        struct Rise {
            float start = 0.0F;
            float change = 0.0F;
        };

        std::vector<Rise> rises;
        for (const Line& line : slopes) {
            rises.push_back({-line.getDistance(wall.left), -math::Vec2::dot(line.normal, wall.along)});
        }

        // The lowest slope at the left end gives way at each crossing to one that rises less.
        Rise lowest = *std::ranges::min_element(rises, [](const Rise& left, const Rise& right) { return left.start != right.start ? left.start < right.start : left.change < right.change; });
        std::vector<math::Vec2> profile{{0.0F, top + getRise(wall.left)}};
        float place = 0.0F;
        while (true) {
            float next = wall.length - kNearCorner;
            const Rise* crossing = nullptr;
            for (const Rise& rise : rises) {
                const float meets = rise.change < lowest.change ? std::max((rise.start - lowest.start) / (lowest.change - rise.change), place) : wall.length;
                if (meets < next) {
                    next = meets;
                    crossing = &rise;
                }
            }
            if (crossing == nullptr) {
                break;
            }

            lowest = *crossing;
            if (next > place + kNearCorner) {
                place = next;
                profile.push_back({place, top + getRise(wall.left + wall.along * place)});
            }
        }
        profile.push_back({wall.length, top + getRise(wall.right)});
        return profile;
    }

    // The part of the roof where the line of the slope is the nearest one.
    [[nodiscard]] ConvexPlan3D getSlopePart(const ConvexPlan3D& outline, std::size_t slopeIndex) const {
        const Line& line = slopes[slopeIndex];
        ConvexPlan3D part = outline;
        for (std::size_t other = 0; other < slopes.size() && !part.isEmpty(); ++other) {
            const math::Vec2 way = slopes[other].normal - line.normal;
            const float length = way.getLength();
            if (other == slopeIndex || length <= std::numeric_limits<float>::epsilon()) {
                continue;
            }

            const math::Vec2 normal = way / length;
            part = part.cut({line.point - normal * (slopes[other].getDistance(line.point) / length), normal}, kInside);
        }
        return part;
    }

    void addSlopes() {
        const ConvexPlan3D outline = loops.front().outset(options.roof.overhang);
        const float cosine = math::Math::cos(options.roof.pitch);
        const float sine = math::Math::sin(options.roof.pitch);
        for (std::size_t index = 0; index < slopes.size(); ++index) {
            const Line& line = slopes[index];
            ConvexPlan3D part = getSlopePart(outline, index);
            for (ConvexPlan3D::Corner& corner : part.corners) {
                corner.point = joinCorner(corner.point);
            }

            const math::Vec3 normal{line.normal.x * sine, cosine, line.normal.y * sine};
            const math::Vec2 right{line.normal.y, -line.normal.x};
            const auto count = static_cast<std::uint32_t>(part.corners.size());
            const std::uint32_t first = getVertexCount();
            for (const float side : {1.0F, -1.0F}) {
                for (const ConvexPlan3D::Corner& corner : part.corners) {
                    const math::Vec2 place{math::Vec2::dot(corner.point - line.point, right), -line.getDistance(corner.point) / cosine};
                    addVertex(getRoofPoint(corner.point, side > 0.0F), normal * side, place);
                }
            }
            for (std::uint32_t corner = 1; corner + 1 < count; ++corner) {
                geometry.addTriangle({first, first + corner + 1, first + corner});
                geometry.addTriangle({first + count, first + count + corner, first + count + corner + 1});
            }
            for (std::size_t corner = 0; corner < part.corners.size(); ++corner) {
                if (part.corners[corner].side != kInside) {
                    addEave(part.corners[corner].point, part.getEnd(corner));
                }
            }
        }
    }

    void addEave(math::Vec2 start, math::Vec2 end) {
        if (start == end || options.roof.thickness <= 0.0F) {
            return;
        }

        const math::Vec2 along = (end - start).getNormalized();
        addQuad({getRoofPoint(end, false), getRoofPoint(start, false), getRoofPoint(start, true), getRoofPoint(end, true)}, {along.y, 0.0F, -along.x}, {0.0F, 0.0F}, {(end - start).getLength(), options.roof.thickness});
    }

    [[nodiscard]] math::Vec3 getRoofPoint(math::Vec2 point, bool above) const noexcept {
        return {point.x, top + getRise(point) + (above ? options.roof.thickness : 0.0F), point.y};
    }

    // The slopes work out the corners they share each on its own, so the first one gives its place to the others.
    [[nodiscard]] math::Vec2 joinCorner(math::Vec2 point) {
        const auto known = std::ranges::find_if(roofCorners, [point](math::Vec2 corner) { return (corner - point).getLength() <= kNearCorner; });
        return known != roofCorners.end() ? *known : roofCorners.emplace_back(point);
    }

    // The number of a side of a slope inside the roof.
    static constexpr int kInside = -1;

    const Options& options;
    float top = 0.0F;
    float slope = 0.0F;
    std::vector<ConvexPlan3D> loops{};
    std::vector<Wall> walls{};
    std::vector<Line> slopes{};
    std::vector<float> rows{};
    std::vector<math::Vec2> roofCorners{};
    Geometry3D geometry{};
};

Geometry3D BuildingMesher3D::build(std::span<const std::vector<math::Vec2>> plan, const Options& options) {
    check(plan, options);
    return Builder(plan, options).build();
}

void BuildingMesher3D::check(std::span<const std::vector<math::Vec2>> plan, const Options& options) {
    // clang-format off
    const auto isLength = [](float value) { return value >= 0.0F && value <= kMaxLength; };
    // clang-format on
    std::size_t corners = 0;
    for (const std::vector<math::Vec2>& outline : plan) {
        corners += outline.size();
        if (std::ranges::any_of(outline, [&isLength](math::Vec2 point) { return !isLength(std::fabs(point.x)) || !isLength(std::fabs(point.y)); })) {
            throw std::invalid_argument(std::format("The floor plan of a building stays within {:.0f} meters from 0.", kMaxLength));
        }
    }
    if (corners < 3 || corners > kMaxCorners) {
        throw std::invalid_argument(std::format("The floor plan of a building takes from 3 to {} corners, not {}.", kMaxCorners, corners));
    }
    if (options.floors < 1 || options.floors > kMaxFloors) {
        throw std::invalid_argument(std::format("A building has from 1 to {} floors, not {}.", kMaxFloors, options.floors));
    }

    const float groundFloor = options.groundFloorHeight.value_or(options.floorHeight);
    if (!isLength(options.floorHeight) || !isLength(groundFloor) || options.floorHeight == 0.0F || groundFloor == 0.0F) {
        throw std::invalid_argument(std::format("The floors of a building are from above 0 to {:.0f} meters high.", kMaxLength));
    }

    const Roof& roof = options.roof;
    if (!isLength(roof.parapetHeight) || !isLength(roof.parapetWidth) || !isLength(roof.overhang) || !isLength(roof.thickness)) {
        throw std::invalid_argument(std::format("The parapet, the overhang and the thickness of a roof are from 0 to {:.0f} meters.", kMaxLength));
    }
    if (!(roof.pitch >= 0.0F && roof.pitch <= kMaxPitch)) {
        throw std::invalid_argument(std::format("The pitch of a roof runs from 0 to {} radians, not {}.", kMaxPitch, roof.pitch));
    }
    if (!options.windows) {
        return;
    }

    const Windows& windows = *options.windows;
    if (!isLength(windows.size.x) || !isLength(windows.size.y) || windows.size.x == 0.0F || windows.size.y == 0.0F || !isLength(windows.margin) || !isLength(windows.depth)) {
        throw std::invalid_argument(std::format("The windows of a building have a size above 0, and a margin and a depth from 0, of up to {:.0f} meters.", kMaxLength));
    }
    if (!isLength(windows.spacing) || windows.spacing <= windows.size.x) {
        throw std::invalid_argument("The spacing of the windows of a building goes from the middle of one to the middle of the next, so it must be above their width.");
    }

    const float lowest = windows.groundFloor ? std::min(options.floorHeight, groundFloor) : options.floorHeight;
    if (!isLength(windows.sill) || windows.sill + windows.size.y > lowest) {
        throw std::invalid_argument(std::format("A window that starts {} meters over the floor and is {} meters high does not fit a floor of {} meters.", windows.sill, windows.size.y, lowest));
    }
}

} // namespace haylen::procedural3d
