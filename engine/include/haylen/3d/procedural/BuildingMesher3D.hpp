#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// Raises a building with rows of windows and a roof over a floor plan, in meters, where the `x` of a point of the plan is `x` in the world, its `y` is `z` and the ground is at 0. The walls are the group of material 0, the windows of material 1 and the roof of material 2. The same plan and options always give the same geometry, to the bit on every platform.
class BuildingMesher3D final {
  public:
    // A gable roof slopes to the two long sides of the plan and closes its ends with walls, and a hip roof slopes to every side.
    enum class RoofShape : std::uint8_t {
        Flat,
        Gable,
        Hip,
    };

    // Every wall has as many windows beside each other as fit between the margins at its ends, `spacing` meters from middle to middle, in every floor. The sill is the height over the floor, and a window stands back in its wall by the depth. The picture of a window covers it once.
    struct Windows {
        math::Vec2 size{1.2F, 1.5F};
        float sill = 0.9F;
        float spacing = 2.4F;
        float margin = 0.6F;
        float depth = 0.15F;
        bool groundFloor = true;
    };

    // A flat roof stands behind a parapet, which narrows where a short wall leaves it no room, and a parapet without height leaves the roof bare. The roofs that slope rise by the pitch in radians, reach over the walls by the overhang and are as thick as their thickness.
    struct Roof {
        RoofShape shape = RoofShape::Flat;
        float parapetHeight = 0.8F;
        float parapetWidth = 0.25F;
        float pitch = 0.6F;
        float overhang = 0.4F;
        float thickness = 0.15F;
    };

    // Without windows the walls are plain, as for a building far away. The ground floor is as high as the others unless it has a height of its own.
    struct Options {
        int floors = 3;
        float floorHeight = 3.0F;
        std::optional<float> groundFloorHeight{};
        std::optional<Windows> windows{};
        Roof roof{};
    };

    static constexpr float kMaxLength = 8192.0F;
    static constexpr float kMaxPitch = 1.4F;
    static constexpr int kMaxFloors = 512;
    static constexpr std::size_t kMaxCorners = 4096;
    static constexpr std::size_t kMaxSlopedCorners = 64;
    static constexpr std::size_t kMaxVertices = 4194304;

    // The plan is an outline in either winding, and every outline inside another one is a courtyard. Throws `std::invalid_argument` for a plan without area or with more than `kMaxCorners` corners, a roof that slopes over a plan that is not one convex outline of up to `kMaxSlopedCorners` corners, options out of their range, or more than `kMaxVertices` vertices.
    [[nodiscard]] static Geometry3D build(std::span<const std::vector<math::Vec2>> plan, const Options& options);

  private:
    class Builder;

    static void check(std::span<const std::vector<math::Vec2>> plan, const Options& options);
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::BuildingMesher3D::RoofShape> : EnumTable<haylen::procedural3d::BuildingMesher3D::RoofShape> {
    static constexpr std::array<Entry, 3> kNames{{{"flat", Value::Flat}, {"gable", Value::Gable}, {"hip", Value::Hip}}};
};

} // namespace haylen::core
