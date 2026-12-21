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

    // Opens the screen with the opener of its plugin and name and returns `true`, or returns `false` when no opener opens it.
    bool open(const ScreensClient::Request& request);

    // Tells the opener of the screen that the app gave it up, and returns `false` when no opener opens it.
    bool cancel(std::string_view plugin, std::string_view screen, std::uint64_t id);

  private:
    // A screen is added under its plugin and its name, which a dot joins like the methods of plugins.
    [[nodiscard]] static std::string makeKey(std::string_view plugin, std::string_view screen);

    core::ContractRegistry<ScreenOpenerClient> registry;
    std::map<std::string, HaylenHandle, std::less<>> screens;
};

} // namespace haylen::platform
