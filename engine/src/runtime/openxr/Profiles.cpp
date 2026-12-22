#include "runtime/openxr/Profiles.hpp"

#include <algorithm>

namespace haylen::platform::openxr {

std::string_view Profiles::findName(std::string_view path) noexcept {
    const auto found = std::ranges::find(kProfiles, path, &Profile::path);
    return found == kProfiles.end() ? path : found->name;
}

std::size_t Profiles::findAction(std::string_view name) noexcept {
    const auto found = std::ranges::find(kActions, name, &Action::name);
    return static_cast<std::size_t>(found - kActions.begin());
}

} // namespace haylen::platform::openxr
