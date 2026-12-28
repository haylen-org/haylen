// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `19ba44cfeb4c76354b70c63ac744c211ca2fd20863afb491abfbffe496526f62`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/text/FontFaceClient.hpp"

namespace haylen::text {

// The client of the interface `haylen.text.FontFormat`, which calls the table of its provider. Reads the font files of one format, such as a packed web font or a font of drawn emoji, which `FontFormats` holds. A format either unpacks its files into the bytes of an OpenType font, which the engine reads as any font, or opens a face of its own. Any thread calls a format, so it keeps no state of a file.
class FontFormatClient final {
  public:
    // What a format makes of a file.
    enum class Kind : std::uint32_t {
        OpenType,
        Face,
    };

    // One extension of the files of the format.
    struct Extension {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_FONT_FORMAT_EXTENSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.FontFormat.Extension";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextFontFormatExtension toC(const Extension& value) noexcept {
            HaylenTextFontFormatExtension result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Extension fromC(const HaylenTextFontFormatExtension& value) noexcept {
            Extension result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    // The next bytes of an unpacked font.
    struct Chunk {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_FONT_FORMAT_CHUNK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.FontFormat.Chunk";

        std::span<const std::byte> data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextFontFormatChunk toC(const Chunk& value) noexcept {
            HaylenTextFontFormatChunk result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Chunk fromC(const HaylenTextFontFormatChunk& value) noexcept {
            Chunk result;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.FontFormat";

    FontFormatClient() = default;
    explicit FontFormatClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextFontFormatTable*>(object.table)), self(object.self) {}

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
        if (table->getKind == nullptr) {
            return "the function \"getKind\"";
        }
        if (table->unpack == nullptr && table->open == nullptr) {
            return "one of the functions \"unpack\" and \"open\"";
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

    [[nodiscard]] FontFormatClient::Kind getKind(std::span<const std::byte> file) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getKind(self, haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "getKind");
        return static_cast<FontFormatClient::Kind>(result);
    }

    void unpack(std::span<const std::byte> file, HaylenSink chunks) const {
        if (table->unpack == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The format packs no OpenType font.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unpack(self, haylen::core::ContractValues::toC(file), chunks, failure.getError());
        failure.check(code, kName, "unpack");
    }

    [[nodiscard]] FontFaceClient open(std::span<const std::byte> file, std::uint32_t index) const {
        if (table->open == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The format opens no face.");
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(file), index, &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<FontFaceClient>(result, kName, "open");
        return FontFaceClient(result);
    }

  private:
    const HaylenTextFontFormatTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::FontFormatClient::Kind> : EnumTable<haylen::text::FontFormatClient::Kind> {
    static constexpr std::array<Entry, 2> kNames{{{"openType", Value::OpenType}, {"face", Value::Face}}};
};

} // namespace haylen::core
