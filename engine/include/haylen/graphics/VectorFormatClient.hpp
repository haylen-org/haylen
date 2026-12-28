// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `a9bd0afefcc7db5f3f63b0f8b237f55849016fa2dd33f6b60826cbc65010e4d6`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VectorPictureClient.hpp"

namespace haylen::graphics {

// The client of the interface `haylen.graphics.VectorFormat`, which calls the table of its provider. Reads the files of one format of vector images, such as a format that a plugin adds or reads in its own way, which `VectorFormats` holds. The threads of the workers call every function, several at once, so a format keeps no state of a file, and each file that it opens gets a picture of its own.
class VectorFormatClient final {
  public:
    // One extension of the files of the format.
    struct Extension {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VECTOR_FORMAT_EXTENSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.VectorFormat.Extension";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVectorFormatExtension toC(const Extension& value) noexcept {
            HaylenGraphicsVectorFormatExtension result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Extension fromC(const HaylenGraphicsVectorFormatExtension& value) noexcept {
            Extension result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.VectorFormat";

    VectorFormatClient() = default;
    explicit VectorFormatClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsVectorFormatTable*>(object.table)), self(object.self) {}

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
        if (table->open == nullptr) {
            return "the function \"open\"";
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

    [[nodiscard]] VectorPictureClient open(std::span<const std::byte> file) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<VectorPictureClient>(result, kName, "open");
        return VectorPictureClient(result);
    }

  private:
    const HaylenGraphicsVectorFormatTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
