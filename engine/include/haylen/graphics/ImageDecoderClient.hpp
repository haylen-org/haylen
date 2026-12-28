// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `b08c38ff454da55ccb82497f65aad4a410cad99a678fd050da876799a1f68d51`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics {

// The client of the interface `haylen.graphics.ImageDecoder`, which calls the table of its provider. Decodes the files of one image format, such as a format that a plugin adds or reads in its own way, which `ImageDecoders` holds. Any thread calls a decoder, so it keeps no state of a file.
class ImageDecoderClient final {
  public:
    // What the pixels of a decoded image hold.
    enum class Pixels : std::uint32_t {
        Rgba8,
        RgbaFloat,
    };

    // One extension of the files of the format.
    struct Extension {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_IMAGE_DECODER_EXTENSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.ImageDecoder.Extension";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsImageDecoderExtension toC(const Extension& value) noexcept {
            HaylenGraphicsImageDecoderExtension result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Extension fromC(const HaylenGraphicsImageDecoderExtension& value) noexcept {
            Extension result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    // The size of the image that the header of a file declares.
    struct Size {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_IMAGE_DECODER_SIZE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.ImageDecoder.Size";

        std::int32_t width{};
        std::int32_t height{};
        ImageDecoderClient::Pixels pixels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsImageDecoderSize toC(const Size& value) noexcept {
            HaylenGraphicsImageDecoderSize result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.pixels = static_cast<std::uint32_t>(value.pixels);
            return result;
        }
        [[nodiscard]] static Size fromC(const HaylenGraphicsImageDecoderSize& value) noexcept {
            Size result;
            result.width = value.width;
            result.height = value.height;
            result.pixels = static_cast<ImageDecoderClient::Pixels>(value.pixels);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.ImageDecoder";

    ImageDecoderClient() = default;
    explicit ImageDecoderClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsImageDecoderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->listExtensions == nullptr) {
            return "the function \"listExtensions\"";
        }
        if (table->recognizes == nullptr) {
            return "the function \"recognizes\"";
        }
        if (table->measure == nullptr) {
            return "the function \"measure\"";
        }
        if (table->decode == nullptr) {
            return "the function \"decode\"";
        }
        return {};
    }

    void listExtensions(HaylenSink extensions) const noexcept {
        table->listExtensions(self, extensions);
    }

    [[nodiscard]] bool recognizes(std::span<const std::byte> file) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->recognizes(self, haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "recognizes");
        return result;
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
    const HaylenGraphicsImageDecoderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::ImageDecoderClient::Pixels> : EnumTable<haylen::graphics::ImageDecoderClient::Pixels> {
    static constexpr std::array<Entry, 2> kNames{{{"rgba8", Value::Rgba8}, {"rgbaFloat", Value::RgbaFloat}}};
};

} // namespace haylen::core
