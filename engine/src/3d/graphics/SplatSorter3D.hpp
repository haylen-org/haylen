#pragma once

#include <array>
#include <cstddef>

#include "3d/graphics/SplatKeys3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The sort of the splats of a cloud on the GPU: the compute programs of the package `splatsort3d` measure the keys of `SplatKeys3D`, the algorithms of the composer sort them, and the programs write the image of the order that the splats draw in and the arguments of the draw of those that the view sees. Every sort of a frame shares the buffers of the keys and the splats, which grow to the largest cloud, since the dispatches of a frame run one after another.
class SplatSorter3D final {
  public:
    // The buffers of one order: the count of its splats, where its view sees the cloud from, and the arguments of its draw on a device whose draws take them from a buffer.
    struct Order {
        graphics::Buffer counts;
        graphics::Buffer sight;
        graphics::Buffer arguments;
    };

    // Takes the programs of the package.
    SplatSorter3D(graphics::Device& device, const graphics::Shader& shader);

    // Whether the device sorts a cloud of the count of splats with compute programs, which needs the algorithms of `graphics::GpuAlgorithms`, storage buffers that hold its keys and storage images of floats.
    [[nodiscard]] static bool sorts(const gpu::Device::Capabilities& capabilities, std::size_t count);

    // Whether every program of a sort compiled, those of the algorithms of the composer too, which the first call starts in the background.
    [[nodiscard]] bool isReady(graphics::FrameComposer& composer) const;

    // The buffers and the image of the order of a cloud, which hold no order until a sort of the frame writes it.
    [[nodiscard]] Order makeOrder(std::size_t count) const;
    [[nodiscard]] graphics::Texture makeImage(std::size_t count) const;

    // Queues the dispatches of the frame that order the splats of the cloud by the keys into the image, before the passes of the frame that draw it.
    void sort(graphics::FrameComposer& composer, const Splats3D& cloud, const Order& order, const SplatKeys3D& keys, const graphics::Texture& image);

  private:
    static constexpr int kKeyGroups = 8192;
    static constexpr int kKeyBits = 16;

    struct Resources {
        const Splats3D* cloud = nullptr;
        const Order* order = nullptr;
        graphics::Texture image;
    };

    [[nodiscard]] static int divide(std::size_t count, std::size_t size) noexcept;
    void grow(std::size_t count);
    void dispatch(graphics::FrameComposer& composer, const graphics::ComputeProgram& program, const Resources& resources, std::array<int, 3> groups) const;

    graphics::Device& device;
    graphics::ComputeProgram keys;
    graphics::ComputeProgram write;
    graphics::ComputeProgram finish;
    graphics::Buffer sortedKeys;
    graphics::Buffer sortedSplats;
};

} // namespace haylen::graphics3d
