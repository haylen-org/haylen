#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "runtime/cldr/Locale.hpp"

namespace haylen::platform::cldr {

// The locales of the CLDR that `engine/data/cldr-locales.json` holds, which `haylen_art.cldr_tables` writes and the library `haylen-cldr` embeds. A language finds its locale by its own tag, by the locale that an alias names, such as `zh-Hant` for `zh-TW`, or by its tag without its last subtag, down to English, the root language of the formatter. Each locale is read once, with the forms it inherits from its parents.
class Locales final {
  public:
    Locales();

    [[nodiscard]] const Locale& find(std::string_view language);

    // Whether a locale answers for the language by its tag or an alias, without the root language.
    [[nodiscard]] bool has(std::string_view language) const;

    // The digits after the decimal mark of an amount of a currency, which is 2 unless the CLDR gives the currency others.
    [[nodiscard]] int getCurrencyDigits(std::string_view code) const;

  private:
    static constexpr std::string_view kName = "cldr-locales.json";
    static constexpr std::string_view kRoot = "en";
    static constexpr int kCurrencyDigits = 2;

    [[nodiscard]] std::optional<std::string> resolve(std::string_view language) const;
    [[nodiscard]] Locale read(const std::string& id) const;
    static void apply(const core::JsonReader& entry, Locale& locale);

    template <std::size_t Count> static void readTexts(const core::JsonReader& entry, std::string_view key, std::array<std::string, Count>& texts) {
        const std::optional<core::JsonReader> list = entry.find(key);
        if (!list) {
            return;
        }

        list->requireList();
        for (std::size_t index = 0; index < Count; ++index) {
            texts[index] = list->item(index).readText();
        }
    }

    core::Json document;
    std::map<std::string, Locale, std::less<>> locales;
};

} // namespace haylen::platform::cldr
