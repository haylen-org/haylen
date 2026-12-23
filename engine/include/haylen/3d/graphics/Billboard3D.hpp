#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// How a flat thing of the world, a `Sprite3D` or a `Text3D`, faces the cameras and draws. Its pixels become meters by `pixelsPerMeter`, or points of the screen at any distance with `screenSize`, as the name over a character keeps its size. It shows both of its sides, blended over what lies behind it, in its own colors unless `lit` lets the lights of the world reach it. Without `depthTest` it draws over whatever lies in front of it, and with `toneMapped` off its colors show on the screen as they are written, whatever the exposure and the fog of the view, while `fog` off keeps the fog alone off it, as the marker of a goal that shows from anywhere needs. A pickable one meets the rays of `RenderWorld3D::raycast`, as a marker that a person taps does, while a ray passes the others, such as the name over a character.
struct Billboard3D {
    // Without a mode it stays as its transform turns it, as a poster on a wall does. A spherical one faces the camera from every side and only leans to the side as its transform does, as a name or a marker does, and a cylindrical one turns around the y axis of its transform alone, as a tree does.
    enum class Mode : std::uint8_t {
        None,
        Spherical,
        Cylindrical,
    };

    Mode mode = Mode::None;
    bool screenSize = false;
    float pixelsPerMeter = 100.0F;
    bool depthTest = true;
    bool lit = false;
    bool toneMapped = true;
    bool fog = true;
    int renderOrder = 0;
    std::uint32_t layers = 0xFFFFFFFFU;
    bool castsShadows = false;
    bool receivesShadows = true;
    bool visible = true;
    bool pickable = false;

    // Throws `std::invalid_argument` for pixels per meter that are not a finite number above 0 and a render order that no material takes.
    void check() const;

    // The units of a mesh in one pixel: a share of a meter, or a point of the screen.
    [[nodiscard]] float getPixelSize() const noexcept {
        return screenSize ? 1.0F : 1.0F / pixelsPerMeter;
    }

    // Whether the camera or the screen, and not the transform alone, says how it lies, so the mesh turns around the origin of its instance.
    [[nodiscard]] bool isTurning() const noexcept {
        return mode != Mode::None || screenSize;
    }

    // The options of a material of a surface shader that draws it, with the facing left to `setFacing`.
    [[nodiscard]] Material3D::Options makeMaterial(const graphics::Shader& shader) const;

    // Hands the block of `haylen_billboard` of a surface shader its two numbers, in the uniform of the name.
    void setFacing(Material3D& material, std::string_view uniform) const;

    // The bounds that hold a flat mesh inside the box however it turns around the origin.
    [[nodiscard]] static math::Box3D getTurningBounds(const math::Box3D& box) noexcept;

    friend bool operator==(const Billboard3D&, const Billboard3D&) = default;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Billboard3D::Mode> : EnumTable<haylen::graphics3d::Billboard3D::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"spherical", Value::Spherical}, {"cylindrical", Value::Cylindrical}}};
};

} // namespace haylen::core
