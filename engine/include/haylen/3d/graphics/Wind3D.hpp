#pragma once

#include <array>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The wind of a scene that the foliage surface shader of the engine sways grass, bushes and trees in, with gusts that roll across the world and the flutter of the leaves, and the benders that push the stems aside, such as characters that walk through the grass. An app keeps one wind for its scene and writes it into every foliage material, each frame its benders move.
class Wind3D final {
  public:
    // A sphere in the world that pushes the stems inside it away from its center, and none while its radius is 0.
    struct Bender {
        math::Vec3 center{};
        float radius = 0.0F;
    };

    // The most benders that the foliage surface shader reads.
    static constexpr std::size_t kMaxBenders = 4;

    // The direction of the wind on the ground, which needs no length, its strength in meters of sway at the bend height, its frequency in waves per second, the length of its gusts in meters, the share of the flutter of the leaves from 0 to 1 and the bend height in meters, the height in the space of the meshes where the sway reaches its strength.
    math::Vec3 direction{1.0F, 0.0F, 0.0F};
    float strength = 0.1F;
    float frequency = 0.5F;
    float gustLength = 12.0F;
    float flutter = 0.3F;
    float bendHeight = 1.0F;
    std::array<Bender, kMaxBenders> benders{};

    // Writes the wind into the uniforms of a material, without allocating. Throws `std::invalid_argument` for a material whose shader has no wind of foliage, and for numbers that are not finite, a strength, frequency or flutter below 0, a flutter above 1, a gust length or bend height that is not above 0 or a radius below 0.
    void writeTo(Material3D& material) const;
};

} // namespace haylen::graphics3d
