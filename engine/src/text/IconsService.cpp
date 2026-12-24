#include "text/IconsService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/text/RichTextRegistry.hpp"

namespace haylen::text {

HaylenHandle IconsService::add(std::string_view name, const IconsClient::Icon& icon, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const graphics::Texture picture = getPicture(name, icon);
    try {
        return handles.add(registry->addIcon(std::string(name), {.texture = picture, .source = icon.source, .size = icon.size}, lifetime));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

graphics::Texture IconsService::getPicture(std::string_view name, const IconsClient::Icon& icon) const {
    if (icon.path.empty() == (icon.texture == 0)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The text icon \"{}\" needs either the path of its image or its texture.", name));
    }

    return icon.texture != 0 ? graphics::ContractTextures::getTexture(*engine, icon.texture) : engine->getAssets().load<graphics::Texture>("texture", icon.path);
}

void IconsService::remove(HaylenHandle icon) {
    handles.remove(icon, std::format("The text icon {}", icon));
}

} // namespace haylen::text
