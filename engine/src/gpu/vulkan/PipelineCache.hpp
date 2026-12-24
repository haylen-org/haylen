#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <volk.h>

#include "gpu/PipelineTally.hpp"
#include "haylen/gpu/PipelineFile.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu::vulkan {

class Context;

// The pipeline cache of a device, which starts with what an earlier run of the app kept in its file and which every pipeline of the device goes through. Vulkan guards the cache itself, so any thread makes pipelines through it.
class PipelineCache final {
  public:
    PipelineCache(const Context& owner, const std::optional<PipelineFile::Location>& location);
    ~PipelineCache();

    PipelineCache(const PipelineCache&) = delete;
    PipelineCache& operator=(const PipelineCache&) = delete;

    // Makes the pipeline that the description names through the cache and counts whether the driver compiled it. A driver that does not tell what it took from the cache counts every pipeline as compiled.
    [[nodiscard]] VkResult make(VkGraphicsPipelineCreateInfo info, VkPipeline& pipeline);
    [[nodiscard]] VkResult make(VkComputePipelineCreateInfo info, VkPipeline& pipeline);

    // Writes the cache into its file on the queue once the driver compiled a pipeline since the last write.
    void keep(core::SerialQueue& queue);

    // Returns once no write reads the cache, and starts none after.
    void close() noexcept;

    [[nodiscard]] gpu::Device::PipelineCounts getCounts() const noexcept {
        return tally.getCounts();
    }

  private:
    [[nodiscard]] static PipelineFile::Driver describe(const Context& context);
    [[nodiscard]] std::vector<std::byte> getData() const;
    [[nodiscard]] static bool holdsPipelines(std::span<const std::byte> bytes) noexcept;
    void record(VkResult result, const VkPipelineCreationFeedback& feedback) noexcept;

    const Context* context;
    PipelineFile file;
    PipelineTally tally;
    VkPipelineCache cache = VK_NULL_HANDLE;
    std::uint64_t kept = 0;
};

} // namespace haylen::gpu::vulkan
