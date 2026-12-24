#include "text/IconsService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/text/RichTextRegistry.hpp"

namespace haylen::text {

HaylenHandle IconsService::add(std::string_view name, const IconsClient::Icon& icon, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    if (icon.path.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The text icon \"{}\" needs the path of its image.", name));
    }

    const graphics::Texture texture = assets->load<graphics::Texture>("texture", std::string(icon.path), core::Json::object());
    try {
        return handles.add(registry->addIcon(std::string(name), {.texture = texture, .source = icon.source, .size = icon.size}, lifetime));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void IconsService::remove(HaylenHandle icon) {
    handles.remove(icon, std::format("The text icon {}", icon));
}

} // namespace haylen::text
