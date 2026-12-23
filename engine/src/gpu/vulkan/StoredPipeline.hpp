#pragma once

#include <string>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::vulkan {

// A copy of the description of a pipeline that owns everything it names, so the device makes the pipeline on another thread, or makes it again for a swapchain of another format, for passes that a map of density shades and for the conversions of the frames of video that its program samples.
class StoredPipeline final {
  public:
    explicit StoredPipeline(const Device::PipelineDesc& source) : buffers(source.buffers.begin(), source.buffers.end()), attributes(source.attributes.begin(), source.attributes.end()), colors(source.colors.begin(), source.colors.end()), label(source.label), desc(source) {
        desc.buffers = buffers;
        desc.attributes = attributes;
        desc.colors = colors;
        desc.label = label;

        // The queue belongs to the engine that asked for the pipeline, which the device outlives.
        desc.compileQueue = nullptr;
    }

    StoredPipeline(const StoredPipeline&) = delete;
    StoredPipeline& operator=(const StoredPipeline&) = delete;

    [[nodiscard]] const Device::PipelineDesc& getDescription() const noexcept {
        return desc;
    }

  private:
    std::vector<Device::VertexBufferLayout> buffers;
    std::vector<Device::VertexAttribute> attributes;
    std::vector<Device::ColorTarget> colors;
    std::string label;
    Device::PipelineDesc desc;
};

} // namespace haylen::gpu::vulkan
