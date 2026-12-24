#include "ui/ThemesService.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::ui {

HaylenHandle ThemesService::add(std::string_view definition, std::string_view base, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    try {
        const core::Json document = core::JsonReader::parseSubject(definition, kSubject);
        Theme theme = ui.readTheme(*engine, core::JsonReader::fromSubject(document, std::string(kSubject)), base.empty() ? Ui::kDefaultTheme : base);
        return handles.add(ui.addTheme(std::move(theme), lifetime));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ThemesService::remove(HaylenHandle theme) {
    handles.remove(theme, std::format("The theme {}", theme));
}

// A change that moves eases along the standard curve of the theme it leaves, as a change of the theme from a script does.
void ThemesService::setActive(std::string_view name, const ThemesClient::Change& options) {
    if (!std::isfinite(options.seconds) || options.seconds < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The seconds of a change of theme must be a finite number of 0 or more.");
    }

    if (ui.findTheme(name) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The UI has no theme named \"{}\". Add the theme first.", name));
    }

    const Ui::ThemeTransition transition{.duration = options.seconds, .easing = ui.getTheme().getEasing(Theme::Easing::Standard)};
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
