#include "3d/graphics/Models3DService.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <varn/dataview/DataView.h>
#include <vector>

#include "3d/graphics/Materials3DService.hpp"
#include "3d/graphics/Meshes3DService.hpp"
#include "3d/graphics/RestingModel3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/gltf/Gltf3DPlugin.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeKeys3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::graphics3d {

void Models3DService::stop() {
    lifetime.end();
    decodes.clear();
    models.clear();
}

const Model3D& Models3DService::get(HaylenHandle model) const {
    const std::shared_ptr<Model3D>* found = models.find(model);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The model {} of 3D was released or its owner ended.", model));
    }

    return **found;
}

HaylenHandle Models3DService::add(const Model3D& model, const core::Lifetime& owner) {
    return models.add(std::make_shared<Model3D>(model), owner);
}

HaylenHandle Models3DService::create(HaylenOwner owner, const Models3DClient::Options& options) {
    std::vector<Model3D::Part> parts;
    parts.reserve(options.nodes.size());
    for (const HaylenGraphics3DModels3DNode& given : options.nodes) {
        const Models3DClient::Node node = Models3DClient::Node::fromC(given);
        Model3D::Part& part = parts.emplace_back();
        part.name = node.name;
        if (node.setsParent) {
            part.parent = node.parent;
        }

        part.transform.position = node.position;
        part.transform.rotation = node.rotation == math::Quat{0.0F, 0.0F, 0.0F, 0.0F} ? math::Quat{} : node.rotation;
        part.transform.scale = node.scale == math::Vec3{} ? math::Vec3{1.0F, 1.0F, 1.0F} : node.scale;
        if (node.mesh != 0) {
            part.mesh = meshes.get(node.mesh);
        }

        for (const HaylenHandle material : node.materials) {
            part.materials.push_back(materials.get(material));
        }
    }

    // clang-format off
    const Model3D model = core::ContractError::asInvalidResult([&] {
        return Model3D::fromParts(options.name.empty() ? "model" : std::string(options.name), std::move(parts));
    });
    // clang-format on
    return add(model, engine->getKernel().getLifetimes().toLifetime(owner));
}

void Models3DService::decode(varn_dataview* encoded, const Models3DClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) {
    const core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    // clang-format off
    decodes.begin(decoded, lifetimes, owner, [&](HaylenHandle waiting) {
        core::PendingCallbacks::require(decoded, "Models3D.decode");
        beginDecode(waiting, encoded, options, lifetimes.toLifetime(owner));
    });
    // clang-format on
}

gltf::GltfLimits3D Models3DService::toLimits(const Models3DClient::Limits& given) {
    const std::array<std::uint64_t, 13> values{given.maxJsonBytes, given.maxJsonDepth, given.maxNodeDepth, given.maxJointSets, given.maxBufferBytes, given.maxValueBytes, given.maxDataUriBytes, given.maxImageBytes, given.maxAudioBytes, given.maxLightProfileBytes, given.maxShaderBytes, given.maxFileBytes, given.maxObjects};
    gltf::GltfLimits3D limits;
    std::size_t place = 0;
    // clang-format off
    limits.visit([&values, &place](const char*, auto& limit) {
        const std::uint64_t value = values[place++];
        if (value != 0) {
            limit = static_cast<std::remove_reference_t<decltype(limit)>>(std::min<std::uint64_t>(value, std::numeric_limits<std::remove_reference_t<decltype(limit)>>::max()));
        }
    });
    // clang-format on
    return limits;
}

// The worker holds only the bytes of the file and the options, so the callback stays with the frame thread.
void Models3DService::beginDecode(HaylenHandle waiting, varn_dataview* encoded, const Models3DClient::DecodeOptions& options, const core::Lifetime& owner) {
    if (encoded == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A decode needs the bytes of a glTF file.");
    }

    graphics::Device& device = engine->getGraphics();
    const ModelData3D::Options settings{.contours = !device.leavesOut(Features3D::kContours), .keepData = options.keepData, .mergeStatic = options.mergeStatic, .soundDecoders = engine->findService<audio::Decoders>(), .jobs = &engine->getJobs(), .limits = toLimits(options.limits)};
    const std::string name = options.name.empty() ? "model.glb" : std::string(options.name);
    // clang-format off
    static_cast<void>(engine->getJobs().run([view = varn::dataview::DataView::share(encoded), name, settings, extensions = engine->getService<gltf::Gltf3DPlugin>().getExtensions().getSet(), capabilities = device.getGpu().getCapabilities(), &images = engine->getService<graphics::ImageDecoders>()] {
        const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(view.data()), view.size());
        const gltf::GltfDocument3D document = gltf::GltfReader3D::read(bytes, name, settings.limits, extensions);
        return std::shared_ptr<const ModelData3D>(std::make_shared<ModelData3D>(ModelData3D::fromGltf(document, capabilities, images, settings)));
    }, [this, waiting, owner, alive = lifetime.getLifetime()](const core::Result<std::shared_ptr<const ModelData3D>>& data) {
        if (!alive.isEnded()) {
            finish(waiting, owner, data);
        }
    }, {.owner = owner}));
    // clang-format on
}

void Models3DService::finish(HaylenHandle callback, const core::Lifetime& owner, const core::Result<std::shared_ptr<const ModelData3D>>& data) {
    if (!decodes.isWaiting(callback)) {
        return;
    }

    std::string failure;
    Models3DClient::Decoded result{.outcome = Models3DClient::Outcome::Failed};
    if (data.isOk()) {
        try {
            result.model = add(plugin.createModel(engine->getGraphics(), *data.getValue()), owner);
            result.outcome = Models3DClient::Outcome::Completed;
        } catch (const std::exception& refusal) {
            failure = refusal.what();
        }
    } else {
        failure = data.getFailure().message;
    }

    result.message = failure;
    decodes.answer(callback, result);
}

Models3DClient::Description Models3DService::describe(HaylenHandle model) {
    const Model3D& described = get(model);
    return {
        .meshes = static_cast<std::uint32_t>(described.getMeshes().size()),
        .materials = static_cast<std::uint32_t>(described.getMaterials().size()),
        .textures = static_cast<std::uint32_t>(described.getTextures().size()),
        .nodes = static_cast<std::uint32_t>(described.getNodes().size()),
        .clips = static_cast<std::uint32_t>(described.getClips().size()),
        .skinned = described.getSkeleton() != nullptr,
        .bounds = RestingModel3D::getBounds(described),
    };
}

HaylenHandle Models3DService::getMesh(HaylenHandle model, std::uint32_t mesh, HaylenOwner owner) {
    const std::span<const Mesh3D> held = get(model).getMeshes();
    if (mesh >= held.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The model holds {} meshes, so it has none at the place {}, which counts from 0.", held.size(), mesh));
    }

    if (!held[mesh].isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The mesh at the place {} of the model has no triangles, such as a cloud of splats.", mesh));
    }

    return meshes.add(held[mesh], owner);
}

HaylenHandle Models3DService::getMaterial(HaylenHandle model, std::uint32_t material, HaylenOwner owner) {
    const std::span<const Material3D> held = get(model).getMaterials();
    if (material >= held.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The model holds {} materials, so it has none at the place {}, which counts from 0.", held.size(), material));
    }

    return materials.add(held[material], owner);
}

std::uint32_t Models3DService::findMaterial(HaylenHandle model, std::string_view name) {
    const std::optional<std::size_t> found = get(model).findMaterial(name);
    if (!found) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The model has no material named \"{}\".", name));
    }

    return static_cast<std::uint32_t>(*found);
}

std::uint64_t Models3DService::instantiate(HaylenHandle model, std::uint64_t tree, std::uint64_t parent) {
    const Model3D& placed = get(model);
    const std::shared_ptr<nodes3d::NodeTree3D> found = nodes3d::NodeKeys3D::requireTree(*engine, tree);
    const nodes3d::Node3D under = nodes3d::Node3D::from(nodes::NodeKeys::requireOrRoot(*found, parent));
    try {
        return plugin.instantiate(placed, *found, under, {}).getKey();
    } catch (const std::logic_error& refusal) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, refusal.what());
    }
}

HaylenInstance Models3DService::getInstance(HaylenHandle model) {
    static_cast<void>(get(model));
    return {.type = engine->getTypes().get<Model3D>().getId(), .pointer = models.find(model)->get()};
}

HaylenHandle Models3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Model3D>().getId() || !static_cast<const Model3D*>(instance.pointer)->isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no model of 3D. Hand over an object of the registered type \"Model3D\".");
    }

    return add(*static_cast<const Model3D*>(instance.pointer), engine->getKernel().getLifetimes().toLifetime(owner));
}

void Models3DService::release(HaylenHandle model) {
    models.remove(model, std::format("The model {} of 3D", model));
}

} // namespace haylen::graphics3d
