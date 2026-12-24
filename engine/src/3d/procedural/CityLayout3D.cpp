#include "haylen/3d/procedural/CityLayout3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/procedural/ConvexPlan3D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

class CityLayout3D::Planner final {
  public:
    Planner(const Options& cityOptions, math::Random& generator) : options(cityOptions), random(generator) {}

    [[nodiscard]] CityLayout3D plan(ConvexPlan3D outline) {
        std::vector<Piece> pieces{{std::move(outline), 0}};
        while (!pieces.empty()) {
            Piece piece = std::move(pieces.back());
            pieces.pop_back();
            if (!divideByStreet(piece, pieces)) {
                addBlock(piece.plan);
            }
            checkCount(pieces.size());
        }

        std::ranges::stable_sort(joints, {}, &Joint::street);
        for (std::size_t street = 0; street < city.streets.size(); ++street) {
            city.streets[street].outline = joinOutline(static_cast<int>(street));
        }
        return std::move(city);
    }

  private:
    // The number of a side between two lots, and of the outline of the city, while a street has its place among the streets.
    static constexpr int kBetweenLots = -2;
    static constexpr int kCityEdge = -1;

    static constexpr float kMostShift = 0.25F;
    static constexpr float kMostTurn = 0.35F;

    // How far in meters the end of a street may lie from the side of the street that it meets.
    static constexpr float kJoinTolerance = 0.01F;

    struct Piece {
        ConvexPlan3D plan{};
        int level = 0;
    };

    // The end of a street on the side of another one.
    struct Joint {
        int street = 0;
        math::Vec2 point{};
    };

    struct Halves {
        ConvexPlan3D behind{};
        ConvexPlan3D ahead{};
    };

    [[nodiscard]] float drawArea(float area) {
        return area * (1.0F - options.variation * random.nextFloat());
    }

    [[nodiscard]] float drawShift() {
        return (random.nextFloat() * 2.0F - 1.0F) * kMostShift * options.irregularity;
    }

    void checkCount(std::size_t waiting) const {
        if (city.blocks.size() + city.lots.size() + waiting > kMaxLots) {
            throw std::invalid_argument(std::format("The city holds more than {} blocks and lots. Give it a smaller outline or larger lots.", kMaxLots));
        }
    }

    [[nodiscard]] bool isLot(const ConvexPlan3D& plan) const {
        return !plan.isEmpty() && plan.getFrame().width >= options.minLotWidth && findFront(plan).has_value();
    }

    // The longest side on the sidewalk, when it is as wide as a lot must be.
    [[nodiscard]] std::optional<std::uint32_t> findFront(const ConvexPlan3D& plan) const {
        std::optional<std::uint32_t> front;
        float longest = options.minLotWidth;
        for (std::size_t corner = 0; corner < plan.corners.size(); ++corner) {
            const float length = (plan.getEnd(corner) - plan.corners[corner].point).getLength();
            if (plan.corners[corner].side != kBetweenLots && (front ? length > longest : length >= longest)) {
                front = static_cast<std::uint32_t>(corner);
                longest = length;
            }
        }
        return front;
    }

    // Cuts the piece by a street across its longer way, off its middle as the irregularity asks for or in the middle where that leaves no room for lots on both sides.
    [[nodiscard]] bool divideByStreet(const Piece& piece, std::vector<Piece>& pieces) {
        const float target = drawArea(options.blockArea);
        const float shift = drawShift();
        const float turn = (random.nextFloat() * 2.0F - 1.0F) * kMostTurn * options.irregularity;
        if (piece.plan.getArea() <= target) {
            return false;
        }

        const ConvexPlan3D::Frame frame = piece.plan.getFrame();
        const float width = piece.level < options.avenues ? options.avenueWidth : options.streetWidth;
        const math::Vec2 turned = frame.along * math::Math::cos(turn) + math::Vec2{-frame.along.y, frame.along.x} * math::Math::sin(turn);
        const std::array<ConvexPlan3D::Line, 2> lines{{{frame.center + frame.along * (frame.length * shift), turned}, {frame.center, frame.along}}};
        for (const ConvexPlan3D::Line& line : lines) {
            if (addStreet(piece, line, width, pieces)) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool addStreet(const Piece& piece, const ConvexPlan3D::Line& line, float width, std::vector<Piece>& pieces) {
        const int street = static_cast<int>(city.streets.size());
        const math::Vec2 half = line.normal * (width * 0.5F);
        const ConvexPlan3D::Line firstSide{line.point - half, line.normal};
        const ConvexPlan3D::Line secondSide{line.point + half, line.normal};
        Halves halves{piece.plan.cut(firstSide, street), piece.plan.cut(secondSide.getReversed(), street)};
        if (!isLot(halves.behind.inset(options.sidewalk)) || !isLot(halves.ahead.inset(options.sidewalk))) {
            return false;
        }

        ConvexPlan3D ground = piece.plan.cut(secondSide, street).cut(firstSide.getReversed(), street);
        const ConvexPlan3D middle = piece.plan.cut(line, street);
        const auto end = std::ranges::find(middle.corners, street, &ConvexPlan3D::Corner::side);
        const auto corner = static_cast<std::size_t>(std::distance(middle.corners.begin(), end));
        for (std::size_t side = 0; side < ground.corners.size(); ++side) {
            const int other = ground.corners[side].side;
            if (other != street && other >= 0) {
                joints.push_back({other, ground.corners[side].point});
                joints.push_back({other, ground.getEnd(side)});
            }
        }

        city.streets.push_back({.from = middle.corners[corner].point, .to = middle.getEnd(corner), .width = width});
        grounds.push_back(std::move(ground));
        pieces.push_back({std::move(halves.behind), piece.level + 1});
        pieces.push_back({std::move(halves.ahead), piece.level + 1});
        return true;
    }

    void addBlock(const ConvexPlan3D& plan) {
        const auto block = static_cast<std::uint32_t>(city.blocks.size());
        const ConvexPlan3D yard = plan.inset(options.sidewalk);
        city.blocks.push_back({plan.getOutline(), yard.getOutline()});
        if (!isLot(yard)) {
            return;
        }

        std::vector<ConvexPlan3D> parts{yard};
        while (!parts.empty()) {
            const ConvexPlan3D part = std::move(parts.back());
            parts.pop_back();
            const float target = drawArea(options.lotArea);
            const float shift = drawShift();
            const std::optional<Halves> halves = part.getArea() > target ? divideLot(part, shift) : std::nullopt;
            if (halves) {
                parts.push_back(halves->ahead);
                parts.push_back(halves->behind);
            } else {
                city.lots.push_back({part.getOutline(), block, findFront(part).value_or(0)});
            }
            checkCount(parts.size());
        }
    }

    // Cuts a lot across its longer way, or across the other one where that would leave a lot without a front.
    [[nodiscard]] std::optional<Halves> divideLot(const ConvexPlan3D& part, float shift) const {
        const ConvexPlan3D::Frame frame = part.getFrame();
        const math::Vec2 across{-frame.along.y, frame.along.x};
        const std::array<ConvexPlan3D::Line, 4> lines{{
            {frame.center + frame.along * (frame.length * shift), frame.along},
            {frame.center, frame.along},
            {frame.center + across * (frame.width * shift), across},
            {frame.center, across},
        }};
        for (const ConvexPlan3D::Line& line : lines) {
            Halves halves{part.cut(line, kBetweenLots), part.cut(line.getReversed(), kBetweenLots)};
            if (isLot(halves.behind) && isLot(halves.ahead)) {
                return halves;
            }
        }
        return std::nullopt;
    }

    // The outline of a street with a corner at every end of another street on its sides, so the ground has no crack where they meet.
    [[nodiscard]] std::vector<math::Vec2> joinOutline(int street) const {
        const ConvexPlan3D& ground = grounds[static_cast<std::size_t>(street)];
        const auto [first, last] = std::ranges::equal_range(joints, street, {}, &Joint::street);
        std::vector<math::Vec2> outline;
        for (std::size_t corner = 0; corner < ground.corners.size(); ++corner) {
            const math::Vec2 start = ground.corners[corner].point;
            outline.push_back(start);
            if (ground.corners[corner].side != street) {
                continue;
            }

            const math::Vec2 side = ground.getEnd(corner) - start;
            const float length = side.getLength();
            const ConvexPlan3D::Line line = ground.getLine(corner);
            std::vector<std::pair<float, math::Vec2>> stops;
            for (auto joint = first; joint != last; ++joint) {
                const float place = math::Vec2::dot(joint->point - start, side) / length;
                if (std::fabs(line.getDistance(joint->point)) <= kJoinTolerance && place > ConvexPlan3D::kTolerance && place < length - ConvexPlan3D::kTolerance) {
                    stops.emplace_back(place, joint->point);
                }
            }

            std::ranges::stable_sort(stops, {}, &std::pair<float, math::Vec2>::first);
            for (const auto& [place, point] : stops) {
                if (outline.back() != point) {
                    outline.push_back(point);
                }
            }
        }
        return outline;
    }

    const Options& options;
    math::Random& random;
    CityLayout3D city{};
    std::vector<ConvexPlan3D> grounds{};
    std::vector<Joint> joints{};
};

class CityLayout3D::GroundBuilder final {
  public:
    explicit GroundBuilder(float height) : curb(height) {}

    void addStreet(const Street& street) {
        const math::Vec2 along = (street.to - street.from).getNormalized();
        const math::Vec2 across{-along.y, along.x};
        // clang-format off
        const auto toPicture = [&](math::Vec2 point) {
            return math::Vec2{0.5F + math::Vec2::dot(point - street.from, across) / street.width, math::Vec2::dot(point - street.from, along) / street.width};
        };
        // clang-format on

        // The triangles meet in the middle, because the corners where other streets meet lie on straight sides.
        const std::uint32_t first = getVertexCount();
        const auto count = static_cast<std::uint32_t>(street.outline.size());
        math::Vec2 middle{};
        for (const math::Vec2 point : street.outline) {
            addVertex(point, 0.0F, math::Vec3::up(), toPicture(point));
            middle += (point - street.from) / static_cast<float>(count);
        }
        middle += street.from;
        addVertex(middle, 0.0F, math::Vec3::up(), toPicture(middle));
        for (std::uint32_t corner = 0; corner < count; ++corner) {
            geometry.addTriangle({first + count, first + (corner + 1) % count, first + corner});
        }
    }

    void addSidewalk(const Block& block) {
        // A city without sidewalks keeps the curbs around its yards, and a yard that fills its block leaves no ring for the ground.
        if (block.yard != block.outline) {
            std::vector<std::vector<math::Vec2>> shape{block.outline};
            if (!block.yard.empty()) {
                shape.emplace_back(block.yard.rbegin(), block.yard.rend());
            }
            addFlat(shape);
        }

        for (std::size_t corner = 0; corner < block.outline.size(); ++corner) {
            addCurb(block.outline[corner], block.outline[(corner + 1) % block.outline.size()]);
        }
    }

    void addFlat(const std::vector<std::vector<math::Vec2>>& shape) {
        const std::uint32_t first = getVertexCount();
        for (const std::vector<math::Vec2>& outline : shape) {
            for (const math::Vec2 point : outline) {
                addVertex(point, curb, math::Vec3::up(), point);
            }
        }

        // The ground is seen from the side of `y` where its outlines wind the other way.
        const std::vector<std::uint32_t> triangles = math::Geometry2D::triangulate(shape);
        for (std::size_t corner = 0; corner + 2 < triangles.size(); corner += 3) {
            geometry.addTriangle({first + triangles[corner], first + triangles[corner + 2], first + triangles[corner + 1]});
        }
    }

    Geometry3D geometry{};

  private:
    static constexpr float kCurbDepth = 0.1F;

    [[nodiscard]] std::uint32_t getVertexCount() const noexcept {
        return static_cast<std::uint32_t>(geometry.positions.size());
    }

    void addVertex(math::Vec2 point, float height, math::Vec3 normal, math::Vec2 picture) {
        geometry.positions.push_back({point.x, height, point.y});
        geometry.normals.push_back(normal);
        geometry.uvs.push_back(picture);
    }

    // The curb goes a little under the street, so no gap opens where the corner of a block lies on the side of a street.
    void addCurb(math::Vec2 start, math::Vec2 end) {
        const std::uint32_t first = getVertexCount();
        const math::Vec2 along = (end - start).getNormalized();
        const math::Vec3 normal{along.y, 0.0F, -along.x};
        const float length = (end - start).getLength();
        addVertex(end, -kCurbDepth, normal, {0.0F, -kCurbDepth});
        addVertex(start, -kCurbDepth, normal, {length, -kCurbDepth});
        addVertex(start, curb, normal, {length, curb});
        addVertex(end, curb, normal, {0.0F, curb});
        geometry.addTriangle({first, first + 1, first + 2});
        geometry.addTriangle({first, first + 2, first + 3});
    }

    float curb = 0.0F;
};

CityLayout3D CityLayout3D::plan(const Options& options, math::Random& random) {
    check(options);
    ConvexPlan3D outline = ConvexPlan3D::fromOutline(options.outline, -1);
    if (!outline.isConvex()) {
        throw std::invalid_argument("The outline of a city must be convex. Split another shape into convex pieces and plan a city on each.");
    }
    return Planner(options, random).plan(std::move(outline));
}

Geometry3D CityLayout3D::buildGround(const GroundOptions& options) const {
    if (!(options.curb >= 0.0F && options.curb <= kMaxCoordinate)) {
        throw std::invalid_argument(std::format("The height of the curbs runs from 0 to {:.0f} meters.", kMaxCoordinate));
    }

    GroundBuilder builder(options.curb);
    for (const Street& street : streets) {
        builder.addStreet(street);
    }
    builder.geometry.closeGroup(0);
    for (const Block& block : blocks) {
        builder.addSidewalk(block);
    }
    builder.geometry.closeGroup(1);
    for (const Block& block : blocks) {
        if (!block.yard.empty()) {
            builder.addFlat({block.yard});
        }
    }
    builder.geometry.closeGroup(2);
    return std::move(builder.geometry);
}

void CityLayout3D::check(const Options& options) {
    if (options.outline.size() < 3 || options.outline.size() > kMaxCorners) {
        throw std::invalid_argument(std::format("The outline of a city takes from 3 to {} corners, not {}.", kMaxCorners, options.outline.size()));
    }
    if (std::ranges::any_of(options.outline, [](math::Vec2 point) { return !(std::fabs(point.x) <= kMaxCoordinate && std::fabs(point.y) <= kMaxCoordinate); })) {
        throw std::invalid_argument(std::format("The outline of a city stays within {:.0f} meters from 0.", kMaxCoordinate));
    }
    for (const float width : {options.streetWidth, options.avenueWidth, options.minLotWidth}) {
        if (!(width >= 1.0F && width <= kMaxCoordinate)) {
            throw std::invalid_argument(std::format("The streets, the avenues and the lots of a city are from 1 to {:.0f} meters wide, not {}.", kMaxCoordinate, width));
        }
    }
    if (!(options.sidewalk >= 0.0F && options.sidewalk <= kMaxCoordinate)) {
        throw std::invalid_argument(std::format("The sidewalks of a city are from 0 to {:.0f} meters wide, not {}.", kMaxCoordinate, options.sidewalk));
    }
    if (!(options.blockArea > 0.0F && options.lotArea > 0.0F) || !std::isfinite(options.blockArea) || !std::isfinite(options.lotArea)) {
        throw std::invalid_argument("The areas of the blocks and the lots of a city must be above 0 and finite.");
    }
    if (options.avenues < 0 || options.avenues > kMaxAvenues) {
        throw std::invalid_argument(std::format("From 0 to {} levels of the streets of a city are avenues, not {}.", kMaxAvenues, options.avenues));
    }
    if (!(options.variation >= 0.0F && options.variation < 1.0F) || !(options.irregularity >= 0.0F && options.irregularity <= 1.0F)) {
        throw std::invalid_argument("The variation of a city must be from 0 to below 1, and its irregularity from 0 to 1.");
    }
}

} // namespace haylen::procedural3d
