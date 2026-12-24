#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "3d/graphics/ImpostorBakes3D.hpp"
#include "3d/graphics/ProbeFace3D.hpp"
#include "3d/graphics/SurfaceTraits3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ViewCells3D.hpp"
#include "haylen/3d/graphics/ViewTile3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// What a view draws through and where its image lands: the camera with the position it stands at, the eye of a stereo camera, the size of its image in pixels, its matrices, the area that its image covers, the channels of its color it writes there and the lines it covers.
struct ViewSight3D {
    // The lines of the area that the image of a view covers: all of them, or the columns or the rows of one parity, counted from the left or the top of the display, as an eye of a stereo view takes them.
    enum class Lines : std::uint8_t {
        All,
        Columns,
        Rows,
    };

    const Camera3D* camera = nullptr;
    math::Vec3 position;
    int width = 1;
    int height = 1;
    math::Mat4 viewMatrix;
    math::Mat4 projection;
    math::Rect2D area;
    gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
    Lines lines = Lines::All;
    int parity = 0;

    // The order of a view that shows one picture of its world on the screen, which the parts of the world hear.
    std::optional<int> order{};

    // The number of a view that the app draws with one eye among those of the frame, from 1, by which the surface shaders know it, or 0 for any other view.
    std::uint32_t number = 0;

    // The point that the viewer of a view of a group sees from, the middle of the views of the group, or nothing for the position of the camera.
    std::optional<math::Vec3> viewer{};

    // The eye that a view of a stereo camera shows, which takes the place of the eye of the camera.
    std::optional<Camera3D::Eye> eye{};

    // For a view of a capture: the place of the view in the whole image in pixels of its area with the number of the capture, the projection of the whole image, which plans the shadows, the number of the tile, which no view of the screen takes, its frames so far, the image of the exposure that the view of the whole image measured, and whether the view is that view of the whole image, which measures what every tile shares.
    ViewTile3D tile{};
    std::optional<math::Mat4> wholeProjection{};
    std::uint64_t capture = 0;
    std::uint64_t tileFrame = 0;
    graphics::RenderTarget lockedExposure{};
    bool measuresWhole = false;

    // Whether the view draws to compile what the world needs instead of to show it, or to find the surface under a point.
    bool prepares = false;
    SurfaceTraits3D like{};
    bool picks = false;

    // Whether the view draws an image that the world reads, such as a sky, which no debug view takes the place of.
    bool feedsWorld = false;

    // Whether the view draws a face of a sky that the app captures.
    bool skyFace = false;

    // The identity of the material whose surfaces the view leaves out, or 0 for none.
    std::uint32_t without = 0;

    // The face of the capture of a reflection probe or of a grid of light probes that the view draws.
    std::optional<ProbeFace3D::Slot> probeFace{};

    // The view of a baked impostor that the view draws.
    std::optional<ImpostorBakes3D::Slot> impostor{};

    // For a view of a group camera: the camera of the group, whose sight culls, chooses the lights and plans the shadows for every view of the group, its projection, and the index of the view that leads the group, which the view that leads it leaves empty.
    const Camera3D* group = nullptr;
    math::Mat4 groupProjection{};
    std::optional<std::size_t> leader{};

    // The cells of the image that the view draws parts of its world into, or null for a view that draws its world whole.
    std::shared_ptr<ViewCells3D> cells{};
};

} // namespace haylen::graphics3d
