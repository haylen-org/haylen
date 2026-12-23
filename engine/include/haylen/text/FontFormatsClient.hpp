// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `57b8d8a333dca5d4b156565d196b2debcbd2e3570a45ee437c72683be6a1f2b2`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/FontFormatClient.hpp"

namespace haylen::text {

// The client of the service `haylen.text.FontFormats`, which calls the table of its provider. The formats of font files, which every font that the engine reads goes through, the fonts of the system included, starting with the format of the engine, of TrueType and OpenType fonts and collections. A file that a format of a plugin recognizes reads through it before the engine, the format added last first.
class FontFormatsClient final {
  public:
    static constexpr std::string_view kName = "haylen.text.FontFormats";

    FontFormatsClient() = default;
    explicit FontFormatsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextFontFormatsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(FontFormatClient format, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, format.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle format) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, format, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTextFontFormatsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
