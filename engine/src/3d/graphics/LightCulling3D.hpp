#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "3d/graphics/LightClusters3D.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Lists the lights of the clusters of a view on the GPU, through the compute programs of the package `clusters3d`, into the same words that `LightClusters3D::build` lists on the CPU. Each cluster goes through the boxes of the lights in their order, so its list holds the same lights in the same order as the list of the CPU, and only the boxes of the lights travel to the GPU. Each view keeps its own, since the dispatches of every view of a frame run after the views prepared.
class LightCulling3D final {
  public:
    // Takes the programs of the package, with the buffer of the boxes of as many lights as the light budget.
    LightCulling3D(graphics::Device& device, const graphics::Shader& shader, std::uint32_t lightBudget);

    // Whether the programs compiled, which the first call starts in the background, while the CPU lists the lights with `LightClusters3D::build`.
    [[nodiscard]] bool isReady() const;

    // Queues the dispatches of the frame that list the lights of the clusters that `LightClusters3D::plan` planned into the words, a dynamic storage buffer of at least the rows of the plan, which the passes of the frame then read.
    void dispatch(graphics::FrameComposer& composer, const LightClusters3D& clusters, const graphics::Buffer& words);

  private:
    // The workgroups of the counts and the fills, one invocation for each cluster, and of the scan, which one workgroup runs.
    static constexpr int kCellGroups = (LightClusters3D::kCellCount + 63) / 64;

    [[nodiscard]] graphics::ComputeProgram::Dispatch bind(const graphics::ComputeProgram& program, const graphics::Buffer& words, int groups) const;

    graphics::Device& device;
    graphics::ComputeProgram count;
    graphics::ComputeProgram scan;
    graphics::ComputeProgram fill;
    graphics::Buffer params;
    graphics::Buffer boxes;
};

} // namespace haylen::graphics3d
