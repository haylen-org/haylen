#include "3d/graphics/Materials3DService.hpp"

#include <cstdint>
#include <format>
#include <limits>
#include <optional>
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
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

const Material3D& Materials3DService::get(HaylenHandle material) const {
    const std::shared_ptr<Material3D>* found = materials.find(material);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The material {} of 3D was released or its owner ended.", material));
    }

    return **found;
}

HaylenHandle Materials3DService::add(const Material3D& material, HaylenOwner owner) {
    return materials.add(std::make_shared<Material3D>(material), engine->getKernel().getLifetimes().toLifetime(owner));
}

HaylenHandle Materials3DService::create(HaylenOwner owner, const Materials3DClient::Options& options) {
    Material3D::Options made;
    if (!options.shader.empty()) {
        made.shader = ContractShader3D::parse(options.shader, "material of a plugin");
    }

    apply(options, made);
    // clang-format off
    return add(core::ContractError::asInvalidResult([&] { return Material3D::create(made); }), owner);
    // clang-format on
}

void Materials3DService::apply(const Materials3DClient::Options& options, Material3D::Options& made) const {
    made.model = core::ContractEnums::convert<Material3D::Model>(options.model, "lighting model");
    made.baseColor = options.baseColor;
    applyTexture(options.baseColorTexture, made.baseColorTexture, made.baseColorTransform);
    made.metallic = options.metallic;
    made.roughness = options.roughness;
    applyTexture(options.metallicRoughnessTexture, made.metallicRoughnessTexture, made.metallicRoughnessTransform);
    applyTexture(options.normalTexture, made.normalTexture, made.normalTransform);
    made.normalScale = options.normalScale;
    applyTexture(options.occlusionTexture, made.occlusionTexture, made.occlusionTransform);
    made.occlusionStrength = options.occlusionStrength;
    made.emissiveColor = options.emissiveColor;
    applyTexture(options.emissiveTexture, made.emissiveTexture, made.emissiveTransform);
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
    made.stencil = options.stencil.enabled ? std::optional(readStencil(options.stencil)) : std::nullopt;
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
    made.matcapTexture = options.matcapTexture == 0 ? graphics::Texture() : graphics::ContractTextures::getTexture(*engine, options.matcapTexture);
}

// A scale of 0 on both axes is the one of a struct of zeros, which repeats the texture once.
void Materials3DService::applyTexture(const Materials3DClient::TextureSlot& slot, graphics::Texture& texture, Material3D::TextureTransform& transform) const {
    texture = slot.texture == 0 ? graphics::Texture() : graphics::ContractTextures::getTexture(*engine, slot.texture);
    transform = {.texCoord = graphics::DeviceCalls::toInt(slot.texCoord), .offset = slot.offset, .rotation = slot.rotation, .scale = slot.scale == math::Vec2{} ? math::Vec2{1.0F, 1.0F} : slot.scale};
}

Materials3DClient::Options Materials3DService::getDefaults() noexcept {
    using Client = Materials3DClient;
    const Material3D::Options options;
    const auto& equation = options.blendEquation;
    return {
        .model = core::ContractEnums::convert<Client::Model>(options.model, "lighting model"),
        .baseColor = options.baseColor,
        .metallic = options.metallic,
        .roughness = options.roughness,
        .normalScale = options.normalScale,
        .occlusionStrength = options.occlusionStrength,
        .emissiveColor = options.emissiveColor,
        .emissiveStrength = options.emissiveStrength,
        .alphaMode = core::ContractEnums::convert<Client::AlphaMode>(options.alphaMode, "alpha mode"),
        .alphaCutoff = options.alphaCutoff,
        .doubleSided = options.doubleSided,
        .singlePass = options.singlePass,
        .blend = core::ContractEnums::convert<Client::Blend>(options.blend, "blend"),
        .blendEquation =
            {
                .colorOperation = core::ContractEnums::convert<Client::BlendOperation>(equation.colorOperation, "blend operation"),
                .sourceColor = core::ContractEnums::convert<Client::BlendFactor>(equation.sourceColor, "blend factor"),
                .destinationColor = core::ContractEnums::convert<Client::BlendFactor>(equation.destinationColor, "blend factor"),
                .alphaOperation = core::ContractEnums::convert<Client::BlendOperation>(equation.alphaOperation, "blend operation"),
                .sourceAlpha = core::ContractEnums::convert<Client::BlendFactor>(equation.sourceAlpha, "blend factor"),
                .destinationAlpha = core::ContractEnums::convert<Client::BlendFactor>(equation.destinationAlpha, "blend factor"),
            },
        .depthTest = core::ContractEnums::convert<Client::DepthTest>(options.depthTest, "depth test"),
        .depthBias = options.depthBias,
        .depthBiasSlope = options.depthBiasSlope,
        .colorWrite = {.red = options.colorWrite.red, .green = options.colorWrite.green, .blue = options.colorWrite.blue, .alpha = options.colorWrite.alpha},
        .stencil = {.front = {.compare = Client::CompareFunction::Always}, .back = {.compare = Client::CompareFunction::Always}, .readMask = kStencilMask, .writeMask = kStencilMask},
        .renderOrder = options.renderOrder,
        .shells = options.shells,
        .flatShading = options.flatShading,
        .dither = options.dither,
        .reactive = options.reactive,
        .contourWidth = options.contourWidth,
        .contourUnit = core::ContractEnums::convert<Client::ContourUnit>(options.contourUnit, "contour unit"),
        .contourColor = options.contourColor,
        .wireframeWidth = options.wireframeWidth,
        .wireframeColor = options.wireframeColor,
        .wireframeOnly = options.wireframeOnly,
    };
}

void Materials3DService::setOptions(HaylenHandle material, const Materials3DClient::Options& options) {
    Material3D changed = get(material);
    if (!options.shader.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A material keeps the shader it was made with. Leave \"shader\" empty, or make another material with the other shader.");
    }

    Material3D::Options made = changed.getOptions();
    apply(options, made);
    // clang-format off
    core::ContractError::asInvalidResult([&] { changed.setOptions(made); });
    // clang-format on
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

void Materials3DService::setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) {
    Material3D shared = get(material);
    const graphics::Texture value = graphics::ContractTextures::getTexture(*engine, texture);
    try {
        shared.setTexture(name, value);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

HaylenInstance Materials3DService::getInstance(HaylenHandle material) {
    static_cast<void>(get(material));
    return {.type = engine->getTypes().get<Material3D>().getId(), .pointer = materials.find(material)->get()};
}

HaylenHandle Materials3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Material3D>().getId() || !static_cast<const Material3D*>(instance.pointer)->isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no material of 3D. Hand over an object of the registered type \"Material3D\".");
    }

    return add(*static_cast<const Material3D*>(instance.pointer), owner);
}

} // namespace haylen::graphics3d
