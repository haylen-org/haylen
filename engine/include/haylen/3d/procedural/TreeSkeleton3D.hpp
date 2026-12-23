#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// The wood of a plant as points joined to the point they grew from, each with the radius of the wood there, in meters. `LSystem3D` and `SpaceColonization3D` grow one, code builds one of its own, and `TreeMesher3D` gives it bark and leaves.
struct TreeSkeleton3D {
    // The parent of a node that grew from the ground.
    static constexpr std::uint32_t kNoParent = 0xFFFFFFFF;
    static constexpr std::size_t kMaxNodes = 1048576;

    // Every node stands after the one it grew from.
    struct Node {
        math::Vec3 position{};
        std::uint32_t parent = kNoParent;
        float radius = 0.0F;

        friend bool operator==(const Node&, const Node&) = default;
    };

    // A leaf that a rule placed, which grows from a node along a direction of length one.
    struct Leaf {
        std::uint32_t node = 0;
        math::Vec3 direction = math::Vec3::up();

        friend bool operator==(const Leaf&, const Leaf&) = default;
    };

    // How thick the wood grows. Every tip has the tip radius, and where branches meet, the radius below them to the power of the exponent is the sum of theirs, so 2 keeps the area of the wood and a higher exponent gives a slimmer trunk. The taper thickens the wood by that many meters for each meter toward the ground.
    struct Thickness {
        float tipRadius = 0.01F;
        float exponent = 2.3F;
        float taper = 0.005F;
    };

    std::vector<Node> nodes{};
    std::vector<Leaf> leaves{};

    // Gives every node its radius from the tips down. Throws `std::invalid_argument` for a tip radius that is not above 0, an exponent outside 1 to 8, a negative taper, or a value that is not finite.
    void thicken(const Thickness& thickness);

    // Throws `std::invalid_argument` for more than `kMaxNodes` nodes, a node with a place or a radius that is not finite or a negative radius, a node that does not stand after its parent, or a leaf without its node or its direction.
    void validate() const;

    friend bool operator==(const TreeSkeleton3D&, const TreeSkeleton3D&) = default;
};

} // namespace haylen::procedural3d
