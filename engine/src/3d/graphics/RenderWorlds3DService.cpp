#include "3d/graphics/RenderWorlds3DService.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "3d/graphics/LightProfiles3DService.hpp"
#include "3d/graphics/LoadingHold3D.hpp"
#include "3d/graphics/Materials3DService.hpp"
#include "3d/graphics/Meshes3DService.hpp"
#include "3d/graphics/ModelInstancer3D.hpp"
#include "3d/graphics/Models3DService.hpp"
#include "3d/graphics/RestingModel3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/nodes/NodeKeys3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::graphics3d {

void RenderWorlds3DService::stop() {
    instances.clear();
    lights.clear();
    holds.clear();
    worlds.clear();
}

std::shared_ptr<RenderWorld3D> RenderWorlds3DService::get(HaylenHandle world) const {
    const Held* found = worlds.find(world);
    std::shared_ptr<RenderWorld3D> held = found == nullptr ? nullptr : found->world.lock();
    if (!held) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The render world {} was released, its owner ended or its tree is gone.", world));
    }

    return held;
}

std::optional<RenderWorlds3DService::Shown> RenderWorlds3DService::findInstance(const RenderWorld3D& world, MeshInstance3D instance) const {
    std::optional<Shown> found;
    // clang-format off
    instances.forEach([&](HaylenHandle handle, const std::shared_ptr<Placed>& placed) {
        const auto part = std::ranges::find(placed->parts, instance, &Part::instance);
        if (part != placed->parts.end() && placed->world.lock().get() == &world) {
            found = Shown{.instance = handle, .local = placed->model ? part->local : math::Mat4::identity()};
        }
    });
    // clang-format on
    return found;
}

HaylenHandle RenderWorlds3DService::create(HaylenOwner owner, const RenderWorlds3DClient::WorldOptions& options) {
    auto made = std::make_shared<RenderWorld3D>();
    // clang-format off
    core::ContractError::asInvalidResult([&] { made->setOrigin(options.origin); });
    // clang-format on
    return worlds.add({.kept = made, .world = made}, engine->getKernel().getLifetimes().toLifetime(owner));
}

HaylenHandle RenderWorlds3DService::getOfTree(std::uint64_t tree, HaylenOwner owner) {
    const std::shared_ptr<nodes3d::NodeTree3D> wanted = nodes3d::NodeKeys3D::requireTree(*engine, tree);
    std::shared_ptr<RenderWorld3D> found;
    // clang-format off
    nodes::NodeKeys::requirePlugin(*engine).forEachWorld([&](nodes::World& world) {
        if (world.findTree(nodes::Dimension::ThreeD) == wanted) {
            found = plugin.getRenderWorld(world);
        }
    });
    // clang-format on
    return worlds.add({.kept = {}, .world = found}, engine->getKernel().getLifetimes().toLifetime(owner));
}

RenderWorlds3DClient::Options RenderWorlds3DService::getDefaults() noexcept {
    const RenderWorld3D::InstanceOptions options;
    const RenderWorld3D::Outline outline;
    return {
        .tint = options.tint,
        .customData = options.customData,
        .lightMapPlace = options.lightMapPlace,
        .layers = options.layers,
        .stencil = options.stencil,
        .castsShadows = options.castsShadows,
        .receivesShadows = options.receivesShadows,
        .shadowOnly = options.shadowOnly,
        .visible = options.visible,
        .minDistance = options.minDistance,
        .maxDistance = options.maxDistance,
        .lodBias = options.lodBias,
        .culled = options.culled,
        .outline = {.color = outline.color, .width = outline.width, .hiddenOpacity = outline.hiddenOpacity, .hiddenColor = outline.color, .glow = outline.glow, .pulse = outline.pulse},
        .dualQuaternions = options.dualQuaternions,
    };
}

RenderWorlds3DClient::Light RenderWorlds3DService::getDefaultLight() noexcept {
    const lighting3d::Light3D light;
    return {
        .type = RenderWorlds3DClient::LightType::Directional,
        .color = light.color,
        .groundColor = light.groundColor,
        .temperature = light.temperature,
        .intensity = light.intensity,
        .intensityUnit = RenderWorlds3DClient::IntensityUnit::Standard,
        .specular = light.specular,
        .fogIntensity = light.fogIntensity,
        .layers = light.layers,
        .position = light.position,
        .direction = light.direction,
        .range = light.range,
        .maxDistance = light.maxDistance,
        .fadeDistance = light.fadeDistance,
        .innerConeAngle = light.innerConeAngle,
        .outerConeAngle = light.outerConeAngle,
        .size = light.size,
        .widthAxis = light.widthAxis,
        .castsShadows = light.castsShadows,
        .shadowMethod = RenderWorlds3DClient::ShadowMethod::Map,
        .shadowPlaneNormal = light.shadowPlane.normal,
        .shadowPlaneDistance = light.shadowPlane.distance,
        .shadowCascadeSplit = light.shadowCascadeSplit,
        .shadowCascadeBlend = light.shadowCascadeBlend,
        .shadowDistanceFade = light.shadowDistanceFade,
        .shadowBias = light.shadowBias,
        .shadowNormalBias = light.shadowNormalBias,
        .shadowFilter = RenderWorlds3DClient::ShadowFilter::Automatic,
        .sourceRadius = light.sourceRadius,
        .sourceAngle = light.sourceAngle,
        .skyBody = RenderWorlds3DClient::SkyBody::Auto,
        .shadowBlur = light.shadowBlur,
        .shadowLeakReduction = light.shadowLeakReduction,
        .shadowIntensity = light.shadowIntensity,
        .shadowMask = RenderWorlds3DClient::ShadowMask::None,
        .contactShadows = light.contactShadows,
        .lensFlare = light.lensFlare,
        .lightShafts = light.lightShafts,
        .visible = light.visible,
    };
}

RenderWorlds3DService::Placed& RenderWorlds3DService::find(HaylenHandle instance) const {
    const std::shared_ptr<Placed>* found = instances.find(instance);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The instance {} of a render world was removed or its owner ended.", instance));
    }

    return **found;
}

std::shared_ptr<RenderWorld3D> RenderWorlds3DService::requireWorld(const Placed& placed) {
    std::shared_ptr<RenderWorld3D> world = placed.world.lock();
    // clang-format off
    const bool shown = world && std::ranges::all_of(placed.parts, [&world](const Part& part) { return world->contains(part.instance); });
    // clang-format on
    if (!shown) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The instance is gone, since its render world ended or a script removed it.");
    }

    return world;
}

MeshInstance3D RenderWorlds3DService::requireMesh(const Placed& placed) {
    if (placed.model) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The instance shows a model, and only an instance of a mesh changes its mesh, its joints, its morph weights and its copies. Place the model as nodes with \"Models3D.instantiate\".");
    }

    return placed.parts.front().instance;
}

HaylenHandle RenderWorlds3DService::keep(Placed placed, const core::Lifetime& owner) {
    return instances.add(std::make_shared<Placed>(std::move(placed)), owner);
}

void RenderWorlds3DService::leave(const Placed& placed) {
    const std::shared_ptr<RenderWorld3D> world = placed.world.lock();
    if (!world) {
        return;
    }

    for (const Part& part : placed.parts) {
        if (world->contains(part.instance)) {
            world->remove(part.instance);
        }
    }
}

void RenderWorlds3DService::leaveLight(const PlacedLight& placed) {
    const std::shared_ptr<RenderWorld3D> world = placed.world.lock();
    if (world && world->containsLight(placed.light)) {
        world->removeLight(placed.light);
    }
}

void RenderWorlds3DService::leaveHold(const PlacedHold& placed) {
    if (const std::shared_ptr<RenderWorld3D> world = placed.world.lock()) {
        world->removePart(*placed.part);
    }
}

HaylenHandle RenderWorlds3DService::addMesh(HaylenHandle world, HaylenHandle mesh, const math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) {
    const std::shared_ptr<RenderWorld3D> shown = get(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    RenderWorld3D::InstanceOptions made = readOptions(options);
    made.mesh = meshes.get(mesh);
    made.transform = transform;
    // clang-format off
    const MeshInstance3D instance = core::ContractError::asInvalidResult([&] { return shown->add(made); });
    // clang-format on
    return keep({.world = shown, .parts = {{.instance = instance}}, .scale = RenderWorld3D::measureScale(transform)}, lifetime);
}

HaylenHandle RenderWorlds3DService::addModel(HaylenHandle world, HaylenHandle model, const math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) {
    const std::shared_ptr<RenderWorld3D> shown = get(world);
    const Model3D& source = models.get(model);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    RenderWorld3D::InstanceOptions made = readOptions(options);
    made.transform = transform;
    Placed placed{.world = shown, .scale = RenderWorld3D::measureScale(transform), .model = true};

    // A part that the world refuses takes the parts before it away, so the world stays as it was.
    try {
        // clang-format off
        core::ContractError::asInvalidResult([&] {
            RenderWorld3D::checkTransform(transform);
            for (const RestingModel3D::Placement& placement : RestingModel3D::getPlacements(source)) {
                addPart(*shown, source, placement.node, placement.transform, made, placed);
            }
        });
        // clang-format on
    } catch (...) {
        leave(placed);
        throw;
    }

    return keep(std::move(placed), lifetime);
}

void RenderWorlds3DService::addPart(RenderWorld3D& world, const Model3D& model, std::size_t node, const math::Mat4& local, const RenderWorld3D::InstanceOptions& options, Placed& placed) const {
    const ModelData3D::Node& source = model.getNodes()[node];
    const std::size_t mesh = *source.mesh;
    RenderWorld3D::InstanceOptions made = options;
    made.transform = options.transform * local;

    // A cloud of splats colors itself and covers no surface that an outline follows.
    if (!model.getMeshes()[mesh].isValid()) {
        const Splats3D& splats = *model.getSplats(mesh);
        made.mesh = splats.getMesh();
        made.materials = {splats.getMaterial()};
        made.outline.reset();
        placed.parts.push_back({.instance = world.add(made), .local = local});
        world.setSplats(placed.parts.back().instance, splats);
        return;
    }

    const std::span<const Material3D> slots = model.getMeshMaterials(mesh);
    const std::vector<Material3D> fileMaterials(slots.begin(), slots.end());
    if (made.materials.empty()) {
        made.materials = fileMaterials;
    }

    made.mesh = model.getMeshes()[mesh];
    made.lightMapPlace = ModelInstancer3D::getLightMapPlace(source);
    const MeshInstance3D instance = world.add(made);
    placed.parts.push_back({.instance = instance, .local = local, .fileMaterials = fileMaterials});
    if (source.skin) {
        world.setPose(instance, *model.getSkins()[*source.skin], animation3d::Pose3D(model.getSkeleton()));
    }

    const std::span<const float> weights = source.weights.empty() ? model.getMeshWeights(mesh) : std::span<const float>(source.weights);
    if (!weights.empty()) {
        world.setMorphWeights(instance, weights);
    }

    if (const std::optional<Copies3D> copies = ModelInstancer3D::getCopies(source)) {
        world.setBatch(instance, *copies);
    }
}

RenderWorld3D::InstanceOptions RenderWorlds3DService::readOptions(const RenderWorlds3DClient::Options& options) const {
    if (options.stencil > 255) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The stencil {} of an instance must be a number from 0 to 255.", options.stencil));
    }

    if (options.attributes.size() % 4 != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The attributes of an instance take four numbers for each vector, while {} numbers were given.", options.attributes.size()));
    }

    RenderWorld3D::InstanceOptions made{
        .tint = options.tint,
        .customData = options.customData,
        .lightMapPlace = options.lightMapPlace,
        .layers = options.layers,
        .stencil = static_cast<std::uint8_t>(options.stencil),
        .castsShadows = options.castsShadows,
        .receivesShadows = options.receivesShadows,
        .shadowOnly = options.shadowOnly,
        .visible = options.visible,
        .minDistance = options.minDistance,
        .maxDistance = options.maxDistance,
        .lodBias = options.lodBias,
        .culled = options.culled,
        .dualQuaternions = options.dualQuaternions,
    };
    for (const HaylenHandle material : options.materials) {
        made.materials.push_back(materials.get(material));
    }

    for (std::size_t index = 0; index < options.attributes.size(); index += 4) {
        made.attributes.push_back({options.attributes[index], options.attributes[index + 1], options.attributes[index + 2], options.attributes[index + 3]});
    }

    if (options.setsSortPoint) {
        made.sortPoint = options.sortPoint;
    }

    if (options.outline.enabled) {
        made.outline = RenderWorld3D::Outline{.color = options.outline.color, .width = options.outline.width, .hiddenOpacity = options.outline.hiddenOpacity, .glow = options.outline.glow, .pulse = options.outline.pulse};
        if (options.outline.setsHiddenColor) {
            made.outline->hiddenColor = options.outline.hiddenColor;
        }
    }

    return made;
}

void RenderWorlds3DService::setOptions(HaylenHandle instance, const RenderWorlds3DClient::Options& options) {
    const Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    RenderWorld3D::InstanceOptions made = readOptions(options);

    // Every part is checked before one changes, so a refused call changes nothing.
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        const std::vector<Material3D> given = made.materials;
        for (const Part& part : placed.parts) {
            made.mesh = world->getMesh(part.instance);
            made.transform = world->getTransform(part.instance);
            made.materials = given.empty() && placed.model ? world->getMaterials(part.instance) : given;
            RenderWorld3D::checkOptions(made);
        }

        for (const Part& part : placed.parts) {
            made.materials = given.empty() ? part.fileMaterials : given;
            applyOptions(*world, part, made, placed.model);
        }
    });
    // clang-format on
}

// The bend by dual quaternions goes first, since the palette of an instance may refuse it, and a cloud of splats keeps its material, its missing shadow and its missing outline.
void RenderWorlds3DService::applyOptions(RenderWorld3D& world, const Part& part, const RenderWorld3D::InstanceOptions& options, bool model) {
    const MeshInstance3D instance = part.instance;
    world.setDualQuaternions(instance, options.dualQuaternions);
    if (!world.getSplats(instance)) {
        world.setMaterials(instance, options.materials);
        world.setCastsShadows(instance, options.castsShadows);
        world.setOutline(instance, options.outline);
    }

    if (!model) {
        world.setLightMapPlace(instance, options.lightMapPlace);
    }

    world.setTint(instance, options.tint);
    world.setCustomData(instance, options.customData);
    world.setAttributes(instance, options.attributes);
    world.setLayers(instance, options.layers);
    world.setStencil(instance, options.stencil);
    world.setReceivesShadows(instance, options.receivesShadows);
    world.setShadowOnly(instance, options.shadowOnly);
    world.setVisible(instance, options.visible);
    world.setDrawDistance(instance, options.minDistance, options.maxDistance);
    world.setLodBias(instance, options.lodBias);
    world.setSortPoint(instance, options.sortPoint);
    world.setCulled(instance, options.culled);
}

math::Mat4 RenderWorlds3DService::place(const Placed& placed, const Part& part, const math::Mat4& transform) {
    return placed.model ? transform * part.local : transform;
}

void RenderWorlds3DService::checkPlace(const Placed& placed, const math::Mat4& transform) {
    RenderWorld3D::checkTransform(transform);
    if (placed.model) {
        for (const Part& part : placed.parts) {
            RenderWorld3D::checkTransform(place(placed, part, transform));
        }
    }
}

void RenderWorlds3DService::move(RenderWorld3D& world, const Placed& placed, const math::Mat4& transform) {
    for (const Part& part : placed.parts) {
        world.setTransform(part.instance, place(placed, part, transform));
    }
}

std::span<const float> RenderWorlds3DService::readFloats(varn_dataview* values, std::size_t instances, std::size_t each) {
    const std::span<const float> floats = core::ContractViews::getFloats(values, "The places of the instances");
    if (floats.size() != instances * each) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("Placing instances needs {} floats for each one, {} floats against {} instances.", each, floats.size(), instances));
    }

    return floats;
}

void RenderWorlds3DService::setTransforms(std::span<const HaylenHandle> handles, varn_dataview* values) {
    constexpr std::size_t kMatrixFloats = 16;
    if (handles.empty()) {
        return;
    }

    const std::span<const float> floats = readFloats(values, handles.size(), kMatrixFloats);
    math::Mat4 matrix;
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        for (std::size_t index = 0; index < handles.size(); ++index) {
            const Placed& placed = find(handles[index]);
            static_cast<void>(requireWorld(placed));
            std::ranges::copy(floats.subspan(index * kMatrixFloats, kMatrixFloats), matrix.values.begin());
            checkPlace(placed, matrix);
        }
    });
    // clang-format on

    for (std::size_t index = 0; index < handles.size(); ++index) {
        Placed& placed = find(handles[index]);
        std::ranges::copy(floats.subspan(index * kMatrixFloats, kMatrixFloats), matrix.values.begin());
        placed.scale = RenderWorld3D::measureScale(matrix);
        move(*requireWorld(placed), placed, matrix);
    }
}

void RenderWorlds3DService::writeTransforms(std::span<const HaylenHandle> handles, varn_dataview* values) {
    constexpr std::size_t kFloats = RenderWorld3D::kTransformFloats;
    if (handles.empty()) {
        return;
    }

    const std::span<const float> floats = readFloats(values, handles.size(), kFloats);
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        for (std::size_t index = 0; index < handles.size(); ++index) {
            const Placed& placed = find(handles[index]);
            static_cast<void>(requireWorld(placed));
            if (placed.scale.sheared) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "An instance was placed by a matrix with a shear, which a position and a rotation cannot keep, so place it by its matrix instead.");
            }

            const std::span<const float> source = floats.subspan(index * kFloats, kFloats);
            RenderWorld3D::checkPlacement(source);
            checkPlace(placed, RenderWorld3D::composeTransform(source, placed.scale.axes));
        }
    });
    // clang-format on

    for (std::size_t index = 0; index < handles.size(); ++index) {
        const Placed& placed = find(handles[index]);
        move(*requireWorld(placed), placed, RenderWorld3D::composeTransform(floats.subspan(index * kFloats, kFloats), placed.scale.axes));
    }
}

void RenderWorlds3DService::teleport(HaylenHandle instance, const math::Mat4& transform) {
    Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    // clang-format off
    core::ContractError::asInvalidResult([&] { checkPlace(placed, transform); });
    // clang-format on
    placed.scale = RenderWorld3D::measureScale(transform);
    for (const Part& part : placed.parts) {
        world->teleport(part.instance, place(placed, part, transform));
    }
}

void RenderWorlds3DService::setVisible(const Placed& placed, bool visible) {
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    for (const Part& part : placed.parts) {
        world->setVisible(part.instance, visible);
    }
}

void RenderWorlds3DService::show(HaylenHandle instance) {
    setVisible(find(instance), true);
}

void RenderWorlds3DService::hide(HaylenHandle instance) {
    setVisible(find(instance), false);
}

void RenderWorlds3DService::setMesh(HaylenHandle instance, HaylenHandle mesh) {
    const Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    const MeshInstance3D changed = requireMesh(placed);
    // clang-format off
    core::ContractError::asInvalidResult([&] { world->setMesh(changed, meshes.get(mesh)); });
    // clang-format on
}

void RenderWorlds3DService::setPalette(HaylenHandle instance, varn_dataview* rows) {
    const Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    const MeshInstance3D bent = requireMesh(placed);
    const std::span<const float> floats = core::ContractViews::getFloats(rows, "The palette of an instance");
    // clang-format off
    core::ContractError::asInvalidResult([&] { world->setPalette(bent, floats); });
    // clang-format on
}

void RenderWorlds3DService::setMorphWeights(HaylenHandle instance, std::span<const float> weights) {
    const Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    const MeshInstance3D blended = requireMesh(placed);
    // clang-format off
    core::ContractError::asInvalidResult([&] { world->setMorphWeights(blended, weights); });
    // clang-format on
}

void RenderWorlds3DService::setCopies(HaylenHandle instance, varn_dataview* matrices, const RenderWorlds3DClient::Copies& copies) {
    const Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    const MeshInstance3D copied = requireMesh(placed);
    const std::span<const float> places = core::ContractViews::getFloats(matrices, "The matrices of the copies of an instance");
    // clang-format off
    const auto read = [](varn_dataview* values) {
        return values == nullptr ? std::span<const float>() : std::span<const float>(core::ContractViews::getFloats(values, "The values of the copies of an instance"));
    };
    core::ContractError::asInvalidResult([&] {
        const Copies3D::Floats floats{.tints = read(copies.tints), .customData = read(copies.customData), .attributes = read(copies.attributes), .lightMapPlaces = read(copies.lightMapPlaces), .visible = read(copies.visible)};
        world->setBatch(copied, places, floats);
    });
    // clang-format on
}

void RenderWorlds3DService::clearCopies(HaylenHandle instance) {
    const Placed& placed = find(instance);
    const std::shared_ptr<RenderWorld3D> world = requireWorld(placed);
    world->clearBatch(requireMesh(placed));
}

void RenderWorlds3DService::remove(HaylenHandle instance) {
    instances.remove(instance, std::format("The instance {} of a render world", instance));
}

lighting3d::Light3D RenderWorlds3DService::readLight(const RenderWorlds3DClient::Light& light) const {
    using Light3D = lighting3d::Light3D;
    Light3D made{
        .type = core::ContractEnums::convert<Light3D::Type>(light.type, "type of a light"),
        .color = light.color,
        .groundColor = light.groundColor,
        .temperature = light.temperature,
        .intensity = light.intensity,
        .intensityUnit = core::ContractEnums::convert<Light3D::IntensityUnit>(light.intensityUnit, "unit of the intensity of a light"),
        .specular = light.specular,
        .fogIntensity = light.fogIntensity,
        .layers = light.layers,
        .position = light.position,
        .direction = light.direction,
        .range = light.range,
        .maxDistance = light.maxDistance,
        .fadeDistance = light.fadeDistance,
        .innerConeAngle = light.innerConeAngle,
        .outerConeAngle = light.outerConeAngle,
        .castsShadows = light.castsShadows,
        .shadowMethod = core::ContractEnums::convert<Light3D::ShadowMethod>(light.shadowMethod, "shadow method of a light"),
        .shadowCascadeSplit = light.shadowCascadeSplit,
        .shadowCascadeBlend = light.shadowCascadeBlend,
        .shadowDistanceFade = light.shadowDistanceFade,
        .shadowBias = light.shadowBias,
        .shadowNormalBias = light.shadowNormalBias,
        .sourceRadius = light.sourceRadius,
        .sourceAngle = light.sourceAngle,
        .skyBody = core::ContractEnums::convert<Light3D::SkyBody>(light.skyBody, "body of a light in the sky"),
        .shadowBlur = light.shadowBlur,
        .shadowLeakReduction = light.shadowLeakReduction,
        .shadowIntensity = light.shadowIntensity,
        .shadowMask = core::ContractEnums::convert<Light3D::ShadowMask>(light.shadowMask, "shadow mask of a light"),
        .contactShadows = light.contactShadows,
        .lensFlare = light.lensFlare,
        .lightShafts = light.lightShafts,
        .size = light.size,
        .widthAxis = light.widthAxis,
        .visible = light.visible,
    };

    if (light.profile != 0) {
        made.profile = profiles.get(light.profile);
    }

    // The options that the quality of the renderer gives are 0, or the automatic filter.
    if (light.shadowFilter != RenderWorlds3DClient::ShadowFilter::Automatic) {
        made.shadowFilter = core::ContractEnums::convert<Light3D::ShadowFilter>(light.shadowFilter, "shadow filter of a light");
    }

    if (light.shadowMapSize != 0) {
        made.shadowMapSize = graphics::DeviceCalls::toInt(light.shadowMapSize);
    }

    if (light.shadowCascades != 0) {
        made.shadowCascades = graphics::DeviceCalls::toInt(light.shadowCascades);
    }

    if (light.shadowDistance != 0.0F) {
        made.shadowDistance = light.shadowDistance;
    }

    if (made.shadowMethod == Light3D::ShadowMethod::Planar) {
        made.shadowPlane = math::Plane3D::fromNormal(light.shadowPlaneNormal, light.shadowPlaneDistance);
    }

    if (light.cookie != 0) {
        made.cookie = graphics::ContractTextures::getTexture(*engine, light.cookie);
    }

    return made;
}

HaylenHandle RenderWorlds3DService::addLight(HaylenHandle world, const RenderWorlds3DClient::Light& light, HaylenOwner owner) {
    const std::shared_ptr<RenderWorld3D> lit = get(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    // clang-format off
    const LightInstance3D added = core::ContractError::asInvalidResult([&] { return lit->addLight(readLight(light)); });
    // clang-format on
    return lights.add({.world = lit, .light = added}, lifetime);
}

void RenderWorlds3DService::setLight(HaylenHandle light, const RenderWorlds3DClient::Light& value) {
    const PlacedLight* found = lights.find(light);
    const std::shared_ptr<RenderWorld3D> world = found == nullptr ? nullptr : found->world.lock();
    if (!world || !world->containsLight(found->light)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The light {} of a render world was removed, its owner ended or its world is gone.", light));
    }

    // clang-format off
    core::ContractError::asInvalidResult([&] { world->setLight(found->light, readLight(value)); });
    // clang-format on
}

void RenderWorlds3DService::removeLight(HaylenHandle light) {
    lights.remove(light, std::format("The light {} of a render world", light));
}

HaylenHandle RenderWorlds3DService::holdLoading(HaylenHandle world, HaylenOwner owner) {
    const std::shared_ptr<RenderWorld3D> held = get(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const auto part = std::make_shared<LoadingHold3D>();
    held->addPart(part);
    return holds.add({.world = held, .part = part}, lifetime);
}

void RenderWorlds3DService::releaseLoading(HaylenHandle hold) {
    holds.remove(hold, std::format("The hold {} of a render world", hold));
}

RenderWorlds3DClient::LightSample RenderWorlds3DService::sampleLightProbes(HaylenHandle world, math::Vec3 point, math::Vec3 normal, std::uint32_t layers, varn_dataview* harmonics) {
    if (!normal.isFinite() || normal == math::Vec3{}) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The normal of a surface must hold finite numbers and be longer than 0.");
    }

    const std::shared_ptr<RenderWorld3D> read = get(world);
    const RenderWorld3D::LightProbeSample sample = core::ContractError::asInvalidResult([&] { return read->sampleLightProbes(point, layers); });
    if (harmonics != nullptr) {
        const std::span<float> numbers = core::ContractViews::getFloats(harmonics, "The light of the probes");
        core::ContractError::asInvalidResult([&] { lighting3d::LightHarmonics3D::write(std::span(&sample.light, 1), numbers); });
    }

    return {.illuminance = sample.light.getIlluminance(normal.getNormalized()), .share = sample.share, .complete = sample.complete};
}

HaylenInstance RenderWorlds3DService::getInstance(HaylenHandle world) {
    return {.type = engine->getTypes().get<RenderWorld3D>().getId(), .pointer = get(world).get()};
}

HaylenHandle RenderWorlds3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<RenderWorld3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no render world. Hand over an object of the registered type \"RenderWorld3D\".");
    }

    const std::shared_ptr<RenderWorld3D> world = static_cast<RenderWorld3D*>(instance.pointer)->shared_from_this();
    return worlds.add({.kept = world, .world = world}, engine->getKernel().getLifetimes().toLifetime(owner));
}

void RenderWorlds3DService::release(HaylenHandle world) {
    worlds.remove(world, std::format("The render world {}", world));
}

} // namespace haylen::graphics3d
