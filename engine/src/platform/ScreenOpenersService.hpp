#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/platform/ScreenOpenersProvider.hpp"
#include "haylen/platform/ScreensClient.hpp"

namespace haylen::platform {

// Provides `haylen.platform.ScreenOpeners`, the openers of the screens of plugins that plugins add through the contract, which open their screens before the screens of the platform. The process keeps the one instance, so an opener of an owner that outlives the apps opens its screen for every app the process runs. It lives on the frame thread.
class ScreenOpenersService final : public ScreenOpenersProvider {
  public:
    explicit ScreenOpenersService(core::LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view screen, ScreenOpenerClient opener, HaylenOwner owner) override;
    void remove(HaylenHandle opener) override;

    [[nodiscard]] ScreenOpenerClient find(std::string_view plugin, std::string_view screen) noexcept override;

  private:
    using ScreenHandles = std::map<std::string, HaylenHandle, std::less<>>;

    core::ContractRegistry<ScreenOpenerClient> registry;
    // The openers of the screens of each plugin by the names of the screens, so a lookup allocates nothing.
    std::map<std::string, ScreenHandles, std::less<>> plugins;
};

} // namespace haylen::platform
