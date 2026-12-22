#include "3d/graphics/Materials3DService.hpp"

#include <format>
#include <stdexcept>

#include "3d/graphics/ContractShader3D.hpp"
#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics3d {

const Material3D& Materials3DService::get(HaylenHandle material) const {
    const Material3D* found = materials.find(material);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The material {} of 3D was released or its owner ended.", material));
    }

    return *found;
}

HaylenHandle Materials3DService::create(HaylenOwner owner, const Materials3DClient::Options& options) {
    Material3D::Options made;
    if (!options.shader.empty()) {
        made.shader = ContractShader3D::parse(options.shader, "material of a plugin");
    }

    made.model = core::ContractEnums::convert<Material3D::Model>(options.model, "lighting model");
    made.baseColor = options.baseColor;
    made.metallic = options.metallic;
    made.roughness = options.roughness;
    made.emissiveColor = options.emissiveColor;
    made.emissiveStrength = options.emissiveStrength;
    made.alphaMode = core::ContractEnums::convert<Material3D::AlphaMode>(options.alphaMode, "alpha mode");
    made.alphaCutoff = options.alphaCutoff;
    made.doubleSided = options.doubleSided;

    try {
        return materials.add(Material3D::create(made), engine->getKernel().getLifetimes().toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Materials3DService::release(HaylenHandle material) {
    materials.remove(material, std::format("The material {} of 3D", material));
}

// Every handle of a material shares its values, so the copy that `get` returns sets them for the passes that draw with it.
void Materials3DService::set(HaylenHandle material, std::string_view name, std::span<const float> values) {
    Material3D shared = get(material);
    try {
        shared.set(name, values);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

} // namespace haylen::graphics3d
