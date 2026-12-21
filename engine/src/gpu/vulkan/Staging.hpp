#pragma once

#include <memory>
#include <utility>

#include "gpu/MappedReadback.hpp"
#include "gpu/vulkan/ReadbackQueue.hpp"

namespace haylen::gpu::vulkan {

// A copy of the readback queue, which maps once its fence signals. A copy whose device went before it was read fails.
class Staging final : public MappedReadback::Staging {
  public:
    explicit Staging(std::shared_ptr<ReadbackQueue::Copy> started) noexcept : copy(std::move(started)) {}

    [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
    void unmap() noexcept override;

  private:
    std::shared_ptr<ReadbackQueue::Copy> copy;
};

} // namespace haylen::gpu::vulkan
