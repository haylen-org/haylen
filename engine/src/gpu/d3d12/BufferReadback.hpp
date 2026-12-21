#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "gpu/d3d12/Staging.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::d3d12 {

// The copy of a range of a buffer into a buffer of a readback heap, whose bytes `poll` hands over as they are once the GPU finished the copy.
class BufferReadback final : public Device::Readback {
  public:
    BufferReadback(Staging copy, std::size_t bytes);

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> poll() override;

  private:
    Staging readback;
    std::size_t size = 0;
    bool delivered = false;
};

} // namespace haylen::gpu::d3d12
