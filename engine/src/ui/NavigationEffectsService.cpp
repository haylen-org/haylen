#include "ui/NavigationEffectsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractNavigationEffect.hpp"

namespace haylen::ui {

HaylenHandle NavigationEffectsService::add(std::string_view name, NavigationEffectClient effect, HaylenOwner owner) {
    if (!effect.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The navigation effect \"{}\" needs the object that poses its screens.", name));
    }

    try {
        auto adapter = std::make_shared<ContractNavigationEffect>(effect);
        core::Connection connection = ui.getNavigation().getEffects().add(std::string(name), std::move(adapter), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void NavigationEffectsService::remove(HaylenHandle effect) {
    handles.remove(effect, std::format("The navigation effect {}", effect));
}

} // namespace haylen::ui
