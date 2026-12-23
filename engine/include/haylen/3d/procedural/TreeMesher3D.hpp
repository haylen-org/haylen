#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// Wraps the wood of a tree in bark and gives it leaves. The bark is the group of material 0 and the leaves are the group of material 1. The same tree, options and generator state always give the same geometry, to the bit on every platform.
class TreeMesher3D final {
  public:
    // Leaves are flat cards with their stem at the bottom of their picture. They stand on wood that is at most as thick as the largest radius, `spacing` meters apart along it, and wherever a rule placed one. A card leans away from its twig by the tilt in radians, its size varies by up to the variation, and several cards share one stem as a cross. The roundness bends the normals from the card at 0 to straight out of the middle of the crown at 1, so a crown of flat cards shades as one soft volume.
    struct Leaves {
        math::Vec2 size{0.1F, 0.14F};
        float spacing = 0.06F;
        float maxRadius = 0.02F;
        float tilt = 0.9F;
        float variation = 0.25F;
        int cards = 1;
        float roundness = 0.7F;
    };

    // The thickest wood has that many sides and thinner wood fewer, down to 3. Wood thinner than the smallest radius is left out, which with fewer sides makes the tree of a farther level of detail. The picture of the bark repeats every `barkLength` meters along the wood and as often around it as its girth needs. Without leaves the tree is bare.
    struct Options {
        int sides = 8;
        float minRadius = 0.0F;
        float barkLength = 1.0F;
        std::optional<Leaves> leaves{};
    };

    static constexpr int kMaxSides = 64;
    static constexpr int kMaxCards = 8;
    static constexpr std::size_t kMaxVertices = 16777216;

    // Every branch runs on as the thickest branch that grows out of it, and the others start inside its wood, where their bark stays open. Every tip closes. Throws `std::invalid_argument` for a skeleton that `TreeSkeleton3D::validate` refuses, options out of their range, or more than `kMaxVertices` vertices.
    [[nodiscard]] static Geometry3D build(const TreeSkeleton3D& tree, const Options& options, math::Random& random);

  private:
    class Builder;

    static void check(const Options& options);
};

} // namespace haylen::procedural3d
