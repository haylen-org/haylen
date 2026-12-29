#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/localization/FormatterClient.hpp"

namespace haylen::localization {

// The rules that every formatter of `haylen.localization.Formatter` shares: the language that an app without languages writes in, and the checks of the values, which each provider of the engine runs before it calls its system, so every platform refuses the same values with the same sentence. Each check throws `core::ContractError` with `invalid`.
class FormatterRules final {
  public:
    static constexpr std::uint32_t kMaxFractionDigits = 20;
    static constexpr int kMaxOffsetSeconds = 18 * 3600;

    // The language that numbers, dates and lists are written in while an app has no language of its own.
    static constexpr std::string_view kDefaultLanguage = "en";

    // Returns the language to hand a formatter for the current language of an app, which is empty in an app without languages, while a formatter takes only a language tag.
    [[nodiscard]] static std::string_view resolveLanguage(std::string_view current) noexcept {
        return current.empty() ? kDefaultLanguage : current;
    }

    // A finite number, fraction digits from 0 to 20 where the options have them, with the minimum not above the maximum, and a currency of three capital letters for an amount.
    static void checkNumber(double value, const FormatterClient::NumberOptions& options);

    // An offset from -64800 to 64800 seconds for the `offset` time zone.
    static void checkDate(const FormatterClient::DateOptions& options);

    // A month from 1 for January to 12.
    static void checkMonth(std::int32_t month);
};

} // namespace haylen::localization
