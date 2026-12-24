#pragma once

#include <memory>

#include "gpu/ContractGlContext.hpp"
#include "gpu/ContractWindowTransactions.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// A surface that a plugin hands a device of the engine, such as the one that a factory received and passes on to the device that it wraps, whose context and transactions of the platform come back as they are. The context and the transactions that the plugin makes itself reach the device through the contract for as long as it draws into the surface.
class ContractSurface final {
  public:
    // A window that comes back brings its context and its transactions through the objects of the surface that it had before, when there is one.
    explicit ContractSurface(const GraphicsDeviceClient::Surface& value, const ContractSurface* before = nullptr);
    ContractSurface(const ContractSurface&) = delete;
    ContractSurface& operator=(const ContractSurface&) = delete;

    [[nodiscard]] const Surface& get() const noexcept {
        return surface;
    }

  private:
    std::shared_ptr<ContractGlContext> context;
    std::shared_ptr<ContractWindowTransactions> transactions;
    Surface surface{};
};

} // namespace haylen::gpu
