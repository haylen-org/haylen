#pragma once

#include <cstdint>

#include "haylen/localization/FormatterClient.hpp"

namespace haylen::localization {

// The checks of the values that every formatter of `haylen.localization.Formatter` takes, which each provider of the engine runs before it calls its system, so every platform refuses the same values with the same sentence. Each check throws `core::ContractError` with `invalid`.
class FormatterRules final {
  public:
    static constexpr int kMaxFractionDigits = 20;
    static constexpr int kMaxOffsetMinutes = 18 * 60;

    // A finite number, fraction digits from 0 to 20 or -1 for the default, with the minimum not above the maximum, and a currency of three capital letters for an amount.
    static void checkNumber(double value, const FormatterClient::NumberOptions& options);

    // An offset from -1080 to 1080 minutes for the `offset` time zone.
    static void checkDate(const FormatterClient::DateOptions& options);

    // A month from 1 for January to 12.
    static void checkMonth(std::int32_t month);
};

} // namespace haylen::localization
