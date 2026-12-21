#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/platform/BridgeHandlersProvider.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::platform {

// Provides `haylen.platform.BridgeHandlers`, the handlers of the calls of apps that plugins add through the contract, which answer before the native parts of the platform. The process keeps the one instance, so a handler of an owner that outlives the apps answers every app the process runs. It lives on the frame thread.
class BridgeHandlersService final : public BridgeHandlersProvider {
  public:
    explicit BridgeHandlersService(core::LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(std::string_view method, BridgeHandlerClient handler, HaylenOwner owner) override;
    void remove(HaylenHandle handler) override;

    // Hands the call to the handler of its method and returns `true`, or returns `false` when no handler answers the method.
    bool dispatch(const NativeCallsClient::Call& call);

    // Tells the handler of the method that the app gave the call up, and returns `false` when no handler answers the method.
    bool cancel(std::uint64_t id, std::string_view method);

  private:
    core::ContractRegistry<BridgeHandlerClient> registry;
    std::map<std::string, HaylenHandle, std::less<>> methods;
};

} // namespace haylen::platform
