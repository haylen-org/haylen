#include "3d/graphics/Materials3DService.hpp"

#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/ContractShader3D.hpp"
#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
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
    made.singlePass = options.singlePass;
    made.blend = core::ContractEnums::convert<Material3D::Blend>(options.blend, "blend");
    made.blendEquation = {
        .colorOperation = core::ContractEnums::convert<gpu::Device::BlendOperation>(options.blendEquation.colorOperation, "blend operation"),
        .sourceColor = core::ContractEnums::convert<gpu::Device::BlendFactor>(options.blendEquation.sourceColor, "blend factor"),
        .destinationColor = core::ContractEnums::convert<gpu::Device::BlendFactor>(options.blendEquation.destinationColor, "blend factor"),
        .alphaOperation = core::ContractEnums::convert<gpu::Device::BlendOperation>(options.blendEquation.alphaOperation, "blend operation"),
        .sourceAlpha = core::ContractEnums::convert<gpu::Device::BlendFactor>(options.blendEquation.sourceAlpha, "blend factor"),
        .destinationAlpha = core::ContractEnums::convert<gpu::Device::BlendFactor>(options.blendEquation.destinationAlpha, "blend factor"),
    };
    made.depthTest = core::ContractEnums::convert<Material3D::DepthTest>(options.depthTest, "depth test");
    made.depthBias = options.depthBias;
    made.depthBiasSlope = options.depthBiasSlope;
    made.colorWrite = {.red = options.colorWrite.red, .green = options.colorWrite.green, .blue = options.colorWrite.blue, .alpha = options.colorWrite.alpha};
    if (options.stencil.enabled) {
        made.stencil = readStencil(options.stencil);
    }

    made.renderOrder = options.renderOrder;
    made.shells = options.shells == 0 ? 1 : options.shells;
    made.tags = readTags(options.tags);
    made.flatShading = options.flatShading;
    made.dither = options.dither;
    made.reactive = options.reactive;
    made.contourWidth = options.contourWidth;
    made.contourUnit = core::ContractEnums::convert<Material3D::ContourUnit>(options.contourUnit, "contour unit");
    made.contourColor = options.contourColor;
    made.wireframeWidth = options.wireframeWidth;
    made.wireframeColor = options.wireframeColor;
    made.wireframeOnly = options.wireframeOnly;

    try {
        return materials.add(Material3D::create(made), engine->getKernel().getLifetimes().toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Material3D::Stencil Materials3DService::readStencil(const Materials3DClient::Stencil& stencil) {
    Material3D::Stencil made{.front = readStencilFace(stencil.front), .reference = readStencilNumber(stencil.reference, "reference"), .readMask = readStencilNumber(stencil.readMask, "read mask"), .writeMask = readStencilNumber(stencil.writeMask, "write mask")};
    if (stencil.separatesBack) {
        made.back = readStencilFace(stencil.back);
    }

    return made;
}

gpu::Device::StencilFace Materials3DService::readStencilFace(const Materials3DClient::StencilFace& face) {
    return {
        .compare = core::ContractEnums::convert<gpu::Device::CompareFunction>(face.compare, "compare function"),
        .fail = core::ContractEnums::convert<gpu::Device::StencilOperation>(face.fail, "stencil operation"),
        .depthFail = core::ContractEnums::convert<gpu::Device::StencilOperation>(face.depthFail, "stencil operation"),
        .pass = core::ContractEnums::convert<gpu::Device::StencilOperation>(face.pass, "stencil operation"),
    };
}

std::uint8_t Materials3DService::readStencilNumber(std::uint32_t number, std::string_view name) {
    if (number > std::numeric_limits<std::uint8_t>::max()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} of the stencil of a material must be a whole number from 0 to 255, not {}.", name, number));
    }

    return static_cast<std::uint8_t>(number);
}

std::vector<std::string> Materials3DService::readTags(std::span<const HaylenString> tags) {
    std::vector<std::string> read;
    read.reserve(tags.size());
    for (const HaylenString& tag : tags) {
        read.emplace_back(core::ContractValues::fromC(tag));
    }

    return read;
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
