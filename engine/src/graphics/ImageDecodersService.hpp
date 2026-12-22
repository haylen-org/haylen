#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/graphics/ImageDecoderClient.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/ImageDecodersProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::graphics {

// The provider of `haylen.graphics.ImageDecoders`, which adds the decoders of plugins to the decoders of the graphics plugin and decodes files through them for plugins of any language.
class ImageDecodersService final : public ImageDecodersProvider {
  public:
    explicit ImageDecodersService(ImageDecoders& value) noexcept : decoders(value) {}

    // Takes the owners of the kernel, which turn the owners of the decoders into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Removes the decoders that plugins added once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(ImageDecoderClient decoder, HaylenOwner owner) override;
    void remove(HaylenHandle decoder) override;
    [[nodiscard]] ImageDecoderClient::Size measure(std::span<const std::byte> file) override;
    void decode(std::span<const std::byte> file, varn_dataview* target) override;

  private:
    // Returns the decoder that recognizes the file, failing with `unsupported` when none does.
    [[nodiscard]] std::shared_ptr<const ImageDecoder> find(std::span<const std::uint8_t> encoded) const;

    ImageDecoders& decoders;
    core::LifetimesService* lifetimes = nullptr;
    std::unordered_map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::graphics
