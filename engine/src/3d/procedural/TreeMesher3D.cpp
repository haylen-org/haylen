#include "haylen/3d/procedural/TreeMesher3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

class TreeMesher3D::Builder final {
  public:
    Builder(const TreeSkeleton3D& skeleton, const Options& meshOptions, math::Random& generator) : tree(skeleton), options(meshOptions), random(generator) {}

    [[nodiscard]] Geometry3D build() {
        findHeirs();
        for (std::uint32_t node = 0; node < tree.nodes.size(); ++node) {
            const std::uint32_t parent = tree.nodes[node].parent;
            if (parent == TreeSkeleton3D::kNoParent || heirs[parent] != node) {
                wrapBranch(node);
            }
        }

        const auto bark = static_cast<std::uint32_t>(geometry.indices.size());
        if (options.leaves) {
            addLeaves(*options.leaves);
        }

        const auto total = static_cast<std::uint32_t>(geometry.indices.size());
        if (bark > 0) {
            geometry.groups.push_back({0, bark, 0});
        }
        if (total > bark) {
            geometry.groups.push_back({bark, total - bark, 1});
        }
        return std::move(geometry);
    }

  private:
    struct Point {
        math::Vec3 position{};
        float radius = 0.0F;
    };

    // Where a leaf grows, the way it points and the way that its card is wide.
    struct Stem {
        math::Vec3 position{};
        math::Vec3 direction{};
        math::Vec3 across{};
    };

    // Any direction at a right angle to one of length one.
    [[nodiscard]] static math::Vec3 getAcross(math::Vec3 direction) {
        const math::Vec3 other = std::fabs(direction.x) < 0.8F ? math::Vec3::right() : math::Vec3::up();
        return math::Vec3::cross(direction, other).getNormalized();
    }

    // The thickest child of every node, which its branch runs on as, the first of several as thick.
    void findHeirs() {
        heirs.assign(tree.nodes.size(), TreeSkeleton3D::kNoParent);
        for (std::uint32_t node = 0; node < tree.nodes.size(); ++node) {
            thickest = std::max(thickest, tree.nodes[node].radius);
            const std::uint32_t parent = tree.nodes[node].parent;
            if (parent != TreeSkeleton3D::kNoParent && (heirs[parent] == TreeSkeleton3D::kNoParent || tree.nodes[node].radius > tree.nodes[heirs[parent]].radius)) {
                heirs[parent] = node;
            }
        }
    }

    // The wood above a fork is thinner at once, so it thins from the radius below it by at most the flare for each meter, as a real fork does, and no shoulder shows where the nodes stand close together.
    void addPoint(math::Vec3 position, float radius) {
        constexpr float kFlare = 0.35F;
        if (branch.empty()) {
            branch.push_back({position, radius});
        } else if (branch.back().position != position) {
            branch.push_back({position, std::max(radius, branch.back().radius - kFlare * math::Vec3::distance(branch.back().position, position))});
        }
    }

    // Collects the points of the branch that starts at the node, from inside the wood that it grows out of to its tip.
    void followBranch(std::uint32_t start) {
        branch.clear();
        const TreeSkeleton3D::Node& first = tree.nodes[start];
        if (first.parent != TreeSkeleton3D::kNoParent) {
            addPoint(tree.nodes[first.parent].position, first.radius);
        }

        for (std::uint32_t node = start; node != TreeSkeleton3D::kNoParent && tree.nodes[node].radius >= options.minRadius; node = heirs[node]) {
            addPoint(tree.nodes[node].position, tree.nodes[node].radius);
        }
    }

    void wrapBranch(std::uint32_t start) {
        followBranch(start);
        if (branch.size() < 2) {
            return;
        }

        const float share = thickest > 0.0F ? std::sqrt(branch.front().radius / thickest) : 0.0F;
        const int sides = std::clamp(static_cast<int>(std::lround(static_cast<float>(options.sides) * share)), 3, options.sides);
        const float repeats = std::max(1.0F, std::round(branch.front().radius * math::Math::kTau / options.barkLength));
        checkRoom(branch.size() * (static_cast<std::size_t>(sides) + 1) + 1);

        math::Vec3 facing = getAcross((branch[1].position - branch[0].position).getNormalized());
        float length = 0.0F;
        float untilLeaf = options.leaves ? options.leaves->spacing * 0.5F : 0.0F;
        for (std::size_t place = 0; place < branch.size(); ++place) {
            const math::Vec3 before = place > 0 ? (branch[place].position - branch[place - 1].position).getNormalized() : math::Vec3{};
            const math::Vec3 after = place + 1 < branch.size() ? (branch[place + 1].position - branch[place].position).getNormalized() : math::Vec3{};
            const math::Vec3 bisector = before + after;
            const math::Vec3 along = bisector.getLengthSquared() > 1e-6F ? bisector.getNormalized() : before;

            // The ring turns only as much as the branch bends, so the bark never twists.
            const math::Vec3 flat = facing - along * math::Vec3::dot(facing, along);
            facing = flat.getLengthSquared() > 1e-6F ? flat.getNormalized() : getAcross(along);
            if (place > 0) {
                length += math::Vec3::distance(branch[place].position, branch[place - 1].position);
                spreadLeaves(branch[place - 1], branch[place], untilLeaf);
            }

            addRing(place, along, facing, sides, repeats, length);
        }
        closeTip(sides, repeats, length);
    }

    void addRing(std::size_t place, math::Vec3 along, math::Vec3 facing, int sides, float repeats, float length) {
        const Point& point = branch[place];
        const float slope = getSlope(place);
        const math::Vec3 aside = math::Vec3::cross(along, facing);
        const auto ring = static_cast<std::uint32_t>(geometry.positions.size());
        for (int side = 0; side <= sides; ++side) {
            const float share = static_cast<float>(side) / static_cast<float>(sides);
            const float angle = side == sides ? 0.0F : share * math::Math::kTau;
            const math::Vec3 outward = facing * math::Math::cos(angle) + aside * math::Math::sin(angle);
            addVertex(point.position + outward * point.radius, (outward + along * slope).getNormalized(), {share * repeats, -length / options.barkLength});
        }

        const auto width = static_cast<std::uint32_t>(sides) + 1;
        for (std::uint32_t side = 0; place > 0 && side + 1 < width; ++side) {
            const std::uint32_t corner = ring - width + side;
            geometry.addTriangle({corner, corner + 1, corner + width + 1});
            geometry.addTriangle({corner, corner + width + 1, corner + width});
        }
    }

    // How many meters the wood thins for each meter of the branch around a point.
    [[nodiscard]] float getSlope(std::size_t place) const noexcept {
        const std::size_t first = place > 0 ? place - 1 : 0;
        const std::size_t last = std::min(place + 1, branch.size() - 1);
        float length = 0.0F;
        for (std::size_t point = first; point < last; ++point) {
            length += math::Vec3::distance(branch[point].position, branch[point + 1].position);
        }
        return (branch[first].radius - branch[last].radius) / length;
    }

    void closeTip(int sides, float repeats, float length) {
        const Point& last = branch.back();
        const math::Vec3 along = (last.position - branch[branch.size() - 2].position).getNormalized();
        const auto tip = static_cast<std::uint32_t>(geometry.positions.size());
        const auto width = static_cast<std::uint32_t>(sides) + 1;
        addVertex(last.position + along * last.radius, along, {repeats * 0.5F, -(length + last.radius) / options.barkLength});
        for (std::uint32_t side = 0; side + 1 < width; ++side) {
            geometry.addTriangle({tip - width + side, tip - width + side + 1, tip});
        }
    }

    // Places the leaves between two points of a branch, each turned from the one before it by the golden angle, as most plants grow theirs so none stands in the shade of the next.
    void spreadLeaves(const Point& from, const Point& to, float& untilLeaf) {
        if (!options.leaves || to.radius > options.leaves->maxRadius) {
            return;
        }

        const Leaves& leaves = *options.leaves;
        const float length = math::Vec3::distance(from.position, to.position);
        const math::Vec3 along = (to.position - from.position).getNormalized();
        const math::Vec3 facing = getAcross(along);
        const math::Vec3 aside = math::Vec3::cross(along, facing);
        const auto count = static_cast<std::size_t>(std::clamp(std::ceil((length - untilLeaf) / leaves.spacing), 0.0F, static_cast<float>(kMaxVertices)));
        checkRoom((stems.size() + count) * 4 * static_cast<std::size_t>(leaves.cards));
        for (std::size_t leaf = 0; leaf < count; ++leaf) {
            constexpr float kGoldenAngle = 2.3999632F;
            roll = math::Math::wrapAngle(roll + kGoldenAngle + random.range(-0.3F, 0.3F));
            const float reach = std::min(untilLeaf + leaves.spacing * static_cast<float>(leaf), length);
            const math::Vec3 outward = facing * math::Math::cos(roll) + aside * math::Math::sin(roll);
            const math::Vec3 direction = along * math::Math::cos(leaves.tilt) + outward * math::Math::sin(leaves.tilt);
            stems.push_back({from.position + along * reach + outward * math::Math::lerp(from.radius, to.radius, reach / length), direction, math::Vec3::cross(along, outward)});
        }
        untilLeaf += leaves.spacing * static_cast<float>(count) - length;
    }

    void addLeaves(const Leaves& leaves) {
        for (const TreeSkeleton3D::Leaf& leaf : tree.leaves) {
            const math::Vec3 direction = leaf.direction.getNormalized();
            stems.push_back({tree.nodes[leaf.node].position, direction, getAcross(direction)});
        }
        checkRoom(stems.size() * 4 * static_cast<std::size_t>(leaves.cards));

        math::Vec3 middle{};
        for (const Stem& stem : stems) {
            middle += stem.position / static_cast<float>(stems.size());
        }

        for (const Stem& stem : stems) {
            const float scale = 1.0F + random.range(-leaves.variation, leaves.variation);
            const math::Vec3 out = stem.position + stem.direction * (leaves.size.y * 0.5F) - middle;
            const math::Vec3 outward = out.getLengthSquared() > 1e-8F ? out.getNormalized() : stem.direction;
            for (int card = 0; card < leaves.cards; ++card) {
                const float angle = math::Math::kPi * static_cast<float>(card) / static_cast<float>(leaves.cards);
                const math::Vec3 across = stem.across * math::Math::cos(angle) + math::Vec3::cross(stem.direction, stem.across) * math::Math::sin(angle);
                addCard({stem.position, stem.direction, across}, outward, leaves, scale);
            }
        }
    }

    // The front of a card looks out of the crown, so the side that a person sees most has its normals on its own side.
    void addCard(const Stem& stem, math::Vec3 outward, const Leaves& leaves, float scale) {
        const math::Vec3 side = math::Vec3::cross(stem.across, stem.direction);
        const float turn = math::Vec3::dot(side, outward) >= 0.0F ? 1.0F : -1.0F;
        const math::Vec3 across = stem.across * (turn * leaves.size.x * 0.5F * scale);
        const math::Vec3 up = stem.direction * (leaves.size.y * scale);
        const math::Vec3 blended = side * (turn * (1.0F - leaves.roundness)) + outward * leaves.roundness;
        const math::Vec3 normal = blended.getLengthSquared() > 1e-6F ? blended.getNormalized() : side * turn;

        const auto corner = static_cast<std::uint32_t>(geometry.positions.size());
        addVertex(stem.position - across, normal, {0.0F, 1.0F});
        addVertex(stem.position + across, normal, {1.0F, 1.0F});
        addVertex(stem.position + across + up, normal, {1.0F, 0.0F});
        addVertex(stem.position - across + up, normal, {0.0F, 0.0F});
        geometry.addTriangle({corner, corner + 1, corner + 2});
        geometry.addTriangle({corner, corner + 2, corner + 3});
    }

    void addVertex(math::Vec3 position, math::Vec3 normal, math::Vec2 uv) {
        geometry.positions.push_back(position);
        geometry.normals.push_back(normal);
        geometry.uvs.push_back(uv);
    }

    // Throws before the vertices that a step adds would pass the most that a tree takes.
    void checkRoom(std::size_t count) const {
        if (geometry.positions.size() + count > kMaxVertices) {
            throw std::invalid_argument(std::format("The mesh of the tree needs more than {} vertices. Give it fewer sides, a larger smallest radius or fewer leaves.", kMaxVertices));
        }
    }

    const TreeSkeleton3D& tree;
    const Options& options;
    math::Random& random;
    std::vector<std::uint32_t> heirs;
    std::vector<Point> branch;
    std::vector<Stem> stems;
    float thickest = 0.0F;
    float roll = 0.0F;
    Geometry3D geometry;
};

Geometry3D TreeMesher3D::build(const TreeSkeleton3D& tree, const Options& options, math::Random& random) {
    check(options);
    tree.validate();
    return Builder(tree, options, random).build();
}

void TreeMesher3D::check(const Options& options) {
    if (options.sides < 3 || options.sides > kMaxSides) {
        throw std::invalid_argument(std::format("The bark of a tree takes from 3 to {} sides, not {}.", kMaxSides, options.sides));
    }
    if (!(options.minRadius >= 0.0F) || !std::isfinite(options.minRadius)) {
        throw std::invalid_argument("The smallest radius of the wood must be 0 or above and finite.");
    }
    if (!(options.barkLength > 0.0F) || !std::isfinite(options.barkLength)) {
        throw std::invalid_argument("The length of the bark picture must be above 0 and finite.");
    }
    if (!options.leaves) {
        return;
    }

    const Leaves& leaves = *options.leaves;
    if (!(leaves.size.x > 0.0F && leaves.size.y > 0.0F && leaves.spacing > 0.0F) || !std::isfinite(leaves.size.x) || !std::isfinite(leaves.size.y) || !std::isfinite(leaves.spacing)) {
        throw std::invalid_argument("The size and the spacing of leaves must be above 0 and finite.");
    }
    if (!(leaves.maxRadius >= 0.0F) || !std::isfinite(leaves.maxRadius) || !std::isfinite(leaves.tilt)) {
        throw std::invalid_argument("The largest radius of wood with leaves must be 0 or above and finite, and the tilt of the leaves finite.");
    }
    if (!(leaves.variation >= 0.0F && leaves.variation < 1.0F) || !(leaves.roundness >= 0.0F && leaves.roundness <= 1.0F)) {
        throw std::invalid_argument("The variation of leaves must be from 0 to below 1, and their roundness from 0 to 1.");
    }
    if (leaves.cards < 1 || leaves.cards > kMaxCards) {
        throw std::invalid_argument(std::format("A leaf takes from 1 to {} cards, not {}.", kMaxCards, leaves.cards));
    }
}

} // namespace haylen::procedural3d
