#include "ui/PresentationStylesService.hpp"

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
#include "ui/ContractPresentationStyle.hpp"

namespace haylen::ui {

HaylenHandle PresentationStylesService::add(std::string_view name, PresentationStyleClient style, HaylenOwner owner) {
    if (!style.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The presentation style \"{}\" was added without the object that answers for it.", name));
    }

    try {
        auto adapter = std::make_shared<ContractPresentationStyle>(style, ContractPresentationStyle::toTraits(style.describe()));
        core::Connection connection = ui.getNavigation().getPresentationStyles().add(std::string(name), std::move(adapter), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void PresentationStylesService::remove(HaylenHandle style) {
    handles.remove(style, std::format("The presentation style {}", style));
}

} // namespace haylen::ui
