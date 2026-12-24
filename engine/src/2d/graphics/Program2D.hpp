#pragma once

#include <cstdint>

namespace haylen::graphics2d {

// The shader program that draws a command, composites a lit or post-processed canvas with every step, with its lighting alone or with neither, draws a light without shadows or with them into a light map, reading the light mask, layer and surface of each pixel or for a canvas whose draws all take the lights alike, draws the surface of metaballs, recolors sprites by the parts of a mask, shrinks, blurs and copies images, draws sprites with an effect, draws shapes with exact edges, draws the sprites of a batch with several textures or sprite data, which read a second record of their own, blends the image of a group with a copy of what lies below it, fills glyphs with a gradient, which they read from a second record, draws the shape of a glass over the image behind it, fills glyphs without an outline, a synthetic bold or softness, draws the boxes that the shape program cannot, with the variant of their features, draws the shadows of boxes, draws what a distance field shows without shadows or with them, or blurs an image by a radius that changes over it along a line or from a center, or as an image holds it.
enum class Program2D : std::uint8_t {
    Sprite,
    Text,
    Mesh,
    ImageBlend,
    Composite,
    Light,
    Metaball,
    Recolor,
    Filter,
    Effect,
    Shape,
    Batch,
    Backdrop,
    GradientText,
    Glass,
    LitComposite,
    PlainComposite,
    ShadowedLight,
    UniformLight,
    ShadowedUniformLight,
    PlainText,
    Box,
    BoxShadow,
    DistanceField,
    ShadowedDistanceField,
    ProgressiveBlur,
    MappedBlur,
};

} // namespace haylen::graphics2d
