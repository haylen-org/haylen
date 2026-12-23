#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class Renderer3D;

// The wind of a scene, which every surface that reads it sways in, such as grass, bushes and trees of the foliage surface shader of the engine and the strands of fur, with gusts that roll across the world and a flutter of the leaves, and the benders that push the plants aside, such as characters that walk through the grass. An app keeps one wind for its scene and writes it into the renderer whenever it changes, such as in each frame its benders move, while each material keeps how it answers the wind.
class Wind3D final {
  public:
    // A sphere in the world that pushes the plants inside it away from its center, and none while its radius is 0.
    struct Bender {
        math::Vec3 center{};
        float radius = 0.0F;
    };

    // The most benders of a wind. A plant pays only for those with a radius.
    static constexpr std::size_t kMaxBenders = 16;

    // The collection of the parameters of the renderer that holds the wind of the scene, which the library `haylen/3d/wind3d.glsl` of the shaders reads.
    static constexpr std::string_view kCollection = "haylen_wind";

    // The direction of the wind on the ground, which needs no length, its strength, the meters that it moves the top of a plant 1 meter tall, its frequency in gusts per second, the length of its gusts in meters, the share of the strength that comes and goes with the gusts and the share of the flutter of the leaves, both from 0 to 1.
    math::Vec3 direction{1.0F, 0.0F, 0.0F};
    float strength = 0.1F;
    float frequency = 0.5F;
    float gustLength = 12.0F;
    float gustStrength = 0.65F;
    float flutter = 0.3F;
    std::array<Bender, kMaxBenders> benders{};

    // Where the gusts and the flutter stand at the zero of the world, which `shiftOrigin` moves: the gusts along and across the wind in `x` and `y`, in lengths of a gust, and the flutter in `z`, in radians.
    math::Vec3 phase{};

    // Keeps the benders, the gusts and the flutter in place as the origin of the world moves by the offset, whichever way the wind turns afterwards.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    // Writes the wind of the scene into the parameters of the renderer, which every surface whose shader reads the collection `kCollection` takes from the next frame. Throws `std::invalid_argument` for numbers that are not finite, a strength, frequency, gust strength or flutter below 0, a gust strength or flutter above 1, a gust length that is not above 0 or a radius below 0.
    void writeTo(Renderer3D& renderer) const;

  private:
    // How fast the flutter of the leaves turns along each axis in the shaders, in radians for each meter.
    static constexpr math::Vec3 kFlutter{3.1F, 1.7F, 2.3F};

    // The lengths of a gust after which the waves of the gusts in the shaders repeat, since each turns a multiple of an eighth of a turn for each length.
    static constexpr double kGustPeriod = 8.0;

    // The numbers of the uniforms of a wind: its direction on the ground with its strength, its settings, its phase with the count of its benders, and the benders with a radius, one after the other.
    struct Block {
        std::array<float, 4> direction{};
        std::array<float, 4> settings{};
        std::array<float, 4> phase{};
        std::array<float, kMaxBenders * 4> benders{};
    };

    // The direction on the ground with the length of one, or zero for a wind without one.
    [[nodiscard]] math::Vec3 getAlong() const noexcept;

    // A phase that repeats after `period`, moved by how far it turns over the offset.
    [[nodiscard]] static float turnPhase(float phase, const math::DVec3& offset, math::Vec3 rate, double period) noexcept;

    [[nodiscard]] Block pack() const;
};

} // namespace haylen::graphics3d
