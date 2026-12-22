#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"
#include "haylen/platform/NativeViewMakersProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.NativeViewMakers`, the makers of the native views that the engine parts of plugins add through the contract on the platforms that show their views, the desktops. It lives on the frame thread.
class NativeViewMakersService final : public NativeViewMakersProvider {
  public:
    explicit NativeViewMakersService(core::LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view view, NativeViewMakerClient maker, HaylenOwner owner) override;
    void remove(HaylenHandle maker) override;

    // Returns the maker of the view of the plugin, or nothing when no maker makes it.
    [[nodiscard]] std::optional<NativeViewMakerClient> find(std::string_view plugin, std::string_view view) const;

  private:
    // A view is added under its plugin and its name, which a dot joins like the methods of plugins.
    [[nodiscard]] static std::string makeKey(std::string_view plugin, std::string_view view);

    core::ContractRegistry<NativeViewMakerClient> registry;
    std::map<std::string, HaylenHandle, std::less<>> views;
};

} // namespace haylen::platform
