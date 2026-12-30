#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "gpu/ProgramSlots.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The checks of a pipeline against the contract and the capabilities of a device, which every device runs before it makes a pipeline: at most `Device::kMaxColorTargets` colors, or a depth format without colors, blends and write masks alike on a device without `independentBlend`, colors that render and blend in their formats, depth tests only into a depth format and stencil tests only into one with stencil, vertex buffers with a stride of whole words and attributes that name one of them and lie on a word inside its stride, offscreen attachments that take the sample count of the pipeline, programs of several views only for offscreen attachments of one sample, no pipeline of the swapchain that compiles in the background, and the color of the swapchain alone only for a pipeline of the swapchain without a depth format.
class PipelineRules final {
  public:
    // The attachments that a pipeline draws into, which the pass it is applied in has: the swapchain, whatever formats the pipeline names, with its color alone or with its depth and stencil, or the formats of its colors and its depth stencil with its sample count and the views of its program.
    struct Targets {
        bool swapchain = false;
        bool colorOnly = false;
        std::array<Device::PixelFormat, Device::kMaxColorTargets> colors{};
        std::size_t colorCount = 0;
        std::optional<Device::PixelFormat> depthStencil{};
        int sampleCount = 1;
        int views = 1;

        friend bool operator==(const Targets&, const Targets&) = default;
    };

    // What a device keeps of a pipeline to check the draws made with it: the slots of its program, its targets, the vertex buffers it reads, the type of its indices and whether its draws take the shading rates of their pass.
    struct Description {
        ProgramSlots::Description program{};
        Targets targets{};
        std::array<Device::VertexBufferLayout, Device::kMaxVertexBuffers> buffers{};
        std::size_t bufferCount = 0;
        Device::IndexType indexType = Device::IndexType::None;
        bool coarseShading = false;

        // Whether the draws of the pipeline read the bindings: its vertex buffers, its index buffer, or a storage buffer, a texture or a sampler of its program.
        [[nodiscard]] bool readsBindings() const noexcept {
            return bufferCount != 0 || indexType != Device::IndexType::None || program.readsResources();
        }
    };

    PipelineRules() = delete;

    // Throws `ContractError` of the rule `Pipeline` for a compute program or a description that breaks the contract or reaches past the capabilities, and returns what a device keeps of it with the slots of its program.
    [[nodiscard]] static Description check(const Device::PipelineDesc& desc, const ProgramSlots::Description& program, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Pipeline` for a program that is no compute program, and returns what a device keeps of a compute pipeline, the slots of its program.
    [[nodiscard]] static Description checkCompute(const ProgramSlots::Description& program);

    // Throws `ContractError` of the rule `Bundle` for the attachments of a bundle that no pass draws into on the device, and returns the targets that the pipelines of the bundle draw into.
    [[nodiscard]] static Targets checkBundle(const Device::BundleDesc& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `PipelineCompile` for a pipeline that the device still compiles or failed to compile, which no pass may apply.
    static void requireReady(Device::PipelineState state);

  private:
    static void checkColorTargets(const Device::PipelineDesc& desc, const Device::Capabilities& capabilities);
    static void checkDepthStencil(const Device::PipelineDesc& desc);
    static void checkVertexLayout(const Device::PipelineDesc& desc);
    static void checkSamples(const Device::PipelineDesc& desc, const Device::Capabilities& capabilities);
};

} // namespace haylen::gpu
