#pragma once

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/text/FontFormatClient.hpp"
#include "haylen/text/FontFormatsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::text {

class FontLibrary;

// The provider of `haylen.text.FontFormats`, which adds the font formats of plugins of any language to the ones of the font library.
class FontFormatsService final : public FontFormatsProvider {
  public:
    explicit FontFormatsService(FontLibrary& fonts) noexcept : library(fonts) {}

    // Takes the owners of the kernel, which turn the owners of the font formats into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(FontFormatClient format, HaylenOwner owner) override;
    void remove(HaylenHandle format) override;

  private:
    FontLibrary& library;
    core::LifetimesService* lifetimes = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
