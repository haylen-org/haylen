#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/PluginCalls.hpp"
#include "haylen/graphics/ImageDecoder.hpp"
#include "haylen/graphics/ImageDecoderClient.hpp"

namespace haylen::graphics {

// A decoder of image files that a plugin adds through `haylen.graphics.ImageDecoders`, which the decoders of the engine ask like any other.
class ContractImageDecoder final : public ImageDecoder {
  public:
    // Lists the extensions of the decoder once. Throws `std::invalid_argument` for a decoder without extensions or with an extension that does not start with a dot.
    explicit ContractImageDecoder(ImageDecoderClient decoder);

    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override;
    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> encoded) const override;
    [[nodiscard]] Size measure(std::span<const std::uint8_t> encoded, std::string_view file) const override;

    // Decodes into memory of exactly the pixels of the size, which the image or the light keeps without a copy.
    [[nodiscard]] Decoded decode(std::span<const std::uint8_t> encoded, const Size& size, std::string_view file) const override;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    static void collect(void* user, const void* item);

    ImageDecoderClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The image decoder of a plugin");
    std::vector<std::string> extensions;
    std::vector<std::string_view> views;
};

} // namespace haylen::graphics
