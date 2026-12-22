#include "ui/MessageStylesService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/MessageStyles.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::ui {

HaylenHandle MessageStylesService::add(std::string_view name, MessageStyleClient style, HaylenOwner owner) {
    if (!style.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The message style \"{}\" was added without the object that answers for it.", name));
    }

    try {
        const MessageStyle described = toStyle(name, style.describe());
        core::Connection connection = ui.getNavigation().getMessageStyles().add(std::string(name), described, engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void MessageStylesService::remove(HaylenHandle style) {
    handles.remove(style, std::format("The message style {}", style));
}

// The values of the contract carry the names of the values of the engine, so each one maps by its name.
MessageStyle MessageStylesService::toStyle(std::string_view name, const MessageStyleClient::Traits& described) {
    const bool known = core::EnumNames<MessageStyleClient::Position>::indexOf(described.position) && core::EnumNames<MessageStyleClient::Corners>::indexOf(described.corners) && core::EnumNames<MessageStyleClient::Travel>::indexOf(described.travel);
    if (!known) {
        throw std::invalid_argument(std::format("The message style \"{}\" described a position, corners or a travel that the contract does not describe.", name));
    }

    return {
        .position = core::EnumNames<MessageStack::Position>::fromName(core::EnumNames<MessageStyleClient::Position>::name(described.position)).value(),
        .duration = described.duration,
        .actionDuration = described.actionDuration,
        .limit = described.limit,
        .replaces = described.replaces,
        .fill = described.fill,
        .corners = core::EnumNames<MessageStyle::Corners>::fromName(core::EnumNames<MessageStyleClient::Corners>::name(described.corners)).value(),
        .travel = core::EnumNames<MessageStyle::Travel>::fromName(core::EnumNames<MessageStyleClient::Travel>::name(described.travel)).value(),
    };
}

} // namespace haylen::ui
