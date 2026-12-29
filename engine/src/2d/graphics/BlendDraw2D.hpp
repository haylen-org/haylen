#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/ImageBlend2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// An image blend as the frame draws it: the corner where its images start and the edges along their rows and columns, in the coordinates of its canvas, which follow a turned or stretched view, the opacity of the result, the size in units of the canvas of the cells that dither the share of a mask that shows, and whether its first image holds premultiplied colors that its blend takes straight, as the image of a group that adds, multiplies or screens. The image of a group also takes the color matrix of its filter, which the variant of its program with `kFilteredFeature` applies, and reads its first image from the images of its group: the image itself, its blur or the blur of its drop shadow.
struct BlendDraw2D {
    enum class Source : std::uint8_t {
        Image,
        Blur,
        Shadow,
    };

    static constexpr std::uint8_t kFilteredFeature = 1;

    ImageBlend2D blend;
    math::Vec2 origin{};
    math::Vec2 rows{};
    math::Vec2 columns{};
    float opacity = 1.0F;
    float dither = 0.0F;
    bool straighten = false;
    Filter2D::ColorMatrix colors{};
    Source source = Source::Image;

    // Whether the draw is the drop shadow under the image of its group.
    bool dropShadow = false;

    // How far the draw moves the image of its group, in units of the canvas.
    math::Vec2 offset{};

    // Whether the copy that an earlier group read holds what lies below this one too.
    bool copied = false;

    // The group whose image composites and the group that drew the shape of its mask, which take the place of the images of the blend.
    std::optional<std::size_t> group{};
    std::optional<std::size_t> shape{};
};

} // namespace haylen::graphics2d
