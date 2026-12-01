#pragma once

#include <array>
#include <cstddef>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// An effect of the screen that a 3D view runs on its surfaces before they light themselves, such as ambient occlusion. A view whose camera names effects first draws its opaque and masked surfaces into a thin G-buffer of one sample, a depth image and an image of their normals and roughness, and then runs each effect it names, in the order it names them, through the passes of the frame composer. An effect may write the occlusion image of the view, whose red channel the ambient and hemisphere lights of the view then take as the share of their light that reaches each pixel. Effects reach a view by the name they take with `Renderer3D::addEffect`, the built-in ones the same way as those of plugins. Every method runs on the frame thread while the frame draws its passes.
class ViewEffect3D {
  public:
    // The numbers that turn a pixel of the view and a depth of its depth image into a point in the space of the camera, and a point back into a pixel, which `haylen/view3d.glsl` of the shader library reads as four rows of four numbers: the size of the view in pixels, 1 when its rows run from the bottom, and 1 for logarithmic depth, the scales of the projection along x and y and its shifts by depth, its offsets along x and y and the two numbers that give the w of clip space from a depth, and the numbers that turn a depth of the depth image into a distance along the camera.
    struct Reconstruction {
        std::array<float, 4> size{};
        std::array<float, 4> projection{};
        std::array<float, 4> offsets{};
        std::array<float, 4> depth{};
    };

    // What an effect reads of a view: the devices it draws with, the camera, the slot of the view, which keeps its number while the view draws in later frames, so an effect keeps its own images for each slot, the size of the view in pixels, its matrices and the numbers that place its pixels, the depth image of its G-buffer with the depth it holds where no surface drew and the image of normals and roughness, and the occlusion image of the view, of the size of the view in the format given, which the effect may draw into.
    struct Surfaces {
        graphics::Device& device;
        graphics::FrameComposer& composer;
        const Camera3D& camera;
        std::size_t view = 0;
        int width = 1;
        int height = 1;
        math::Mat4 viewMatrix;
        math::Mat4 projection;
        Reconstruction reconstruction;
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        gpu::Device::Image normals{};
        gpu::Device::Image occlusion{};
        gpu::Device::PixelFormat occlusionFormat = gpu::Device::PixelFormat::R8;
    };

    // The format of the image of normals and roughness: the world normal folded onto an octahedron in its red and green channels and the roughness in its blue one.
    static constexpr gpu::Device::PixelFormat kNormalsFormat = gpu::Device::PixelFormat::Rgba8;

    ViewEffect3D() = default;
    ViewEffect3D(const ViewEffect3D&) = delete;
    ViewEffect3D& operator=(const ViewEffect3D&) = delete;
    virtual ~ViewEffect3D() = default;

    // Draws the effect on the surfaces of the view, and returns true when it wrote every pixel of the occlusion image, which then replaces what the effects before it wrote there.
    virtual bool render(const Surfaces& surfaces) = 0;
};

} // namespace haylen::graphics3d
