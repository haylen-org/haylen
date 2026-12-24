#pragma once

#include <utility>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GraphicsPreparationClient.hpp"
#include "haylen/gpu/GraphicsPreparationProvider.hpp"

namespace haylen::gpu {

// The preparation of a program by a device of the engine lent through `haylen.gpu.GraphicsPreparation`, whose holder releases it once.
class LentPreparation final : public GraphicsPreparationProvider {
  public:
    // Lends a preparation, or no object for one that waits for nothing.
    [[nodiscard]] static GraphicsPreparationClient lend(Device::Preparation preparation);

    [[nodiscard]] bool isDone() noexcept override;
    void release() noexcept override;

  private:
    explicit LentPreparation(Device::Preparation lent) noexcept : preparation(std::move(lent)) {}

    Device::Preparation preparation;
};

} // namespace haylen::gpu
