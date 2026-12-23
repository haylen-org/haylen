#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

// How far the vertices of a dynamic mesh moved since the frame before, in a deformation image as `haylen/3d/deform3d.glsl` describes: one morph target that takes each vertex back to where it stood, which the instances of the mesh show at the weight 0 in this frame and at the weight 1 in the frame before. The image exists once a view followed the motion, and takes values only while one did in the frame before.
class MeshMotion3D final {
  public:
    MeshMotion3D(std::size_t vertices, bool computed) noexcept : vertexCount(vertices), written(computed) {}

    // The most vertices whose motion fits in an image of a device whose images have at most `rows` rows.
    [[nodiscard]] static std::size_t countMostVertices(int rows) noexcept;

    // Where the image holds the target.
    [[nodiscard]] Mesh3D::Deformation describe() const noexcept;
    [[nodiscard]] int countRows() const noexcept;

    // Starts the next frame, in which the updates note their motion when a view followed it in the frame that ended.
    void beginFrame(bool follows) noexcept;

    // Whether an update of this frame noted the motion.
    [[nodiscard]] bool hasMoved() const noexcept {
        return moved;
    }

    // Forgets the motion of this frame.
    void clear() noexcept {
        moved = false;
    }

    // The storage image that a dispatch of this frame writes, or an invalid texture while no view follows the motion.
    [[nodiscard]] graphics::Texture beginWrite(graphics::Device& device);

    // Adds the way of the vertices from their old places to the new ones, where the old ones lie `stride` bytes from one another. A mesh whose vertices a dispatch writes takes its motion from `beginWrite` alone.
    void add(graphics::Device& device, std::size_t firstVertex, std::span<const math::Vec3> places, std::span<const std::byte> before, std::size_t stride);

    [[nodiscard]] gpu::Device::Image getImage() const noexcept;
    [[nodiscard]] std::size_t countBytes() const noexcept;

  private:
    static constexpr std::size_t kTexelFloats = 4;

    // The options of the image, which vertex stages read texel by texel and which every frame that needs it writes again.
    static constexpr graphics::Texture::Options kImageOptions{.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false};

    void makeTexels(graphics::Device& device);
    [[nodiscard]] std::span<const std::uint8_t> getPixels() const noexcept;

    std::size_t vertexCount = 0;
    bool written = false;
    bool followed = false;
    bool moved = false;

    // The texels of a mesh that the CPU updates.
    std::vector<float> texels;
    graphics::Texture texture;

    // The restores of the device end with the motion.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
