#pragma once

#include <mutex>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

// Collects the GPU objects whose owners died, from any thread, so they are destroyed on the frame thread once no queued draw can use them.
class ResourceGraveyard final {
  public:
    void bury(gpu::Device::Image image);
    void bury(gpu::Device::Buffer buffer);
    void bury(gpu::Device::Program program);
    void bury(gpu::Device::Pipeline pipeline);
    void bury(gpu::Device::Sampler sampler);
    void bury(gpu::Device::QuerySet queries);
    void collect(gpu::Device& device);

  private:
    struct Dead {
        void clear() noexcept;

        std::vector<gpu::Device::Image> images;
        std::vector<gpu::Device::Buffer> buffers;
        std::vector<gpu::Device::Program> programs;
        std::vector<gpu::Device::Pipeline> pipelines;
        std::vector<gpu::Device::Sampler> samplers;
        std::vector<gpu::Device::QuerySet> querySets;
    };

    std::mutex mutex;
    Dead buried;

    // The objects that a collection destroys, which trade places with the buried ones, so both lists keep their room and a frame that replaces an object allocates nothing.
    Dead collected;
};

} // namespace haylen::graphics
