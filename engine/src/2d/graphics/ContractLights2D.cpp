#include "2d/graphics/ContractLights2D.hpp"

#include <format>
#include <limits>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/ContractTextures.hpp"

namespace haylen::graphics2d {

lighting2d::Light2D ContractLights2D::toLight(const core::Engine& engine, const Canvases2DClient::Light& light) {
    using Light = lighting2d::Light2D;
    return {
        .type = core::ContractEnums::convert<Light::Type>(light.type, "type of a light"),
        .position = light.position,
        .radius = light.radius,
        .color = light.color,
        .intensity = light.intensity,
        .rotation = light.rotation,
        .scale = light.scale,
        .texture = light.texture == 0 ? graphics::Texture{} : graphics::ContractTextures::getTexture(engine, light.texture),
        .innerConeAngle = light.innerConeAngle,
        .outerConeAngle = light.outerConeAngle,
        .height = light.height,
        .blend = core::ContractEnums::convert<Light::Blend>(light.blend, "blend of a light"),
        .itemMask = toLightMask(light.itemMask, "item mask"),
        .layerMin = light.layerMin,
        .layerMax = light.layerMax,
        .castsShadows = light.castsShadows,
        .shadowFilter = core::ContractEnums::convert<Light::ShadowFilter>(light.shadowFilter, "shadow filter"),
        .shadowColor = light.shadowColor,
        .shadowSmoothness = light.shadowSmoothness,
        .shadowMask = light.shadowMask,
    };
}

void ContractLights2D::writeOccluder(const Canvases2DClient::Occluder& occluder, lighting2d::Occluder2D& written) {
    written.cull = core::ContractEnums::convert<lighting2d::Occluder2D::Cull>(occluder.cull, "cull of an occluder");
    written.points.clear();
    for (const HaylenVec2 point : occluder.points) {
        written.points.push_back(core::ContractValues::fromC(point));
    }

    written.closed = occluder.closed;
    written.mask = occluder.mask;
    written.position = occluder.position;
    written.rotation = occluder.rotation;
    written.scale = occluder.scale;
}

std::uint8_t ContractLights2D::toLightMask(std::uint32_t mask, std::string_view what) {
    if (mask > std::numeric_limits<std::uint8_t>::max()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} {} names more than the 8 light masks that draws take, which are the bits 1 to 128.", what, mask));
    }

    return static_cast<std::uint8_t>(mask);
}

} // namespace haylen::graphics2d
