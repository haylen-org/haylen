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

std::string ValueError::describe(std::string_view place, std::string_view reason, std::string_view function) {
    std::string subject = "A value";
    if (!place.empty()) {
        subject = std::format("The field \"{}\"", place);
    } else if (!function.empty()) {
        subject = std::format("A value of \"{}\"", function);
    }

    return std::format("{} is invalid: {}{}", subject, reason, reason.ends_with('.') ? "" : ".");
}

} // namespace haylen::lua
