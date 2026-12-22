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

std::string_view Profiles::findControlAction(std::string_view control) noexcept {
    const auto found = std::ranges::find(kControls, control, &Control::name);
    return found == kControls.end() ? std::string_view() : found->action;
}

} // namespace haylen::platform::openxr
