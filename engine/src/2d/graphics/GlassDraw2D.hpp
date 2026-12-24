#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "2d/graphics/BlurDraw2D.hpp"
#include "2d/graphics/GraphImage2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// One glass as the frame draws it: its look, the index of its shape among the glass shapes of the frame, or the triangles of its polygon with how they shade, the corners in units of its canvas of what it reads, its shape with the reach of its refraction, the largest radius of its blur and the reach of its refraction in pixels of its destination, and its progressive blur when it has one. Once the passes that make the image behind it are planned, it holds that image, which has the size of the destination, and the pixels of it that it reads.
struct GlassDraw2D {
    // The feature of the glass program that draws the triangles of a polygon.
    static constexpr std::uint8_t kPolygonFeature = 1;

    // The triangles of a glass with a polygon, whose indices lie among those of the frame, with the colors of its fill and its border, the width of the border, the length its edge fades over, half its shorter side and its turn.
    struct Polygon {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        math::Color fill = math::Color::white();
        math::Color border = math::Color::transparent();
        float borderWidth = 0.0F;
        float ramp = 1.0F;
        float half = 0.0F;
        float rotation = 0.0F;
    };

    Glass2D glass;
    std::uint32_t instance = 0;
    std::optional<Polygon> polygon{};
    std::array<math::Vec2, 4> corners{};
    float blurPixels = 0.0F;
    float refractionPixels = 0.0F;
    std::optional<BlurDraw2D> progressive{};
    GraphImage2D behind{};
    math::Rect2D read{};
    bool ready = false;
};

} // namespace haylen::graphics2d
