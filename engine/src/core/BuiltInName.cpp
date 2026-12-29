#include "haylen/core/BuiltInName.hpp"

#include <format>
#include <stdexcept>

namespace haylen::core {

std::optional<std::string_view> BuiltInName::read(std::string_view name) noexcept {
    return name.starts_with(kPrefix) ? std::optional(name.substr(kPrefix.size())) : std::nullopt;
}

std::string BuiltInName::write(std::string_view shortName) {
    return std::string(kPrefix).append(shortName);
}

void BuiltInName::refuse(std::string_view name) {
    if (read(name)) {
        throw std::invalid_argument(std::format("The name \"{}\" starts with \"haylen.\", which only the engine gives. Use another name.", name));
    }
}

} // namespace haylen::core
