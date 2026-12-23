#include "haylen/3d/procedural/TreeSkeleton3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/Math.hpp"

namespace haylen::procedural3d {

void TreeSkeleton3D::thicken(const Thickness& thickness) {
    if (!(thickness.tipRadius > 0.0F) || !std::isfinite(thickness.tipRadius)) {
        throw std::invalid_argument("The radius of the tips of a tree must be above 0 and finite.");
    }
    if (!(thickness.exponent >= 1.0F && thickness.exponent <= 8.0F)) {
        throw std::invalid_argument("The exponent of the thickness of a tree must be from 1 to 8.");
    }
    if (!(thickness.taper >= 0.0F) || !std::isfinite(thickness.taper)) {
        throw std::invalid_argument("The taper of a tree must be 0 or above and finite.");
    }

    // Every node adds its share to its parent, which stands before it, so one walk from the last node on finds each sum complete.
    const auto exponent = static_cast<double>(thickness.exponent);
    std::vector<double> powers(nodes.size());
    for (std::size_t index = nodes.size(); index-- > 0;) {
        Node& node = nodes[index];
        node.radius = powers[index] == 0.0 ? thickness.tipRadius : static_cast<float>(math::Math::pow(powers[index], 1.0 / exponent));
        if (node.parent != kNoParent) {
            const float below = node.radius + thickness.taper * math::Vec3::distance(node.position, nodes[node.parent].position);
            powers[node.parent] += math::Math::pow(static_cast<double>(below), exponent);
        }
    }
}

void TreeSkeleton3D::validate() const {
    if (nodes.size() > kMaxNodes) {
        throw std::invalid_argument(std::format("A tree holds at most {} nodes, not {}.", kMaxNodes, nodes.size()));
    }

    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const Node& node = nodes[index];
        if (!node.position.isFinite() || !std::isfinite(node.radius) || node.radius < 0.0F) {
            throw std::invalid_argument(std::format("Node {} of the tree needs a finite place and a radius of 0 or above.", index + 1));
        }
        if (node.parent != kNoParent && node.parent >= index) {
            throw std::invalid_argument(std::format("Node {} of the tree must stand after the node it grows from.", index + 1));
        }
    }

    if (std::ranges::any_of(leaves, [this](const Leaf& leaf) { return leaf.node >= nodes.size() || !leaf.direction.isFinite() || leaf.direction.isZero(); })) {
        throw std::invalid_argument("Every leaf of the tree needs a node of the tree and a direction.");
    }
}

} // namespace haylen::procedural3d
