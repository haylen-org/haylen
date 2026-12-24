#pragma once

#include <functional>
#include <utility>

#include "haylen/gpu/GraphicsPacerClient.hpp"
#include "haylen/gpu/GraphicsPacerProvider.hpp"

namespace haylen::gpu {

// The function of the platform that plays a frame lent through `haylen.gpu.GraphicsPacer` to a device of a plugin, which releases it once.
class LentPacer final : public GraphicsPacerProvider {
  public:
    // Lends the function, or no object for none.
    [[nodiscard]] static GraphicsPacerClient lend(std::function<void()> due);

    void play() override;
    void release() noexcept override;

  private:
    explicit LentPacer(std::function<void()> lent) noexcept : due(std::move(lent)) {}

    std::function<void()> due;
};

} // namespace haylen::gpu
