#include "3d/graphics/Cameras3DService.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/DeviceCalls.hpp"

namespace haylen::graphics3d {

void Cameras3DService::stop() {
    cameras.clear();
    defaults = {};
}

Camera3D& Cameras3DService::get(HaylenHandle camera) const {
    const std::shared_ptr<Camera3D>* found = cameras.find(camera);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The camera {} of 3D was released or its owner ended.", camera));
    }

    return **found;
}

HaylenHandle Cameras3DService::add(const Camera3D& camera, HaylenOwner owner) {
    return cameras.add(std::make_shared<Camera3D>(camera), engine->getKernel().getLifetimes().toLifetime(owner));
}

Cameras3DClient::Options Cameras3DService::getDefaults() {
    defaults = plugin.makeCamera();
    defaultEffects.clear();
    for (const Camera3D::PostEffect& effect : defaults.post.effects) {
        defaultEffects.push_back(core::ContractValues::toC(std::string_view(effect.name)));
    }

    // The projections of a lens that is off its middle and of a screen are options of the type alone.
    const bool orthographic = defaults.projection == Camera3D::Projection::Orthographic;
    return {
        .position = defaults.position,
        .rotation = defaults.rotation,
        .projection = orthographic ? Cameras3DClient::Projection::Orthographic : Cameras3DClient::Projection::Perspective,
        .fieldOfView = defaults.fieldOfView,
        .fovAxis = core::ContractEnums::convert<Cameras3DClient::FovAxis>(defaults.fovAxis, "axis of the field of view"),
        .orthographicSize = defaults.orthographicSize,
        .nearPlane = defaults.nearPlane,
        .farPlane = defaults.farPlane,
        .exposure = defaults.exposure,
        .viewport = defaults.viewport,
        .layers = defaults.layers,
        .clear = core::ContractEnums::convert<Cameras3DClient::Clear>(defaults.clear, "clear of a camera"),
        .clearColor = defaults.clearColor,
        .antialiasing = defaults.antialiasing,
        .effects = defaultEffects,
        .toneMapping = defaults.post.toneMapping,
    };
}

HaylenHandle Cameras3DService::create(HaylenOwner owner, const Cameras3DClient::Options& options) {
    Camera3D made = plugin.makeCamera();
    apply(options, made);
    return add(made, owner);
}

void Cameras3DService::setOptions(HaylenHandle camera, const Cameras3DClient::Options& options) {
    Camera3D& changed = get(camera);
    Camera3D made = changed;
    apply(options, made);
    changed = std::move(made);
}

void Cameras3DService::apply(const Cameras3DClient::Options& options, Camera3D& camera) const {
    place(camera, options.position, options.rotation);
    camera.projection = core::ContractEnums::convert<Camera3D::Projection>(options.projection, "projection of a camera");
    camera.fieldOfView = options.fieldOfView;
    camera.fovAxis = core::ContractEnums::convert<Camera3D::FovAxis>(options.fovAxis, "axis of the field of view");
    camera.orthographicSize = options.orthographicSize;
    camera.nearPlane = options.nearPlane;
    camera.farPlane = options.farPlane;
    camera.exposure = options.exposure;
    camera.viewport = options.viewport;
    camera.layers = options.layers;
    camera.clear = core::ContractEnums::convert<Camera3D::Clear>(options.clear, "clear of a camera");
    camera.clearColor = options.clearColor;
    camera.background.image = options.backgroundImage == 0 ? graphics::Texture() : graphics::ContractTextures::getTexture(*engine, options.backgroundImage);
    camera.antialiasing = options.antialiasing;
    camera.post.toneMapping = options.toneMapping;

    // An effect that the camera names already keeps its settings.
    std::vector<Camera3D::PostEffect> effects;
    for (const HaylenString& given : options.effects) {
        const std::string_view name = core::ContractValues::fromC(given);
        const auto held = std::ranges::find(camera.post.effects, name, &Camera3D::PostEffect::name);
        effects.push_back(held == camera.post.effects.end() ? Camera3D::PostEffect{.name = std::string(name)} : *held);
    }

    camera.post.effects = std::move(effects);
    // clang-format off
    graphics::DeviceCalls::run([&camera] {
        Camera3D::checkFieldOfView(camera.fieldOfView);
        Camera3D::checkOrthographicSize(camera.orthographicSize);
        Camera3D::checkExposure(camera.exposure);
        camera.background.check();
    });
    // clang-format on
}

// A rotation of zeros is the one of a struct of zeros, which turns nothing.
void Cameras3DService::place(Camera3D& camera, math::Vec3 position, math::Quat rotation) {
    const float length = rotation.getLength();
    if (!position.isFinite() || !std::isfinite(length)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The position and the rotation of a camera must hold finite numbers.");
    }

    camera.position = position;
    camera.rotation = length == 0.0F ? math::Quat::identity() : rotation.getNormalized();
}

void Cameras3DService::setPose(HaylenHandle camera, math::Vec3 position, math::Quat rotation) {
    place(get(camera), position, rotation);
}

void Cameras3DService::cut(HaylenHandle camera) {
    get(camera).cut();
}

HaylenInstance Cameras3DService::getInstance(HaylenHandle camera) {
    return {.type = engine->getTypes().get<Camera3D>().getId(), .pointer = &get(camera)};
}

HaylenHandle Cameras3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Camera3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no camera of 3D. Hand over an object of the registered type \"Camera3D\".");
    }

    return add(*static_cast<const Camera3D*>(instance.pointer), owner);
}

void Cameras3DService::release(HaylenHandle camera) {
    cameras.remove(camera, std::format("The camera {} of 3D", camera));
}

} // namespace haylen::graphics3d
