#include "haylen/text/FontAssetOptions.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::text {

// The values convert only once they fit their types, since a number past the range of its type has no conversion.
TrueTypeFont::Options FontAssetOptions::read(const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("Expected font options to be a JSON object.");
    }

    for (const auto& [key, value] : options.items()) {
        if (std::ranges::find(kKeys, key) == kKeys.end()) {
            throw std::invalid_argument("Unknown option \"" + key + "\".");
        }
    }

    TrueTypeFont::Options result;
    result.bakeSize = readSize(options, "bakeSize", result.bakeSize);
    result.spread = readInteger(options, "spread", result.spread);
    result.atlasSize = readInteger(options, "atlasSize", result.atlasSize);
    result.face = readInteger(options, "face", result.face);
    return result;
}

core::Json FontAssetOptions::write(const TrueTypeFont::Options& options) {
    return {{"bakeSize", core::JsonNumber::fromFloat(options.bakeSize)}, {"spread", options.spread}, {"atlasSize", options.atlasSize}, {"face", options.face}};
}

float FontAssetOptions::readSize(const core::Json& options, const char* key, float fallback) {
    if (!options.contains(key)) {
        return fallback;
    }

    const core::Json& value = options.at(key);
    if (!value.is_number()) {
        throw std::invalid_argument(std::string("The font option \"") + key + "\" must be a number, not " + core::JsonValidator::quote(value) + ".");
    }

    const double number = value.get<double>();
    if (!std::isfinite(number) || std::fabs(number) > static_cast<double>(std::numeric_limits<float>::max())) {
        throw std::invalid_argument(std::string("The font option \"") + key + "\" must be a finite number that a float holds, not " + core::JsonValidator::quote(value) + ".");
    }

    return static_cast<float>(number);
}

int FontAssetOptions::readInteger(const core::Json& options, const char* key, int fallback) {
    if (!options.contains(key)) {
        return fallback;
    }

    const core::Json& value = options.at(key);
    if (!value.is_number()) {
        throw std::invalid_argument(std::string("The font option \"") + key + "\" must be a number, not " + core::JsonValidator::quote(value) + ".");
    }

    const double number = value.get<double>();
    const bool whole = std::trunc(number) == number;
    if (!whole || number < static_cast<double>(std::numeric_limits<int>::min()) || number > static_cast<double>(std::numeric_limits<int>::max())) {
        throw std::invalid_argument(std::string("The font option \"") + key + "\" must be a whole number from -2147483648 to 2147483647, not " + core::JsonValidator::quote(value) + ".");
    }

    return static_cast<int>(number);
}

} // namespace haylen::text
