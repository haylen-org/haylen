#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The place of a 3D view in the larger image that it draws a part of, as each tile of a capture does, in the pixels that the view draws, or for an effect of the post chain in the pixels of the light that it draws: its left and top edges in the image, the size of the image, the most pixels that an effect reads away from a pixel, which the guard band around the tile bounds, or 0 for a view that draws its whole image and bounds nothing, and the number of the capture that the view draws for, 0 for a view of the screen. A capture first draws a view of its whole image, with no reach, where an effect measures what every tile shares, such as what the whole image sees of a light, and then its tiles, with the same number. An effect that reads noise by the place of a pixel reads it by its place in the image, so every tile draws the noise that the whole image would, and an effect that measures a share of the view, such as the radius of a glow, measures the image.
struct ViewTile3D {
    int x = 0;
    int y = 0;
    int width = 1;
    int height = 1;
    int reach = 0;
    std::uint64_t capture = 0;
};

} // namespace haylen::graphics3d
