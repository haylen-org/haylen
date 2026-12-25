#pragma once

#include <optional>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/text/ShaperClient.hpp"
#include "haylen/text/ShapersProvider.hpp"

namespace haylen::text {

class FontLibrary;

// The provider of `haylen.text.Shapers`, which adds the shapers of plugins of any language to the ones of the font library.
class ShapersService final : public ShapersProvider {
  public:
    explicit ShapersService(FontLibrary& fonts) noexcept : library(fonts) {}

    // Takes the owners of the kernel, which turn the owners of the shapers into their lifetimes, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    HaylenHandle add(ShaperClient shaper, HaylenOwner owner) override;
    void remove(HaylenHandle shaper) override;

  private:
    FontLibrary& library;
    std::optional<core::Owners> owners;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
