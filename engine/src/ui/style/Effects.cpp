#include "haylen/ui/style/Effects.hpp"

#include <algorithm>

namespace haylen::ui {

std::optional<Effects::Clip> Effects::clipFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kClipNames, name, &std::pair<std::string_view, Clip>::first);
    return found != kClipNames.end() ? std::optional<Clip>(found->second) : std::nullopt;
}

std::string_view Effects::clipName(Clip value) noexcept {
    const auto found = std::ranges::find(kClipNames, value, &std::pair<std::string_view, Clip>::second);
    return found != kClipNames.end() ? found->first : std::string_view{};
}

} // namespace haylen::ui
