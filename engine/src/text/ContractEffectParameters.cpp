#include "text/ContractEffectParameters.hpp"

namespace haylen::text {

bool ContractEffectParameters::has(std::string_view key) noexcept {
    return parameters.has(key);
}

std::string_view ContractEffectParameters::getText(std::string_view key) noexcept {
    const auto found = parameters.getValues().find(key);
    return found != parameters.getValues().end() ? std::string_view(found->second) : std::string_view();
}

float ContractEffectParameters::getNumber(std::string_view key, float byDefault) {
    return parameters.getNumber(key, byDefault);
}

math::Color ContractEffectParameters::getColor(std::string_view key, math::Color byDefault) {
    return parameters.getColor(key, byDefault);
}

} // namespace haylen::text
