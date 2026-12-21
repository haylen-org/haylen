#include "ui/AccessibilityProvidersService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractAccessibility.hpp"

namespace haylen::ui {

HaylenHandle AccessibilityProvidersService::add(std::string_view label, AccessibilityProviderClient provider, HaylenOwner owner) {
    if (!provider.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The accessibility provider \"{}\" needs the object that describes its elements.", label));
    }

    try {
        core::Connection connection = ui.getAccessibilityProviders().add(std::string(label), std::make_shared<ContractAccessibility>(provider), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void AccessibilityProvidersService::remove(HaylenHandle provider) {
    handles.remove(provider, std::format("The accessibility provider {} of the UI", provider));
}

} // namespace haylen::ui
