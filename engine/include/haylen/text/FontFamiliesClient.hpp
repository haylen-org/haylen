// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `9a35241acf7ae2d6ab83019ac70e9371c6d84fc28bba8a20315d23407b6184f2`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::text {

// The client of the service `haylen.text.FontFamilies`, which calls the table of its provider. The families of fonts that names find, in a theme, a `[font]` tag of rich text and a draw. The name `default` is the family that text without a font draws with, and `monospace` the one of code, and a plugin replaces either of them, as it replaces any family, by adding a family under its name.
class FontFamiliesClient final {
  public:
    // The fonts of a family, each the path of a font asset, such as `@brand-kit/fonts/text.ttf`, or an empty text for a face that the family lacks, which the engine draws from a face it has.
    struct Family {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_FONT_FAMILIES_FAMILY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.FontFamilies.Family";

        std::string_view regular{};
        std::string_view bold{};
        std::string_view italic{};
        std::string_view boldItalic{};
        std::string_view mono{};
        std::span<const HaylenString> fallbacks{};
        bool withoutSystemFonts{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextFontFamiliesFamily toC(const Family& value) noexcept {
            HaylenTextFontFamiliesFamily result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.regular = haylen::core::ContractValues::toC(value.regular);
            result.bold = haylen::core::ContractValues::toC(value.bold);
            result.italic = haylen::core::ContractValues::toC(value.italic);
            result.boldItalic = haylen::core::ContractValues::toC(value.boldItalic);
            result.mono = haylen::core::ContractValues::toC(value.mono);
            result.fallbacks = value.fallbacks.data();
            result.fallbacksCount = value.fallbacks.size();
            result.withoutSystemFonts = value.withoutSystemFonts;
            return result;
        }
        [[nodiscard]] static Family fromC(const HaylenTextFontFamiliesFamily& value) noexcept {
            Family result;
            result.regular = haylen::core::ContractValues::fromC(value.regular);
            result.bold = haylen::core::ContractValues::fromC(value.bold);
            result.italic = haylen::core::ContractValues::fromC(value.italic);
            result.boldItalic = haylen::core::ContractValues::fromC(value.boldItalic);
            result.mono = haylen::core::ContractValues::fromC(value.mono);
            result.fallbacks = value.fallbacksCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.fallbacks, value.fallbacksCount);
            result.withoutSystemFonts = value.withoutSystemFonts;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.FontFamilies";

    FontFamiliesClient() = default;
    explicit FontFamiliesClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextFontFamiliesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, const FontFamiliesClient::Family& family, HaylenOwner owner) const {
        const HaylenTextFontFamiliesFamily familyValue = FontFamiliesClient::Family::toC(family);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), &familyValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle family) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, family, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTextFontFamiliesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
