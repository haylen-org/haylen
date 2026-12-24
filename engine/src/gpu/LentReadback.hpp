#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GraphicsReadbackClient.hpp"
#include "haylen/gpu/GraphicsReadbackProvider.hpp"

namespace haylen::gpu {

// A copy to memory that a device of the engine makes, lent through `haylen.gpu.GraphicsReadback`, whose holder releases it once. It keeps the bytes until then.
class LentReadback final : public GraphicsReadbackProvider {
  public:
    [[nodiscard]] static GraphicsReadbackClient lend(std::unique_ptr<Device::Readback> readback);

    [[nodiscard]] GraphicsReadbackClient::Copy poll() override;
    void release() noexcept override;

  private:
    explicit LentReadback(std::unique_ptr<Device::Readback> lent) noexcept : readback(std::move(lent)) {}

    std::unique_ptr<Device::Readback> readback;
    std::vector<std::uint8_t> bytes;
};

} // namespace haylen::gpu
