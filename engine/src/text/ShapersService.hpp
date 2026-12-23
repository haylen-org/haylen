#pragma once

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/text/ShaperClient.hpp"
#include "haylen/text/ShapersProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::text {

class FontLibrary;

// The provider of `haylen.text.Shapers`, which adds the shapers of plugins of any language to the ones of the font library.
class ShapersService final : public ShapersProvider {
  public:
    explicit ShapersService(FontLibrary& fonts) noexcept : library(fonts) {}

    // Takes the owners of the kernel, which turn the owners of the shapers into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(ShaperClient shaper, HaylenOwner owner) override;
    void remove(HaylenHandle shaper) override;

  private:
    FontLibrary& library;
    core::LifetimesService* lifetimes = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
