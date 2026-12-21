#include "ui/NavigationService.hpp"

#include <memory>
#include <stdexcept>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/UiPlugin.hpp"

namespace haylen::ui {

bool NavigationService::canGoBack() {
    return ui.getNavigation().canGoBack();
}

bool NavigationService::goBack() {
    return ui.getNavigation().goBack();
}

// A message whose properties the navigation refuses, such as one without a text, fails as invalid with the sentence of the navigation.
void NavigationService::showMessage(const core::Variant& properties) {
    try {
        const core::Json message = core::VariantJson::toJson(properties);
        static_cast<void>(ui.getNavigation().showMessage(message));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::ui
