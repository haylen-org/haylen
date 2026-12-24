#pragma once

#include <optional>
#include <vector>

#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/graphics/ColorVision.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics2d {

// Full-screen adjustments applied when a world canvas is composited onto its destination. The materials run last, in order, each over the image the previous step made. Distances are in units of the destination of the canvas: design units for world canvases and pixels for render target canvases.
struct PostProcess2D {
    math::Color tint = math::Color::white();
    float saturation = 1.0F;
    float brightness = 1.0F;
    float contrast = 1.0F;
    float vignetteStrength = 0.0F;
    float vignetteRadius = 0.6F;
    float vignetteSoftness = 0.5F;
    math::Color fade = math::Color::transparent();

    // How far the draws with a distortion move pixels where their coverage goes from nothing to full within 8 units.
    float distortion = 24.0F;

    // Splits the colors toward the corners by this distance, like a cheap lens.
    float chromaticAberration = 0.0F;

    // Draws the image in square blocks of this size, where 0 keeps every pixel.
    float pixelate = 0.0F;

    // Blurs the whole image over this radius, such as the world behind a pause menu.
    float blur = 0.0F;

    // Blurs the image by a radius that changes over the view, such as the far end of a landscape or everything around the hero, which adds to `blur` as two Gaussian blurs do. The area of the map takes the units of the destination, and since the image ends at the edges of the view, the map takes no bounded edge.
    std::optional<BlurMap2D> blurMap{};

    // Adds the parts of the image brighter than the threshold, blurred over the radius, times the strength, so lights and fire glow.
    float bloomStrength = 0.0F;
    float bloomThreshold = 0.8F;
    float bloomRadius = 12.0F;

    // Grades the colors through a lookup texture of square cells side by side, one cell for each step of blue, with red across a cell and green down it, mixed in by the strength. The texture of an identity grading of 16 steps is 256 by 16 pixels.
    graphics::Texture colorLut{};
    float colorLutStrength = 1.0F;

    // Shows the image as the deficiency of color vision sees it, to check that an app reads without the colors it loses, or with `correctColorVision` shifts the differences the deficiency cannot see into colors it can, for players who have it. It applies after the lookup texture.
    graphics::ColorVision::Kind colorVision = graphics::ColorVision::Kind::Normal;
    bool correctColorVision = false;

    // Adds noise that changes every frame, from 0 to 1, like the grain of film.
    float grain = 0.0F;

    // Spreads the rounding of every color to 8 bits over neighboring pixels, so smooth gradients, fog and light fall off without bands.
    bool dither = false;

    std::vector<Material2D> materials{};
};

} // namespace haylen::graphics2d
