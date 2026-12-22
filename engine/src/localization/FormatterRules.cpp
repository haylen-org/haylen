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

    const auto outside = [](std::int32_t digits) { return digits < -1 || digits > kMaxFractionDigits; };
    const bool crossed = options.minimumFractionDigits >= 0 && options.maximumFractionDigits >= 0 && options.minimumFractionDigits > options.maximumFractionDigits;
    if (outside(options.minimumFractionDigits) || outside(options.maximumFractionDigits) || crossed) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "Fraction digits run from 0 to 20, with the minimum not above the maximum.");
    }

    const bool letters = options.currency.size() == 3 && std::ranges::all_of(options.currency, [](char letter) { return letter >= 'A' && letter <= 'Z'; });
    if (options.style == FormatterClient::NumberStyle::Currency && !letters) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A currency is its ISO 4217 code of three capital letters, such as \"EUR\".");
    }
}

void FormatterRules::checkDate(const FormatterClient::DateOptions& options) {
    if (options.timeZone == FormatterClient::TimeZone::Offset && (options.offsetMinutes < -kMaxOffsetMinutes || options.offsetMinutes > kMaxOffsetMinutes)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A time zone offset runs from -1080 to 1080 minutes.");
    }
}

void FormatterRules::checkMonth(std::int32_t month) {
    if (month < 1 || month > 12) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A month runs from 1 for January to 12 for December.");
    }
}

} // namespace haylen::localization
