#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/3d/particles/VectorField3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// A vector field that pushes the particles inside its area, multiplied by its strength. Without a grip its vectors are accelerations in meters per second squared, which join the other forces. With one they are the speed of a wind in meters per second that carries the particles along, which take it up faster the higher the grip is, whose difference to the wind shrinks to `exp(-grip)` of it in a second.
struct PlacedVectorField3D {
    // The space that the area of the field lies in: the world, or that of the emitter, which moves, turns and scales it.
    enum class Space : std::uint8_t {
        World,
        Emitter,
    };

    std::shared_ptr<const VectorField3D> field{};
    math::Vec3 position{};
    float strength = 1.0F;
    float grip = 0.0F;
    Space space = Space::World;

    // What multiplies the vectors for an emitter of the scale: the strength, with the scale as every acceleration takes it, besides a wind of the world, which blows at one speed for every emitter.
    [[nodiscard]] float getStrength(float scale) const noexcept {
        return grip > 0.0F && space == Space::World ? strength : strength * scale;
    }
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::PlacedVectorField3D::Space> : EnumTable<haylen::particles3d::PlacedVectorField3D::Space> {
    static constexpr std::array<Entry, 2> kNames{{{"world", Value::World}, {"emitter", Value::Emitter}}};
};

} // namespace haylen::core
