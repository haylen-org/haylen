#pragma once

#include <memory>

#include "gpu/LentGlContext.hpp"
#include "gpu/LentWindowTransactions.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// A surface of the platform as a device of a plugin receives it, with the context and the transactions of its window that the contract lends for as long as the device draws into it.
class LentSurface final {
  public:
    // The platform keeps the context and the transactions of the surface as long as its window, while the text of its canvas lasts only for the call that receives the surface.
    // A window that comes back brings its context and its transactions through the objects of the surface that it had before, when there is one.
    explicit LentSurface(const Surface& value, const LentSurface* before = nullptr);
    LentSurface(const LentSurface&) = delete;
    LentSurface& operator=(const LentSurface&) = delete;

    [[nodiscard]] const GraphicsDeviceClient::Surface& get() const noexcept {
        return surface;
    }

  private:
    std::shared_ptr<LentGlContext> context;
    std::shared_ptr<LentWindowTransactions> transactions;
    GraphicsDeviceClient::Surface surface{};
};

} // namespace haylen::gpu
