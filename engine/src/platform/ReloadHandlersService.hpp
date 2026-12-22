#pragma once

#include <string>
#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "haylen/platform/ReloadHandlerClient.hpp"
#include "haylen/platform/ReloadHandlersProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

// The provider of `haylen.platform.ReloadHandlers`, which adds the handlers of plugins of any language to hot reload by folder and extension. A handler leaves once it is removed or its owner ends.
class ReloadHandlersService final : public ReloadHandlersProvider {
  public:
    explicit ReloadHandlersService(HotReloadPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view folder, std::string_view extension, ReloadHandlerClient handler, HaylenOwner owner) override;
    void remove(HaylenHandle handler) override;

  private:
    // A handler that a plugin gives through the contract, whose changes take the words of hot reload.
    class ContractHandler final : public HotReloadPlugin::Handler {
      public:
        explicit ContractHandler(ReloadHandlerClient handlerClient) noexcept : client(handlerClient) {}

        [[nodiscard]] Result reload(core::Engine& engine, const std::string& path) override;

      private:
        ReloadHandlerClient client;
    };

    HotReloadPlugin& plugin;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::platform
