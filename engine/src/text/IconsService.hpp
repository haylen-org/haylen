#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/text/IconsClient.hpp"
#include "haylen/text/IconsProvider.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class LifetimesService;
}

namespace haylen::text {

class RichTextRegistry;

// The provider of `haylen.text.Icons`, which loads the images of the icons that plugins of any language add and adds the icons to the registry of rich text.
class IconsService final : public IconsProvider {
  public:
    // Takes the owners of the kernel, which turn the owners of the icons into their lifetimes, the assets that load the images and the registry that keeps the icons, once the engine starts the plugin.
    void start(core::LifetimesService& owners, assets::Manager& manager, RichTextRegistry& icons) noexcept {
        lifetimes = &owners;
        assets = &manager;
        registry = &icons;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const IconsClient::Icon& icon, HaylenOwner owner) override;
    void remove(HaylenHandle icon) override;

  private:
    core::LifetimesService* lifetimes = nullptr;
    assets::Manager* assets = nullptr;
    RichTextRegistry* registry = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
