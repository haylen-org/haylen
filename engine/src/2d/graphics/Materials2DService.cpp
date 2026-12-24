#include "2d/graphics/Materials2DService.hpp"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics2d {

Material2D Materials2DService::get(HaylenHandle material) const {
    return material == 0 ? Material2D{} : require(material);
}

HaylenHandle Materials2DService::create(HaylenOwner owner, const Materials2DClient::Options& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(options.shader.data());
    try {
        return materials.add(Material2D(graphics::Shader::parse(std::vector<std::uint8_t>(bytes, bytes + options.shader.size()), "material of a plugin")), lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Materials2DService::release(HaylenHandle material) {
    materials.remove(material, std::format("The material {} of 2D", material));
}

// Every handle of a material shares its values, so the copy sets them for the lists that draw with it.
void Materials2DService::set(HaylenHandle material, std::string_view name, std::span<const float> values) {
    Material2D shared = require(material);
    try {
        shared.set(name, values);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Materials2DService::setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) {
    Material2D shared = require(material);
    graphics::Texture shown = graphics::ContractTextures::getTexture(*engine, texture);
    try {
        shared.setTexture(name, std::move(shown));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Material2D Materials2DService::require(HaylenHandle material) const {
    const Material2D* found = materials.find(material);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The material {} of 2D was released or its owner ended.", material));
    }

    return *found;
}

} // namespace haylen::graphics2d
