#include "3d/graphics/XrRuntimeModels3D.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

XrRuntimeModels3D::XrRuntimeModels3D(graphics::Device& graphics, core::JobSystem& pool, const graphics::ImageDecoders& decoders, const Shaders3D& shaders, std::shared_ptr<RenderWorld3D> target) : device(graphics), jobs(pool), imageDecoders(decoders), packages(shaders), world(std::move(target)) {}

XrRuntimeModels3D::~XrRuntimeModels3D() {
    lifetime.end();
    clear();
}

void XrRuntimeModels3D::update(xr::Session& session, const Camera3D& camera, bool shown, std::uint32_t instanceLayers) {
    layers = instanceLayers;
    session.requestModels(gltf::GltfReader3D::kSupportedExtensions);
    for (Entry& entry : entries) {
        entry.seen = false;
    }

    for (const xr::Session::Model& model : session.getModels()) {
        Entry* entry = find(model.state.id);
        if (entry == nullptr) {
            start(session, model);
            entry = &entries.back();
        }

        entry->seen = true;
        if (entry->load == Load::Loaded) {
            place(*entry, model, camera, shown);
        }
    }

    for (Entry& entry : entries) {
        if (!entry.seen) {
            removeInstances(entry);
        }
    }

    std::erase_if(entries, [](const Entry& entry) { return !entry.seen; });
}

bool XrRuntimeModels3D::hasModel(xr::Session::Handedness handedness) const noexcept {
    return std::ranges::any_of(entries, [handedness](const Entry& entry) { return entry.handedness == handedness && entry.load == Load::Loaded; });
}

void XrRuntimeModels3D::clear() {
    for (Entry& entry : entries) {
        removeInstances(entry);
    }

    entries.clear();
}

// The file comes from the runtime on the frame thread and decodes on the task pool, and a model that does not load leaves its controller with the model of Haylen.
void XrRuntimeModels3D::start(xr::Session& session, const xr::Session::Model& model) {
    Entry& entry = entries.emplace_back();
    entry.id = model.state.id;
    entry.handedness = model.state.handedness;
    entry.names = model.nodeNames;
    std::shared_ptr<const std::vector<std::uint8_t>> bytes;
    try {
        bytes = std::make_shared<const std::vector<std::uint8_t>>(session.readModelData(entry.id));
    } catch (const std::exception& error) {
        core::Log::warning("The XR runtime did not give the file of the model of a controller, so the controller shows the model of Haylen. {}", core::ExceptionText::describe(error));
        entry.load = Load::Failed;
        return;
    }

    const std::uint64_t id = entry.id;
    // clang-format off
    jobs.run([bytes, capabilities = device.getGpu().getCapabilities(), &decoders = imageDecoders] {
        const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*bytes, "controller.glb");
        return std::make_shared<const ModelData3D>(ModelData3D::fromGltf(document, capabilities, decoders, {.contours = false}));
    }, [this, id](const core::Result<std::shared_ptr<const ModelData3D>>& data) {
        Entry* loaded = find(id);
        if (loaded == nullptr) {
            return;
        }

        if (!data.isOk()) {
            core::Log::warning("The model of a controller that the XR runtime gave does not load, so the controller shows the model of Haylen. {}", data.getFailure().message);
            loaded->load = Load::Failed;
            return;
        }

        finish(id, Model3D::create(device, packages, *data.getValue()));
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

// Each node with a mesh takes an instance, each node that the runtime moves finds its state by its name, and each joint of a skin finds the node of its bone by its name.
void XrRuntimeModels3D::finish(std::uint64_t id, const Model3D& model) {
    Entry& entry = *find(id);
    entry.model = model;
    entry.load = Load::Loaded;

    const std::span<const ModelData3D::Node> nodes = model.getNodes();
    entry.matrices.assign(nodes.size(), math::Mat4::identity());
    entry.visible.assign(nodes.size(), false);
    entry.moved.assign(nodes.size(), std::nullopt);
    for (std::size_t node = 0; node < nodes.size(); ++node) {
        const auto named = std::ranges::find(entry.names, nodes[node].name);
        if (named != entry.names.end()) {
            entry.moved[node] = static_cast<std::size_t>(named - entry.names.begin());
        }

        if (!nodes[node].mesh || !model.getMeshes()[*nodes[node].mesh].isValid()) {
            continue;
        }

        const std::span<const Material3D> materials = model.getMeshMaterials(*nodes[node].mesh);
        entry.meshNodes.push_back(node);
        entry.instances.push_back(world->add({.mesh = model.getMeshes()[*nodes[node].mesh], .materials = {materials.begin(), materials.end()}, .layers = layers, .castsShadows = false, .visible = false}));
    }

    for (const std::shared_ptr<const animation3d::Skin3D>& skin : model.getSkins()) {
        std::vector<std::size_t>& joints = entry.joints.emplace_back();
        for (const animation3d::Skin3D::Joint& joint : skin->getJoints()) {
            const std::string& bone = skin->getSkeleton().getBones()[joint.bone].name;
            const auto node = std::ranges::find(nodes, bone, &ModelData3D::Node::name);
            if (node == nodes.end()) {
                throw std::logic_error("A joint of the model of a controller has no node of its name.");
            }

            joints.push_back(static_cast<std::size_t>(node - nodes.begin()));
        }
    }
}

// A model whose root the runtime lost keeps it hidden, and a skinned mesh stands at the root of the model while the nodes of its joints bend it.
void XrRuntimeModels3D::place(Entry& entry, const xr::Session::Model& model, const Camera3D& camera, bool shown) {
    const bool rooted = shown && model.state.location.tracked;
    const xr::Session::Pose& pose = model.state.location.pose;
    const math::Vec3 position = camera.position + camera.rotation.rotate(pose.position);
    const math::Mat4 root = math::Mat4::compose(position, camera.rotation * pose.orientation, {1.0F, 1.0F, 1.0F});
    for (const std::size_t node : entry.model.getRoots()) {
        placeNode(entry, model, node, math::Mat4::identity(), rooted);
    }

    const std::span<const ModelData3D::Node> nodes = entry.model.getNodes();
    for (std::size_t index = 0; index < entry.instances.size(); ++index) {
        const MeshInstance3D instance = entry.instances[index];
        const std::size_t node = entry.meshNodes[index];
        world->setVisible(instance, entry.visible[node]);
        if (!entry.visible[node]) {
            continue;
        }

        world->setLayers(instance, layers);
        if (!nodes[node].skin) {
            world->setTransform(instance, root * entry.matrices[node]);
            continue;
        }

        const animation3d::Skin3D& skin = *entry.model.getSkins()[*nodes[node].skin];
        const std::vector<std::size_t>& joints = entry.joints[*nodes[node].skin];
        palette.resize(joints.size());
        for (std::size_t joint = 0; joint < joints.size(); ++joint) {
            palette[joint] = entry.matrices[joints[joint]] * skin.getJoints()[joint].inverseBindMatrix;
        }

        world->setTransform(instance, root);
        world->setPalette(instance, palette);
    }
}

// A node that the runtime moves takes its pose in the place of the transform of the file, and keeps the scale of the file, which a pose has none of.
void XrRuntimeModels3D::placeNode(Entry& entry, const xr::Session::Model& model, std::size_t node, const math::Mat4& parent, bool parentVisible) {
    const ModelData3D::Node& source = entry.model.getNodes()[node];
    math::Mat4 local = source.transform.toMatrix();
    bool visible = parentVisible;
    if (entry.moved[node]) {
        const xr::SessionClient::ModelNode& state = model.nodes[*entry.moved[node]];
        local = math::Mat4::compose(state.pose.position, state.pose.orientation, source.transform.scale);
        visible = visible && state.visible;
    }

    entry.matrices[node] = parent * local;
    entry.visible[node] = visible;
    for (const std::size_t child : source.children) {
        placeNode(entry, model, child, entry.matrices[node], visible);
    }
}

void XrRuntimeModels3D::removeInstances(Entry& entry) {
    for (const MeshInstance3D instance : entry.instances) {
        if (world->contains(instance)) {
            world->remove(instance);
        }
    }

    entry.instances.clear();
}

XrRuntimeModels3D::Entry* XrRuntimeModels3D::find(std::uint64_t id) noexcept {
    const auto found = std::ranges::find(entries, id, &Entry::id);
    return found == entries.end() ? nullptr : &*found;
}

} // namespace haylen::graphics3d
