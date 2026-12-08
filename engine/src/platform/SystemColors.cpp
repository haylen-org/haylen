#include "haylen/platform/SystemColors.hpp"

#include <algorithm>

namespace haylen::platform {

std::optional<SystemColors::Role> SystemColors::roleFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kRoleNames, name, &std::pair<std::string_view, Role>::first);
    return found != kRoleNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view SystemColors::roleName(Role role) noexcept {
    return kRoleNames[static_cast<std::size_t>(role)].first;
}

} // namespace haylen::platform
