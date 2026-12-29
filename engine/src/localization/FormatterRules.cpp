#include "haylen/localization/FormatterRules.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::localization {

void FormatterRules::checkNumber(double value, const FormatterClient::NumberOptions& options) {
    if (!std::isfinite(value)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A number to format must be finite.");
    }

    const std::uint32_t minimum = options.hasMinimumFractionDigits ? options.minimumFractionDigits : 0U;
    const std::uint32_t maximum = options.hasMaximumFractionDigits ? options.maximumFractionDigits : kMaxFractionDigits;
    if (maximum > kMaxFractionDigits || minimum > maximum) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "Fraction digits run from 0 to 20, with the minimum not above the maximum.");
    }

    const bool letters = options.currency.size() == 3 && std::ranges::all_of(options.currency, [](char letter) { return letter >= 'A' && letter <= 'Z'; });
    if (options.style == FormatterClient::NumberStyle::Currency && !letters) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A currency is its ISO 4217 code of three capital letters, such as \"EUR\".");
    }
}

void FormatterRules::checkDate(const FormatterClient::DateOptions& options) {
    if (options.timeZone == FormatterClient::TimeZone::Offset && (options.offsetSeconds < -kMaxOffsetSeconds || options.offsetSeconds > kMaxOffsetSeconds)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A time zone offset runs from -64800 to 64800 seconds.");
    }
}

void FormatterRules::checkMonth(std::int32_t month) {
    if (month < 1 || month > 12) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A month runs from 1 for January to 12 for December.");
    }
}

} // namespace haylen::localization
