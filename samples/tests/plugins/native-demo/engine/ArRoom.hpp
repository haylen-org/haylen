#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include <haylen/contract/HaylenContract.h>

#include "ArPose.hpp"

namespace native_demo_plugin {

// The room that the runtime of augmented reality of the demo makes up in place of the world that the camera of a phone sees: a floor of oak planks, walls with a picture and a low sideboard, in meters on the floor of the room with `y` up, which the runtime casts the rays of its camera, its depth and its hit tests into.
class ArRoom final {
  public:
    // The surfaces of the room, whose numbers the planes of the runtime take.
    enum class Surface : std::uint8_t { None, Floor, BackWall, LeftWall, RightWall, FrontWall, Ceiling, TableTop, TableSide };

    struct Hit {
        float distance = 0.0F;
        HaylenVec3 point{};
        HaylenVec3 normal{};
        Surface surface = Surface::None;
    };

    // A flat surface of the room that the runtime publishes as a plane: its pose, whose `y` axis is its normal, the half sizes of its rectangle along its `x` and `z` axes, its label of the planes of XR and whether it lies flat.
    struct Plane {
        Surface surface;
        ArPose pose;
        float halfWidth;
        float halfDepth;
        std::string_view label;
        bool horizontal;
    };

    // The light of a frame: the direction the light of the window travels, how strongly it shines and the brightness of the room, 1 for the light that the colors of the room are painted in.
    struct Light {
        HaylenVec3 direction{};
        float sun = 1.0F;
        float brightness = 1.0F;
    };

    // The nearest surface that a ray meets inside the room, which every ray that starts inside it meets.
    [[nodiscard]] static Hit cast(HaylenVec3 origin, HaylenVec3 direction) noexcept;

    // The color in sRGB from 0 to 1 that the camera sees of a hit in a light.
    [[nodiscard]] static HaylenVec3 shade(const Hit& hit, const Light& light) noexcept;

    [[nodiscard]] static std::array<Plane, 5> getPlanes() noexcept;

  private:
    static constexpr HaylenVec3 kRoomMin{-2.6F, 0.0F, -3.4F};
    static constexpr HaylenVec3 kRoomMax{2.6F, 2.6F, 1.8F};
    static constexpr HaylenVec3 kTableMin{-0.4F, 0.0F, -2.15F};
    static constexpr HaylenVec3 kTableMax{0.8F, 0.75F, -1.65F};

    [[nodiscard]] static std::optional<Hit> castTable(HaylenVec3 origin, HaylenVec3 direction) noexcept;
    [[nodiscard]] static HaylenVec3 paint(const Hit& hit) noexcept;
    [[nodiscard]] static float occlude(const Hit& hit) noexcept;
    [[nodiscard]] static float tint(std::int32_t index) noexcept;
};

} // namespace native_demo_plugin
