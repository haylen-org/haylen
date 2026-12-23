#pragma once

#include <string>
#include <utility>
#include <vector>

#include <volk.h>

namespace haylen::gpu::vulkan {

class PipelineCache;

// A compute pipeline ready to be created: the module of its stage with its entry point and its specialization constants, and its layout. It holds a copy of all it reads, so any thread creates the pipeline while the device keeps the module and the layout.
class ComputeBuild final {
  public:
    struct Stage {
        VkShaderModule module = VK_NULL_HANDLE;
        std::string entry;
        std::vector<VkSpecializationMapEntry> constants;
        std::vector<VkBool32> constantValues;
    };

    ComputeBuild(Stage compute, VkPipelineLayout arguments, std::string name) : stage(std::move(compute)), layout(arguments), label(std::move(name)) {}

    // Creates the pipeline through the cache, which Vulkan guards itself. Throws `std::runtime_error` when the driver refuses it.
    [[nodiscard]] VkPipeline create(PipelineCache& cache) const;

  private:
    Stage stage;
    VkPipelineLayout layout;
    std::string label;
};

} // namespace haylen::gpu::vulkan
