#include "ui/ThemesService.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"
#include "haylen/ui/UiPlugin.hpp"

namespace haylen::ui {

// A change that moves eases along the standard curve of the theme it leaves, as a change of the theme from a script does.
void ThemesService::setActive(std::string_view name, const ThemesClient::Change& options) {
    if (!std::isfinite(options.seconds) || options.seconds < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The seconds of a change of theme must be a finite number of 0 or more.");
    }

    if (ui.findTheme(name) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The UI has no theme named \"{}\". Add the theme first.", name));
    }

    const UiPlugin::ThemeTransition transition{.duration = options.seconds, .easing = ui.getTheme().getEasing(Theme::Easing::Standard)};
    try {
        ui.setTheme(name, transition);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

std::string_view ThemesService::getActive() noexcept {
    return ui.getThemeName();
}

bool ThemesService::isMoving() noexcept {
    return ui.isThemeMoving();
}

} // namespace haylen::ui
