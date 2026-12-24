#include "haylen/lua/ValueError.hpp"

#include <format>
#include <utility>

namespace haylen::lua {

ValueError::ValueError(std::string place, std::string_view reason, std::string_view function) : std::runtime_error(describe(place, reason, function)), path(std::move(place)), cause(reason), caller(function) {}

ValueError ValueError::inField(std::string_view field) const {
    const bool nested = !path.empty() && !path.starts_with('[');
    return {std::format("{}{}{}", field, nested ? "." : "", path), cause, caller};
}

ValueError ValueError::inItem(std::size_t item) const {
    const bool nested = !path.empty() && !path.starts_with('[');
    return {std::format("[{}]{}{}", item, nested ? "." : "", path), cause, caller};
}

ValueError ValueError::inFunction(std::string_view function) const {
    return {path, cause, function};
}

std::string ValueError::describe(std::string_view place, std::string_view reason, std::string_view function) {
    const std::string subject = place.empty() ? "A value" : std::format("The field \"{}\"", place);
    const std::string holder = function.empty() ? "" : std::format(" of \"{}\"", function);
    return std::format("{}{} is invalid: {}{}", subject, holder, reason, reason.ends_with('.') ? "" : ".");
}

} // namespace haylen::lua
