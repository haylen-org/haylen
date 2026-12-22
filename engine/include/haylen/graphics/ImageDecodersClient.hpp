// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `503a2dae43405d055a98932a6ea14d5b113cc42fa592347d0dbe677ee8680116`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/ImageDecoderClient.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.ImageDecoders`, which calls the table of its provider. The decoders of image files, which every image that the engine reads goes through, starting with the decoders of the engine, of PNG, JPEG, WebP, TGA, BMP and GIF files and of Radiance `.hdr` files. A file whose first bytes a decoder of a plugin recognizes decodes through it before the decoders of the engine, the decoder added last first, and every decode refuses a side longer than the largest side of its caller before a pixel is decoded.
class ImageDecodersClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics.ImageDecoders";

    ImageDecodersClient() = default;
    explicit ImageDecodersClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsImageDecodersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(ImageDecoderClient decoder, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, decoder.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle decoder) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, decoder, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] ImageDecoderClient::Size measure(std::span<const std::byte> file) const {
        HaylenGraphicsImageDecoderSize result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->measure(self, haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "measure");
        return ImageDecoderClient::Size::fromC(result);
    }

    void decode(std::span<const std::byte> file, varn_dataview* target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(file), target, failure.getError());
        failure.check(code, kName, "decode");
    }

  private:
    const HaylenGraphicsImageDecodersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
