#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The ground that the particles of `collision.type` `heights` fall on, a grid of heights in the world that costs one lookup for each particle and needs no physics world. It takes the same heights as the collision shape of a terrain, and its triangles are the same.
class HeightField3D final {
  public:
    // The surface under or over a point: its height there and its normal, which points up.
    struct Ground {
        float height = 0.0F;
        math::Vec3 normal{0.0F, 1.0F, 0.0F};
    };

    // Throws `std::invalid_argument` for the fields that the collision shape of a terrain refuses.
    explicit HeightField3D(physics3d::CollisionShape3D::HeightField value);

    // The ground at the `x` and `z` of the point, or nothing past the edges of the field and in its holes.
    [[nodiscard]] std::optional<Ground> findGround(math::Vec3 point) const noexcept;

    // The heights with their holes, their scale and where the field stands now, such as for the collision shape of the same ground.
    [[nodiscard]] const physics3d::CollisionShape3D::HeightField& getField() const noexcept {
        return field;
    }

    // Where the first sample at height 0 stands in the world, which moves the whole ground, such as with a terrain that the app moves. Throws `std::invalid_argument` for an offset that is not finite.
    [[nodiscard]] math::Vec3 getOffset() const noexcept {
        return field.offset;
    }
    void setOffset(math::Vec3 value);

  private:
    [[nodiscard]] math::Vec3 getSample(int column, int row) const noexcept;
    [[nodiscard]] bool isHole(int column, int row) const noexcept;

    physics3d::CollisionShape3D::HeightField field;

    // 1 for each sample without collision, or nothing for a field without holes.
    std::vector<std::uint8_t> open;
};

} // namespace haylen::particles3d
