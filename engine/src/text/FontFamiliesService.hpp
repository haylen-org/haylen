#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/text/FontFamiliesClient.hpp"
#include "haylen/text/FontFamiliesProvider.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class LifetimesService;
}

namespace haylen::text {

class FontLibrary;

// The provider of `haylen.text.FontFamilies`, which loads the fonts of the families that plugins of any language add and adds them to the font library.
class FontFamiliesService final : public FontFamiliesProvider {
  public:
    explicit FontFamiliesService(FontLibrary& fonts) noexcept : library(fonts) {}

    // Takes the owners of the kernel, which turn the owners of the families into their lifetimes, and the assets that load the fonts, once the engine starts the plugin.
    void start(core::LifetimesService& owners, assets::Manager& manager) noexcept {
        lifetimes = &owners;
        assets = &manager;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const FontFamiliesClient::Family& family, HaylenOwner owner) override;
    void remove(HaylenHandle family) override;

  private:
    FontLibrary& library;
    core::LifetimesService* lifetimes = nullptr;
    assets::Manager* assets = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
