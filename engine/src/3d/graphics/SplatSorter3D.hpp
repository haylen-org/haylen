#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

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

// The sort of the splats of a cloud on the GPU through the compute programs of the package `splatsort3d`: a stable radix sort by the keys of `SplatKeys3D`, four bits in each of its four passes, which writes the image of the order that the splats draw in and the arguments of the draw of those that the view sees. Every sort of a frame shares the buffers of the pairs and the table of the digits, which grow to the largest cloud, since the dispatches of a frame run one after another.
class SplatSorter3D final {
  public:
    // The buffers of one order: the numbers of its passes, where its view sees the cloud from, and the arguments of its draw on a device whose draws take them from a buffer.
    struct Order {
        graphics::Buffer passes;
        graphics::Buffer sight;
        graphics::Buffer arguments;
    };

    // Takes the programs of the package.
    SplatSorter3D(graphics::Device& device, const graphics::Shader& shader);

    // Whether the device sorts a cloud of the count of splats with compute programs, which needs storage buffers that hold its pairs and storage images of floats.
    [[nodiscard]] static bool sorts(const gpu::Device::Capabilities& capabilities, std::size_t count) noexcept;

    // The buffers and the image of the order of a cloud, which hold no order until a sort of the frame writes it.
    [[nodiscard]] Order makeOrder(std::size_t count) const;
    [[nodiscard]] graphics::Texture makeImage(std::size_t count) const;

    // Queues the dispatches of the frame that order the splats of the cloud by the keys into the image, before the passes of the frame that draw it.
    void sort(graphics::FrameComposer& composer, const Splats3D& cloud, const Order& order, const SplatKeys3D& keys, const graphics::Texture& image);

  private:
    static constexpr std::size_t kBlock = 1024;
    static constexpr std::size_t kDigits = 16;
    static constexpr std::size_t kPasses = 4;
    static constexpr std::size_t kDigitBits = 4;
    static constexpr int kKeyGroups = 8192;

    // The uniform block `splatsort3d_pass`.
    struct PassBlock {
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> scan{};
    };

    struct Resources {
        const Splats3D* cloud = nullptr;
        const Order* order = nullptr;
        graphics::Buffer source;
        graphics::Buffer target;
        graphics::Texture image;
    };

    [[nodiscard]] static std::size_t getTableNumbers(std::size_t count) noexcept;
    [[nodiscard]] static std::size_t divide(std::size_t count, std::size_t size) noexcept;
    void grow(std::size_t count);
    void dispatch(graphics::FrameComposer& composer, const graphics::ComputeProgram& program, const Resources& resources, std::size_t pass, std::array<int, 3> groups) const;

    graphics::Device& device;
    graphics::ComputeProgram keys;
    graphics::ComputeProgram count;
    graphics::ComputeProgram reduce;
    graphics::ComputeProgram scan;
    graphics::ComputeProgram scatter;
    graphics::ComputeProgram write;
    graphics::ComputeProgram finish;
    std::array<graphics::Buffer, 2> pairs;
    graphics::Buffer table;
    std::size_t room = 0;
};

} // namespace haylen::graphics3d
