#pragma once

#include <cstdint>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// How the lines of `Lines3D` and the points of `Points3D` measure themselves and draw. Their widths and sizes are points of the screen at any distance with `screenSize`, as the lines of a map or of an editor are, and meters without it, so they shrink with the distance as a rope does. They draw in their own colors unless `lit` lets the lights of the world shade them as tubes and balls. Without `depthTest` they draw over whatever lies in front of them, and with `toneMapped` off their colors show on the screen as they are written, whatever the exposure and the fog of the view, while `fog` off keeps the fog alone off them. Pickable ones meet the rays of `RenderWorld3D::raycast`, while a ray passes the others.
struct DrawOptions3D {
    bool screenSize = true;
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

    // Throws `std::invalid_argument` for a render order that no material takes.
    void check() const;

    // The options of a material of a surface shader that draws them. Their edges fade over what lies behind them, and they hide what draws after them behind them unless a color, or a texture, lets it through.
    [[nodiscard]] Material3D::Options makeMaterial(const graphics::Shader& shader, bool translucent) const;

    friend bool operator==(const DrawOptions3D&, const DrawOptions3D&) = default;
};

} // namespace haylen::graphics3d
