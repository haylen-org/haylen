#pragma once

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/VectorFormatClient.hpp"
#include "haylen/graphics/VectorFormatsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::graphics {

class VectorFormats;

// The provider of `haylen.graphics.VectorFormats`, which adds the formats of plugins of any language to the formats of vector images of the graphics plugin.
class VectorFormatsService final : public VectorFormatsProvider {
  public:
    explicit VectorFormatsService(VectorFormats& value) noexcept : formats(value) {}

    // Takes the owners of the kernel, which turn the owners of the formats into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(VectorFormatClient format, HaylenOwner owner) override;
    void remove(HaylenHandle format) override;

  private:
    VectorFormats& formats;
    core::LifetimesService* lifetimes = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::graphics
