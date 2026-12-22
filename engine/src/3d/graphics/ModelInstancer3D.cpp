#include "3d/graphics/ModelInstancer3D.hpp"

#include <cstddef>
#include <filesystem>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/CameraComponent3D.hpp"
#include "3d/graphics/LightComponent3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::graphics3d {

nodes3d::Node3D ModelInstancer3D::instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, const Types& types) {
    const bool animated = model.getSkeleton() != nullptr || !model.getClips().empty();
    if (animated && (!types.animator || !types.boneAttachment)) {
        throw std::logic_error(std::format("The model \"{}\" has a skeleton or animations, which play through an animator of the plugin \"haylen.animation3d\". Keep that plugin in the \"engine\" section of \"haylen.json\".", model.getFile()));
    }

    // A failure takes away the root with everything under it, so the tree stays as it was.
    ModelInstancer3D instancer(model, tree, types);
    try {
        instancer.build(parent, std::move(properties));
    } catch (...) {
        if (instancer.root.isValid()) {
            instancer.root.destroy();
        }

        throw;
    }

    return instancer.root;
}

void ModelInstancer3D::build(const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties) {
    if (properties.name.empty()) {
        properties.name = std::filesystem::path(model.getFile()).filename().string();
    }

    root = parent.isValid() ? tree.add(parent, properties) : tree.add(properties);
    if (model.getSkeleton() || !model.getClips().empty()) {
        animation3d::Animator3D animator(root.addComponent(types.animator));
        if (model.getSkeleton()) {
            animator.setSkeleton(model.getSkeleton());
        }

        for (const std::shared_ptr<const animation3d::Clip3D>& clip : model.getClips()) {
            animator.addClip(clip);
        }
    }

    for (const std::size_t node : model.getRoots()) {
        place(node, root, {});
    }
}

// A bone stays in the animator, and the nodes of the file under it follow it from the root, so `bone` names the bone that the nodes under the node follow, or is empty under a node of the tree.
void ModelInstancer3D::place(std::size_t node, const nodes3d::Node3D& parent, const std::string& bone) {
    const ModelData3D::Node& source = model.getNodes()[node];
    nodes3d::Node3D made;
    if (source.mesh && source.skin) {
        nodes3d::NodeProperties3D properties = getProperties(node);
        properties.position = {};
        properties.rotation = {};
        properties.scale = {1.0F, 1.0F, 1.0F};
        made = tree.add(root, properties);
    } else if (source.bone) {
        if (source.mesh || source.camera || source.light) {
            addParts(node, addBoneFollower(node, source.name));
        }

        for (const std::size_t child : source.children) {
            place(child, root, source.name);
        }

        return;
    } else if (!bone.empty()) {
        made = addBoneFollower(node, bone);
    } else {
        made = tree.add(parent, getProperties(node));
    }

    addParts(node, made);
    for (const std::size_t child : source.children) {
        place(child, made, {});
    }
}

// A follower of a bone sits under the root at the place and turn of the bone times its own, while its scale stays its own.
nodes3d::Node3D ModelInstancer3D::addBoneFollower(std::size_t node, const std::string& bone) {
    const ModelData3D::Node& source = model.getNodes()[node];
    nodes3d::NodeProperties3D properties = getProperties(node);
    const bool isBone = source.bone;
    properties.position = {};
    properties.rotation = {};
    if (isBone) {
        properties.scale = {1.0F, 1.0F, 1.0F};
    }

    const nodes3d::Node3D follower = tree.add(root, properties);
    const math::Vec3 offset = isBone ? math::Vec3{} : source.transform.position;
    const math::Quat turn = isBone ? math::Quat{} : source.transform.rotation;
    const core::Json attachment{{"bone", bone}, {"offsetPosition", {offset.x, offset.y, offset.z}}, {"offsetRotation", {turn.x, turn.y, turn.z, turn.w}}};
    static_cast<void>(follower.addComponent(types.boneAttachment, attachment));
    return follower;
}

// A camera of the file takes over the projection of the camera that the app starts its cameras from, and keeps how that camera draws.
void ModelInstancer3D::addParts(std::size_t node, const nodes3d::Node3D& holder) {
    const ModelData3D::Node& source = model.getNodes()[node];
    if (source.mesh) {
        addMesh(node, holder);
    }

    if (source.camera) {
        const nodes::Component component = holder.addComponent(types.camera);
        Camera3D camera = CameraComponent3D::getCamera(component);
        camera.projection = source.camera->projection;
        camera.fovAxis = Camera3D::FovAxis::Vertical;
        camera.fieldOfView = source.camera->fieldOfView;
        camera.orthographicSize = source.camera->orthographicSize;
        camera.nearPlane = source.camera->nearPlane;
        camera.farPlane = source.camera->farPlane;
        CameraComponent3D::setCamera(component, std::move(camera));
    }

    if (source.light) {
        LightComponent3D::setLight(holder.addComponent(types.light), *source.light);
    }
}

// The morph weights of a node start from its own, or from those of its mesh.
void ModelInstancer3D::addMesh(std::size_t node, const nodes3d::Node3D& holder) {
    const ModelData3D::Node& source = model.getNodes()[node];
    const std::size_t mesh = *source.mesh;
    const std::span<const Material3D> slots = model.getMeshMaterials(mesh);
    const nodes::Component component = holder.addComponent(types.mesh);
    MeshComponent3D::setMesh(component, model.getMeshes()[mesh], std::vector<Material3D>(slots.begin(), slots.end()));
    if (source.skin) {
        MeshComponent3D::setSkin(component, model.getSkins()[*source.skin]);
    }

    std::vector<float> weights = source.weights;
    if (weights.empty()) {
        const std::span<const float> starts = model.getMeshWeights(mesh);
        weights.assign(starts.begin(), starts.end());
    }

    if (!weights.empty()) {
        MeshComponent3D::setMorphWeights(component, std::move(weights));
    }
}

nodes3d::NodeProperties3D ModelInstancer3D::getProperties(std::size_t node) const {
    const ModelData3D::Node& source = model.getNodes()[node];
    return {.name = source.name, .position = source.transform.position, .rotation = source.transform.rotation, .scale = source.transform.scale, .data = source.data};
}

} // namespace haylen::graphics3d
