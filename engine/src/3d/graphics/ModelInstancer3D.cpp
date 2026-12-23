#include "3d/graphics/ModelInstancer3D.hpp"

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/CameraComponent3D.hpp"
#include "3d/graphics/LightComponent3D.hpp"
#include "3d/graphics/LightProbeGridComponent3D.hpp"
#include "3d/graphics/LineComponent3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/PointCloudComponent3D.hpp"
#include "3d/graphics/PointComponent3D.hpp"
#include "3d/graphics/ReflectionProbeComponent3D.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::graphics3d {

nodes3d::Node3D ModelInstancer3D::instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::size_t scene, const Types& types, std::vector<nodes3d::Node3D>& placed) {
    const bool animated = model.getSkeleton() != nullptr || !model.getClips().empty();
    if (animated && (!types.animator || !types.boneAttachment)) {
        throw std::logic_error(std::format("The model \"{}\" has a skeleton or animations, which play through an animator of the plugin \"haylen.animation3d\". Keep that plugin in the \"engine\" section of \"haylen.json\".", model.getFile()));
    }

    // A failure takes away the root with everything under it, so the tree stays as it was.
    placed.assign(model.getNodes().size(), {});
    ModelInstancer3D instancer(model, tree, types, placed);
    try {
        instancer.build(parent, std::move(properties), scene);
    } catch (...) {
        if (instancer.root.isValid()) {
            instancer.root.destroy();
        }

        placed.clear();
        throw;
    }

    return instancer.root;
}

// A node under a bone follows that bone from the root, a node under another node sits under the node of the tree of its parent, and a root of the file sits under the root of the copy. A failure takes away the nodes that the call made.
void ModelInstancer3D::placeNode(const Model3D& model, std::size_t node, const nodes3d::Node3D& root, const Types& types, std::vector<nodes3d::Node3D>& placed) {
    const std::vector<nodes3d::Node3D> before = placed;
    ModelInstancer3D instancer(model, root.getTree(), types, placed);
    instancer.root = root;
    try {
        const std::optional<std::size_t> parent = model.getNodes()[node].parent;
        if (!parent) {
            instancer.place(node, root, {});
        } else if (model.getNodes()[*parent].bone) {
            instancer.place(node, root, model.getNodes()[*parent].name);
        } else {
            instancer.place(node, placed[*parent], {});
        }
    } catch (...) {
        for (std::size_t index = 0; index < placed.size(); ++index) {
            const bool made = placed[index].isValid() && !(index < before.size() && before[index] == placed[index]);
            if (made) {
                placed[index].destroy();
            }
        }

        placed = before;
        throw;
    }
}

void ModelInstancer3D::build(const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::size_t scene) {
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

    for (const std::size_t node : model.getScenes()[scene].roots) {
        place(node, root, {});
    }

    if (!model.getBehaviors().empty()) {
        static_cast<void>(root.addComponent(types.behavior));
    }
}

// A bone stays in the animator, and the nodes of the file under it follow it from the root, so `bone` names the bone that the nodes under the node follow, or is empty under a node of the tree. A child that a copy holds already keeps its place, such as the nodes under a bone that gains a mesh when hot reload reads its file again.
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
        if (source.holdsParts() || source.emitter) {
            placed[node] = addBoneFollower(node, source.name);
            addParts(node, placed[node]);
        }

        for (const std::size_t child : source.children) {
            if (!placed[child].isValid()) {
                place(child, root, source.name);
            }
        }

        return;
    } else if (!bone.empty()) {
        made = addBoneFollower(node, bone);
    } else {
        made = tree.add(parent, getProperties(node));
    }

    placed[node] = made;
    addParts(node, made);
    for (const std::size_t child : source.children) {
        if (!placed[child].isValid()) {
            place(child, made, {});
        }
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

void ModelInstancer3D::addParts(std::size_t node, const nodes3d::Node3D& holder) {
    const ModelData3D::Node& source = model.getNodes()[node];
    if (source.mesh) {
        addMesh(model, node, holder, types);
        addLines(model, node, holder, types);
        addPoints(model, node, holder, types);
        addPointCloud(model, node, holder, types);
    }

    if (source.camera) {
        addCamera(model, node, holder, types);
    }

    if (source.light) {
        addLight(model, node, holder, types);
    }

    if (source.lightProbes) {
        addLightProbes(model, node, holder, types);
    }

    if (source.reflectionProbe) {
        addReflectionProbe(model, node, holder, types);
    }
}

// The morph weights of a node start from its own, or from those of its mesh. A mesh without triangles draws its cloud of splats, and draws nothing without one.
void ModelInstancer3D::addMesh(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    const ModelData3D::Node& source = model.getNodes()[node];
    const std::size_t mesh = *source.mesh;
    if (!model.getMeshes()[mesh].isValid()) {
        if (const std::optional<Splats3D>& splats = model.getSplats(mesh)) {
            MeshComponent3D::setSplats(holder.addComponent(types.mesh), *splats);
        }

        return;
    }

    const std::span<const Material3D> slots = model.getMeshMaterials(mesh);
    nodes::Component component = holder.addComponent(types.mesh);
    MeshComponent3D::setMesh(component, model.getMeshes()[mesh], std::vector<Material3D>(slots.begin(), slots.end()));
    if (source.skin) {
        MeshComponent3D::setSkin(component, model.getSkins()[*source.skin]);
    }

    const std::span<const float> weights = source.weights.empty() ? model.getMeshWeights(mesh) : std::span<const float>(source.weights);
    if (!weights.empty()) {
        MeshComponent3D::setMorphWeights(component, weights);
    }

    if (const math::Vec4 baked = getLightMapPlace(source); baked != Copies3D::kWholeLightMap) {
        component.set("lightMapPlace", core::Variant::fromVec4(baked));
    }

    if (std::optional<Copies3D> copies = getCopies(source)) {
        MeshComponent3D::setCopies(component, std::move(copies));
    }
}

// The pixels of glTF lines and points are points of the screen, so a file looks alike on every display. The meshes of a file with behavior graphs are pickable, and so are their lines and points.
void ModelInstancer3D::addLines(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    std::shared_ptr<const LineData3D> lines = getLines(model, node);
    if (lines && !holder.findComponent(types.lines).isValid()) {
        LineComponent3D::setData(holder.addComponent(types.lines, {{"width", 1.0F}, {"pickable", model.getObjects() != nullptr}}), std::move(lines));
    }
}

void ModelInstancer3D::addPoints(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    std::shared_ptr<const PointData3D> points = getPoints(model, node);
    if (points && !holder.findComponent(types.points).isValid()) {
        PointComponent3D::setData(holder.addComponent(types.points, {{"size", 1.0F}, {"shape", "square"}, {"pickable", model.getObjects() != nullptr}}), std::move(points));
    }
}

void ModelInstancer3D::addPointCloud(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    std::shared_ptr<const PointCloudData3D> cloud = getPointCloud(model, node);
    if (cloud && !holder.findComponent(types.pointCloud).isValid()) {
        PointCloudComponent3D::setData(holder.addComponent(types.pointCloud, {{"pickable", model.getObjects() != nullptr}}), std::move(cloud));
    }
}

std::shared_ptr<const LineData3D> ModelInstancer3D::getLines(const Model3D& model, std::size_t node) {
    const ModelData3D::Node& source = model.getNodes()[node];
    return source.mesh && source.copies.empty() ? model.getLines(*source.mesh) : nullptr;
}

std::shared_ptr<const PointData3D> ModelInstancer3D::getPoints(const Model3D& model, std::size_t node) {
    const ModelData3D::Node& source = model.getNodes()[node];
    return source.mesh && source.copies.empty() ? model.getPoints(*source.mesh) : nullptr;
}

std::shared_ptr<const PointCloudData3D> ModelInstancer3D::getPointCloud(const Model3D& model, std::size_t node) {
    const ModelData3D::Node& source = model.getNodes()[node];
    return source.mesh && source.copies.empty() ? model.getPointCloud(*source.mesh) : nullptr;
}

std::optional<Copies3D> ModelInstancer3D::getCopies(const ModelData3D::Node& node) {
    if (node.copies.empty()) {
        return std::nullopt;
    }

    Copies3D copies{.transforms = node.copies};
    if (node.lightMapPlaces.size() == node.copies.size()) {
        copies.lightMapPlaces = node.lightMapPlaces;
    }

    return copies;
}

// A node that places copies gives each of them its own place, or all of them the one of the node.
math::Vec4 ModelInstancer3D::getLightMapPlace(const ModelData3D::Node& node) noexcept {
    const bool shared = !node.lightMapPlaces.empty() && node.lightMapPlaces.size() != node.copies.size();
    return shared ? node.lightMapPlaces.front() : Copies3D::kWholeLightMap;
}

// A camera of the file takes over the projection of the camera that the app starts its cameras from, and keeps how that camera draws.
void ModelInstancer3D::addCamera(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    const ModelData3D::Camera& source = *model.getNodes()[node].camera;
    const nodes::Component component = holder.addComponent(types.camera);
    Camera3D camera = CameraComponent3D::getCamera(component);
    camera.projection = source.projection;
    camera.fovAxis = Camera3D::FovAxis::Vertical;
    camera.fieldOfView = source.fieldOfView;
    camera.orthographicSize = source.orthographicSize;
    camera.nearPlane = source.nearPlane;
    camera.farPlane = source.farPlane;
    CameraComponent3D::setCamera(component, std::move(camera));
}

void ModelInstancer3D::addLight(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    LightComponent3D::setLight(holder.addComponent(types.light), *model.getNodes()[node].light);
}

void ModelInstancer3D::addLightProbes(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    LightProbeGridComponent3D::Pool::set(holder.addComponent(types.lightProbeGrid), *model.getNodes()[node].lightProbes);
}

void ModelInstancer3D::addReflectionProbe(const Model3D& model, std::size_t node, const nodes3d::Node3D& holder, const Types& types) {
    ReflectionProbeComponent3D::Pool::set(holder.addComponent(types.reflectionProbe), *model.getNodes()[node].reflectionProbe);
}

nodes3d::NodeProperties3D ModelInstancer3D::getProperties(std::size_t node) const {
    const ModelData3D::Node& source = model.getNodes()[node];
    return {.name = source.name, .position = source.transform.position, .rotation = source.transform.rotation, .scale = source.transform.scale, .visible = source.visible, .data = source.data};
}

} // namespace haylen::graphics3d
