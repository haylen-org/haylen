#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class Renderer3D;

// The wind of a scene that the foliage surface shader of the engine sways grass, bushes and trees in, with gusts that roll across the world and the flutter of the leaves, and the benders that push the stems aside, such as characters that walk through the grass. An app keeps one wind for its scene and writes it into every foliage material, each frame its benders move, and once into the renderer for the surfaces that share the wind of the scene, such as fur.
class Wind3D final {
  public:
    // A sphere in the world that pushes the stems inside it away from its center, and none while its radius is 0.
    struct Bender {
        math::Vec3 center{};
        float radius = 0.0F;
    };

    // The most benders that the foliage surface shader reads.
    static constexpr std::size_t kMaxBenders = 4;

    // The collection of the parameters of the renderer that holds the wind of the scene, which the block `scene_haylen_wind` of a surface shader reads.
    static constexpr std::string_view kCollection = "haylen_wind";

    // The direction of the wind on the ground, which needs no length, its strength in meters of sway at the bend height, its frequency in waves per second, the length of its gusts in meters, the share of the flutter of the leaves from 0 to 1 and the bend height in meters, the height in the space of the meshes where the sway reaches its strength.
    math::Vec3 direction{1.0F, 0.0F, 0.0F};
    float strength = 0.1F;
    float frequency = 0.5F;
    float gustLength = 12.0F;
    float flutter = 0.3F;
    float bendHeight = 1.0F;
    std::array<Bender, kMaxBenders> benders{};

    // Where the gusts and the flutter stand at the zero of the world, which `shiftOrigin` moves: the gusts in `x`, in waves, and the flutter of the leaves and of the fur in `y` and `z`, in radians.
    math::Vec3 phase{};

    // Keeps the benders, the gusts and the flutter in place as the origin of the world moves by the offset, whichever way the wind turns afterwards.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    // Writes the wind into the uniforms of a material, without allocating. Throws `std::invalid_argument` for a material whose shader has no wind of foliage, and for numbers that are not finite, a strength, frequency or flutter below 0, a flutter above 1, a gust length or bend height that is not above 0 or a radius below 0.
    void writeTo(Material3D& material) const;

    // Writes the wind of the scene into the parameters of the renderer, which every surface whose shader reads the collection `kCollection`, such as the fur of the engine, takes from the next frame. Throws `std::invalid_argument` for the numbers that a material refuses too.
    void writeTo(Renderer3D& renderer) const;

  private:
    // How fast the flutter of the leaves and of the fur turns along each axis in the shaders, in radians for each meter.
    static constexpr math::Vec3 kLeafFlutter{3.1F, 1.7F, 2.3F};
    static constexpr math::Vec3 kFurFlutter{31.0F, 17.0F, 23.0F};

    // The numbers of the four uniforms of a wind: its direction on the ground with its strength, its settings, its benders and its phase.
    struct Block {
        std::array<float, 4> direction{};
        std::array<float, 4> settings{};
        std::array<float, kMaxBenders * 4> benders{};
        std::array<float, 4> phase{};
    };

    // The direction on the ground with the length of one, or zero for a wind without one.
    [[nodiscard]] math::Vec3 getAlong() const noexcept;

    // A phase that repeats after `period`, moved by how far it turns over the offset.
    [[nodiscard]] static float turnPhase(float phase, const math::DVec3& offset, math::Vec3 rate, double period) noexcept;

    [[nodiscard]] Block pack() const;
};

} // namespace haylen::graphics3d
