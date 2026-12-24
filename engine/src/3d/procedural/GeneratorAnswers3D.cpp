#include "3d/procedural/GeneratorAnswers3D.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

template <typename Target, typename Value> std::vector<Target> GeneratorAnswers3D::toList(std::span<const Value> values) {
    std::vector<Target> result;
    result.reserve(values.size());
    std::ranges::transform(values, std::back_inserter(result), [](const Value& value) { return core::ContractValues::toC(value); });
    return result;
}

GeneratorAnswers3D::Mesh::Mesh(Geometry3D&& geometry) : positions(toList<HaylenVec3, math::Vec3>(geometry.positions)), normals(toList<HaylenVec3, math::Vec3>(geometry.normals)), uvs(toList<HaylenVec2, math::Vec2>(geometry.uvs)), colors(toList<HaylenColor, math::Color>(geometry.colors)), indices(std::move(geometry.indices)) {
    groups.reserve(geometry.groups.size());
    for (const Geometry3D::Group& group : geometry.groups) {
        groups.push_back(Generators3DClient::Group::toC({.firstIndex = group.firstIndex, .indexCount = group.indexCount, .material = group.material}));
    }
}

Generators3DClient::Geometry GeneratorAnswers3D::Mesh::view() const noexcept {
    return {.positions = positions, .normals = normals, .uvs = uvs, .colors = colors, .indices = indices, .groups = groups};
}

GeneratorAnswers3D::City::City(const CityLayout3D& layout, Mesh&& mesh) : ground(std::move(mesh)) {
    corners.reserve(countCorners(layout));
    streets.reserve(layout.streets.size());
    blocks.reserve(layout.blocks.size());
    lots.reserve(layout.lots.size());
    for (const CityLayout3D::Street& street : layout.streets) {
        streets.push_back(Generators3DClient::CityStreet::toC({.from = street.from, .to = street.to, .width = street.width, .outline = addOutline(street.outline)}));
    }

    for (const CityLayout3D::Block& block : layout.blocks) {
        blocks.push_back(Generators3DClient::CityBlock::toC({.outline = addOutline(block.outline), .yard = addOutline(block.yard)}));
    }

    for (const CityLayout3D::Lot& lot : layout.lots) {
        lots.push_back(Generators3DClient::CityLot::toC({.outline = addOutline(lot.outline), .block = lot.block, .front = lot.front}));
    }
}

Generators3DClient::Planned GeneratorAnswers3D::City::view() const noexcept {
    return {.outcome = Generators3DClient::Outcome::Completed, .streets = streets, .blocks = blocks, .lots = lots, .ground = ground.view()};
}

std::size_t GeneratorAnswers3D::City::countCorners(const CityLayout3D& layout) noexcept {
    std::size_t count = 0;
    for (const CityLayout3D::Street& street : layout.streets) {
        count += street.outline.size();
    }

    for (const CityLayout3D::Block& block : layout.blocks) {
        count += block.outline.size() + block.yard.size();
    }

    for (const CityLayout3D::Lot& lot : layout.lots) {
        count += lot.outline.size();
    }

    return count;
}

// The corners have their room from the start, so a view of the ones added before stays valid.
std::span<const HaylenVec2> GeneratorAnswers3D::City::addOutline(std::span<const math::Vec2> outline) {
    const std::size_t first = corners.size();
    std::ranges::transform(outline, std::back_inserter(corners), [](math::Vec2 corner) { return core::ContractValues::toC(corner); });
    return std::span<const HaylenVec2>(corners).subspan(first);
}

GeneratorAnswers3D::Wood::Wood(const TreeSkeleton3D& tree) {
    nodes.reserve(tree.nodes.size());
    leaves.reserve(tree.leaves.size());
    for (const TreeSkeleton3D::Node& node : tree.nodes) {
        const std::int32_t parent = node.parent == TreeSkeleton3D::kNoParent ? -1 : static_cast<std::int32_t>(node.parent);
        nodes.push_back(Generators3DClient::TreeNode::toC({.position = node.position, .parent = parent, .radius = node.radius}));
    }

    for (const TreeSkeleton3D::Leaf& leaf : tree.leaves) {
        leaves.push_back(Generators3DClient::TreeLeaf::toC({.node = leaf.node, .direction = leaf.direction}));
    }
}

Generators3DClient::Tree GeneratorAnswers3D::Wood::view() const noexcept {
    return {.nodes = nodes, .leaves = leaves};
}

GeneratorAnswers3D::Samples::Samples(const DistanceField3D& field, const std::optional<math::Box3D>& changes) : values(field.getValues().begin(), field.getValues().end()), colors(toList<HaylenColor, math::Color>(field.getColors())), bounds(changes) {}

Generators3DClient::Edited GeneratorAnswers3D::Samples::view() const noexcept {
    return {.outcome = Generators3DClient::Outcome::Completed, .values = values, .colors = colors, .changed = bounds.has_value(), .bounds = bounds.value_or(math::Box3D{})};
}

} // namespace haylen::procedural3d
