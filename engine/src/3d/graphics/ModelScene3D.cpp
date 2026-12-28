#include "3d/graphics/ModelScene3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <string_view>

#include "3d/graphics/CameraComponent3D.hpp"
#include "3d/graphics/LightComponent3D.hpp"
#include "3d/graphics/LightProbeGridComponent3D.hpp"
#include "3d/graphics/ModelMeshes3D.hpp"
#include "3d/graphics/ReflectionProbeComponent3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/gltf/GltfCamera3D.hpp"
#include "haylen/3d/gltf/GltfLight3D.hpp"
#include "haylen/3d/gltf/GltfNode3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics3d {

void ModelScene3D::add(std::span<const nodes3d::Node3D> nodes) {
    std::set<NodeKey> given;
    for (const nodes3d::Node3D& node : nodes) {
        if (!node.isValid()) {
            throw std::invalid_argument("The export of a model takes nodes that live, and one of the nodes is gone. Pass nodes that the tree still holds.");
        }

        given.insert(getKey(node));
    }

    if (given.empty()) {
        throw std::invalid_argument("The export of a model takes at least one node. Pass the node whose tree the file holds.");
    }

    std::vector<nodes3d::Node3D> roots;
    for (const nodes3d::Node3D& node : nodes) {
        nodes3d::Node3D above = node.getParent();
        while (above.isValid() && !given.contains(getKey(above))) {
            above = above.getParent();
        }

        if (!above.isValid() && given.erase(getKey(node)) != 0) {
            roots.push_back(node);
        }
    }

    gltf::GltfScene3D& scene = plan.document.scenes.emplace_back();
    plan.document.scene = 0;
    for (const nodes3d::Node3D& root : roots) {
        scene.nodes.push_back(plan.document.nodes.size());
        addNode(root, std::nullopt);
    }

    // The bones and the levels of detail come after the nodes of the tree, so the place of each of those stays its place in the document.
    for (std::size_t place = 0; place < placed.size(); ++place) {
        addParts(place);
    }

    for (std::size_t place = 0; place < placed.size(); ++place) {
        placeLevels(place);
    }

    linkChildren();
    if (!leftOut.empty()) {
        std::string names;
        for (const std::string& name : leftOut) {
            names += std::format("{}\"{}\"", names.empty() ? "" : ", ", name);
        }

        plan.warnings.insert(std::format("A glTF file does not hold every component of a node, so the export leaves out these: {}.", names));
    }
}

ModelScene3D::NodeKey ModelScene3D::getKey(const nodes3d::Node3D& node) {
    return {&node.getTree(), node.getKey()};
}

std::optional<std::size_t> ModelScene3D::find(const nodes3d::Node3D& node) const {
    const auto found = node.isValid() ? places.find(getKey(node)) : places.end();
    return found != places.end() ? std::optional(found->second) : std::nullopt;
}

// A node that takes its name from its place in the file it came from has none of its own.
void ModelScene3D::addNode(const nodes3d::Node3D& node, std::optional<std::size_t> parent) {
    const std::size_t place = placed.size();
    const math::Transform3D transform = getTransform(node, parent);
    gltf::GltfNode3D& made = plan.document.nodes.emplace_back();
    made.name = node.getName().starts_with("/nodes/") ? std::string() : node.getName();
    made.translation = transform.position;
    made.rotation = transform.rotation;
    made.scale = transform.scale;
    made.visible = node.isVisible() && node.isEnabled();
    made.extras = node.getData();
    placed.push_back({.node = node, .follows = parent && !node.getInheritance().isFull()});
    parents.push_back(parent);
    places.emplace(getKey(node), place);
    if (types.animator && node.getTree().getComponents().has(node, *types.animator)) {
        animated.push_back({.place = place, .animator = animation3d::Animator3D(node.findComponent(types.animator))});
    }

    for (const nodes3d::Node3D& child : node.getChildren()) {
        addNode(child, place);
    }
}

// A node of glTF takes the whole transform of its parent, so a node that inherits less of it takes the transform that shows it at the same place, besides one below a parent that its scale squashes flat, where no transform gives it back.
math::Transform3D ModelScene3D::getTransform(const nodes3d::Node3D& node, std::optional<std::size_t> parent) const {
    if (!parent || node.getInheritance().isFull()) {
        return node.getTransform();
    }

    const math::Mat4 above = placed[*parent].node.getWorldMatrix();
    if (!above.isInvertible()) {
        return node.getTransform();
    }

    return split(above.getAffineInverse() * node.getWorldMatrix());
}

math::Transform3D ModelScene3D::split(const math::Mat4& matrix) {
    std::array<math::Vec3, 3> axes{matrix.getColumn(0).getXyz(), matrix.getColumn(1).getXyz(), matrix.getColumn(2).getXyz()};
    std::array<float, 3> kept{1.0F, 1.0F, 1.0F};
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        if (axes[axis].getLength() > 0.0F) {
            continue;
        }

        // An axis without a length takes a direction square to the others, which gives the matrix a rotation to split off.
        const math::Vec3 next = axes[(axis + 1) % axes.size()];
        const math::Vec3 last = axes[(axis + 2) % axes.size()];
        math::Vec3 square = math::Vec3::cross(next, last);
        if (square.isZero()) {
            const math::Vec3 other = next.isZero() ? last : next;
            square = math::Vec3::cross(other, std::abs(other.y) < std::abs(other.x) ? math::Vec3::up() : math::Vec3::right());
        }

        axes[axis] = square.isZero() ? math::Vec3::right() : square.getNormalized();
        kept[axis] = 0.0F;
    }

    math::Transform3D parts = math::Transform3D::fromMatrix(math::Mat4::fromColumns(math::Vec4::fromVec3(axes[0], 0.0F), math::Vec4::fromVec3(axes[1], 0.0F), math::Vec4::fromVec3(axes[2], 0.0F), math::Vec4::fromVec3(matrix.getTranslation(), 1.0F)));
    parts.scale = parts.scale * math::Vec3{kept[0], kept[1], kept[2]};
    return parts;
}

void ModelScene3D::addParts(std::size_t place) {
    const nodes3d::Node3D node = placed[place].node;
    nodes::ComponentStore& components = node.getTree().getComponents();
    for (const std::shared_ptr<const nodes::ComponentType>& type : components.getTypes(node)) {
        const nodes::Component component(node, type);
        if (type == types.mesh) {
            const nodes::ComponentStore::Place found = components.locate(node, *type);
            addMesh(place, static_cast<const MeshComponent3D::Pool&>(found.pool).at(found.index));
        } else if (type == types.camera) {
            addCamera(place, component);
        } else if (type == types.light) {
            addLight(place, component);
        } else if (type == types.lightProbeGrid) {
            addLightProbes(place, component);
        } else if (type == types.reflectionProbe) {
            addReflectionProbe(place, component);
        } else if (type == types.boneAttachment) {
            attach(place, component);
        } else if (type != types.animator) {
            leftOut.emplace(type->getName());
        }
    }
}

void ModelScene3D::addMesh(std::size_t place, const MeshComponent3D::Entry& entry) {
    if (entry.splats) {
        plan.warnings.insert("The export of a model leaves out clouds of splats, which keep their own files.");
        return;
    }

    if (!entry.mesh.isValid() || !entry.settings.visible || entry.settings.shadowOnly) {
        return;
    }

    if (!entry.mesh.hasKeptData()) {
        throw std::invalid_argument(std::format("The mesh of the node \"{}\" keeps no triangles in memory, which the export of a model writes. Make the mesh with the option \"keepData\", or load its model with it.", entry.node.getPath()));
    }

    if (entry.copies && std::ranges::none_of(entry.copies->transforms, [&entry, copy = std::size_t{0}](const math::Mat4&) mutable { return entry.copies->isVisible(copy++); })) {
        return;
    }

    const std::optional<std::size_t> skin = entry.skin && entry.mesh.getKeptData()->skinWeights ? makeSkin(place, entry.skin) : std::nullopt;
    const std::optional<std::size_t> mesh = makeMesh(entry, 0, skin.has_value());
    if (!mesh) {
        return;
    }

    gltf::GltfNode3D& made = plan.document.nodes[place];
    made.mesh = mesh;
    made.skin = skin;
    if (entry.mesh.hasMorphTargets()) {
        const nodes3d::Node3D animator = findAnimator(entry.node);
        const std::span<const float> shown = animator.isValid() ? animation3d::Animator3D(animator.findComponent(types.animator)).getMorphWeights(entry.node) : std::span<const float>();
        made.weights = shown.empty() ? entry.weights : std::vector<float>(shown.begin(), shown.end());
    }

    // Copies with places of their own in the texture of the baked light never read the one of their node.
    if (entry.settings.lightMapPlace != Copies3D::kWholeLightMap && (!entry.copies || entry.copies->lightMapPlaces.empty())) {
        made.lightMapPlace = entry.settings.lightMapPlace;
    }

    if (entry.copies) {
        plan.copies.push_back({.node = place, .copies = *entry.copies});
    }

    addLevels(place, entry, skin.has_value());
}

// The levels of detail are nodes outside the scene that the node names, each with the share of the area of the screen below which it takes the place of the level before it, or nothing does once the last level has no triangles.
void ModelScene3D::addLevels(std::size_t place, const MeshComponent3D::Entry& entry, bool skinned) {
    const std::span<const MeshData3D::Lod> lods = entry.mesh.getLods();
    std::vector<std::size_t> levels;
    std::vector<float> coverages;
    std::vector<float> errors;
    float above = 1.0F;
    for (std::size_t level = 0; level < lods.size(); ++level) {
        const float coverage = lods[level].screenSize * lods[level].screenSize;
        if (!(coverage > 0.0F && coverage < above)) {
            plan.warnings.insert("A glTF file changes the level of detail of a mesh while it covers less than the whole screen, so the export leaves out the levels that show above that.");
            continue;
        }

        above = coverage;
        coverages.push_back(coverage);
        const std::optional<std::size_t> mesh = makeMesh(entry, level + 1, skinned);
        if (!mesh) {
            break;
        }

        if (lods[level].error > 0.0F) {
            errors.push_back(lods[level].error);
        }

        levels.push_back(plan.document.nodes.size());
        const gltf::GltfNode3D source = plan.document.nodes[place];
        gltf::GltfNode3D& made = plan.document.nodes.emplace_back();
        made.name = source.name.empty() ? std::string() : std::format("{} level {}", source.name, level + 1);
        made.weights = source.weights;
        made.mesh = mesh;
        made.skin = source.skin;
        made.lightMapPlace = source.lightMapPlace;
        parents.emplace_back();
    }

    if (levels.empty() && !coverages.empty()) {
        plan.warnings.insert("A glTF file hides a small mesh only after its simpler levels, so a mesh without them shows at every size in the file.");
        return;
    }

    if (errors.size() == levels.size()) {
        plan.document.nodes[place].lodErrors = std::move(errors);
    }

    plan.document.nodes[place].lods = std::move(levels);
    plan.document.nodes[place].lodCoverages = std::move(coverages);
}

// The attachment of a node to a bone may come after its mesh, so the levels take the transform once every part of the node is in the file.
void ModelScene3D::placeLevels(std::size_t place) {
    const gltf::GltfNode3D& source = plan.document.nodes[place];
    for (const std::size_t level : source.lods) {
        gltf::GltfNode3D& made = plan.document.nodes[level];
        made.translation = source.translation;
        made.rotation = source.rotation;
        made.scale = source.scale;
    }
}

std::optional<std::size_t> ModelScene3D::makeMesh(const MeshComponent3D::Entry& entry, std::size_t level, bool skinned) {
    ModelPlan3D::Mesh made{.kept = entry.mesh.getKeptData(), .drawRange = entry.mesh.getDrawRange(), .level = level, .materials = std::vector<std::size_t>(entry.materials.size()), .skinned = skinned};
    const std::vector<MeshData3D::Submesh> submeshes = ModelMeshes3D::getSubmeshes(made);
    if (submeshes.empty()) {
        return std::nullopt;
    }

    // A submesh past the last material draws with the last one, and a material that no submesh draws with stays out of the file.
    for (const MeshData3D::Submesh& submesh : submeshes) {
        const std::size_t slot = std::min<std::size_t>(submesh.material, entry.materials.size() - 1);
        made.materials[slot] = materials.add(entry.materials[slot], entry.settings.tint);
    }

    const Mesh3D::DrawRange range = made.drawRange.value_or(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = std::numeric_limits<std::uint32_t>::max()});
    MeshKey key{entry.mesh.getId(), level, skinned, range.firstIndex, range.indexCount, made.materials};
    if (const auto found = meshes.find(key); found != meshes.end()) {
        return found->second;
    }

    const std::size_t place = plan.document.meshes.size();
    plan.document.meshes.emplace_back().name = entry.node.getName();
    plan.meshes.push_back(std::move(made));
    meshes.emplace(std::move(key), place);
    return place;
}

// A mesh takes the pose of the nearest animator whose skeleton its skin names. Its triangles stand where its own node stands, while glTF places them by the bones alone, so the bones hang under the node of the animator only where both stand at one place.
std::optional<std::size_t> ModelScene3D::makeSkin(std::size_t place, const std::shared_ptr<const animation3d::Skin3D>& skin) {
    const nodes3d::Node3D& node = placed[place].node;
    const nodes3d::Node3D holder = findAnimator(node);
    if (!holder.isValid()) {
        return std::nullopt;
    }

    const animation3d::Animator3D animator(holder.findComponent(types.animator));
    if (animator.getSkeleton() != skin->getSkeletonPointer()) {
        return std::nullopt;
    }

    const std::optional<std::size_t> above = find(holder);
    const bool together = above && math::Mat4::approximately(holder.getWorldMatrix(), node.getWorldMatrix());
    const Rig& rig = makeRig(animator, together ? *above : place);
    const std::pair key{skin.get(), rig.holder};
    if (const auto found = skins.find(key); found != skins.end()) {
        return found->second;
    }

    gltf::GltfSkin3D& made = plan.document.skins.emplace_back();
    for (const animation3d::Skin3D::Joint& joint : skin->getJoints()) {
        made.joints.push_back(rig.bones[joint.bone]);
    }

    plan.skins.push_back(skin);
    skins.emplace(key, plan.skins.size() - 1);
    return plan.skins.size() - 1;
}

const ModelScene3D::Rig& ModelScene3D::makeRig(const animation3d::Animator3D& animator, std::size_t holder) {
    const std::shared_ptr<const animation3d::Skeleton3D>& skeleton = animator.getSkeleton();
    const auto [entry, added] = rigs.try_emplace({skeleton.get(), holder}, Rig{.holder = holder});
    Rig& rig = entry->second;
    if (!added) {
        return rig;
    }

    const std::span<const animation3d::Skeleton3D::Bone> bones = skeleton->getBones();
    const animation3d::Pose3D* pose = animator.getPose();
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const math::Transform3D transform = pose != nullptr ? pose->getLocalTransforms()[bone] : bones[bone].rest;
        rig.bones.push_back(plan.document.nodes.size());
        parents.emplace_back(bones[bone].parent ? rig.bones[*bones[bone].parent] : holder);
        gltf::GltfNode3D& made = plan.document.nodes.emplace_back();
        made.name = bones[bone].name.starts_with("/nodes/") ? std::string() : bones[bone].name;
        made.translation = transform.position;
        made.rotation = transform.rotation;
        made.scale = transform.scale;
    }

    for (Animated& one : animated) {
        if (one.animator == animator) {
            one.rigs.push_back(rig);
        }
    }

    return rig;
}

void ModelScene3D::attach(std::size_t place, const nodes::Component& component) {
    const nodes3d::Node3D above = placed[place].node.getParent();
    const nodes3d::Node3D holder = above.isValid() ? findAnimator(above) : nodes3d::Node3D();
    const std::optional<std::size_t> found = find(holder);
    if (!found) {
        return;
    }

    const animation3d::Animator3D animator(holder.findComponent(types.animator));
    const std::optional<std::size_t> bone = animator.getSkeleton() ? animator.getSkeleton()->findBone(component.get("bone").getString()) : std::nullopt;
    if (!bone) {
        return;
    }

    parents[place] = makeRig(animator, *found).bones[*bone];
    placed[place].follows = true;
    gltf::GltfNode3D& made = plan.document.nodes[place];
    made.translation = component.get("offsetPosition").getVec3();
    made.rotation = component.get("offsetRotation").getQuat();
    made.scale = {1.0F, 1.0F, 1.0F};
}

nodes3d::Node3D ModelScene3D::findAnimator(nodes3d::Node3D node) const {
    while (types.animator && node.isValid() && !node.getTree().getComponents().has(node, *types.animator)) {
        node = node.getParent();
    }

    return types.animator ? node : nodes3d::Node3D();
}

void ModelScene3D::addCamera(std::size_t place, const nodes::Component& component) {
    const Camera3D camera = CameraComponent3D::getCamera(component);
    gltf::GltfCamera3D made;
    made.name = placed[place].node.getName();
    if (camera.projection == Camera3D::Projection::Perspective) {
        made.perspective.yfov = camera.getVerticalFieldOfView(aspect);
        made.perspective.znear = camera.nearPlane;
        if (std::isfinite(camera.farPlane)) {
            made.perspective.zfar = camera.farPlane;
        }

        // A camera that keeps its width gives the aspect that its field of view belongs to.
        if (camera.fovAxis == Camera3D::FovAxis::Horizontal) {
            made.perspective.aspectRatio = aspect;
        }
    } else if (camera.projection == Camera3D::Projection::Orthographic) {
        const float height = camera.fovAxis == Camera3D::FovAxis::Vertical ? camera.orthographicSize : camera.orthographicSize / aspect;
        made.type = gltf::GltfCamera3D::Type::Orthographic;
        made.orthographic = {.xmag = height * aspect * 0.5F, .ymag = height * 0.5F, .zfar = camera.farPlane, .znear = camera.nearPlane};
    } else {
        plan.warnings.insert(std::format("A glTF file holds perspective and orthographic cameras, so the export leaves out a camera with the projection \"{}\".", core::EnumNames<Camera3D::Projection>::name(camera.projection)));
        return;
    }

    placed[place].keepsWidth = camera.fovAxis == Camera3D::FovAxis::Horizontal;
    plan.document.nodes[place].camera = plan.document.cameras.size();
    plan.document.cameras.push_back(std::move(made));
}

// The colors of the lights of glTF go up to 1, so the intensity takes what a brighter color holds above it.
void ModelScene3D::addLight(std::size_t place, const nodes::Component& component) {
    const lighting3d::Light3D light = LightComponent3D::getLight(component);
    if (!light.visible) {
        return;
    }

    if (light.intensity < 0.0F) {
        plan.warnings.insert("A glTF file holds no light that takes light away, so the export leaves out a light with an intensity below 0.");
        return;
    }

    gltf::GltfLight3D made;
    switch (light.type) {
    case lighting3d::Light3D::Type::Directional:
        made.type = gltf::GltfLight3D::Type::Directional;
        break;
    case lighting3d::Light3D::Type::Point:
        made.type = gltf::GltfLight3D::Type::Point;
        break;
    case lighting3d::Light3D::Type::Spot:
        made.type = gltf::GltfLight3D::Type::Spot;
        made.spot = {.innerConeAngle = light.innerConeAngle, .outerConeAngle = light.outerConeAngle};
        break;
    case lighting3d::Light3D::Type::Ambient:
    case lighting3d::Light3D::Type::Hemisphere:
    case lighting3d::Light3D::Type::Rectangle:
    case lighting3d::Light3D::Type::Disk:
        plan.warnings.insert(std::format("A glTF file holds directional, point and spot lights, so the export leaves out a light of the type \"{}\".", core::EnumNames<lighting3d::Light3D::Type>::name(light.type)));
        return;
    }

    if (light.profile) {
        plan.warnings.insert("The export of a model writes a light with a profile as the same light without it.");
    }

    if (light.cookie.isValid()) {
        plan.warnings.insert("The export of a model writes a light with a cookie as the same light without it.");
    }

    const math::Color color = light.getLinearColor();
    const float brightness = std::max({1.0F, color.r, color.g, color.b});
    placed[place].brightness = brightness;
    made.name = placed[place].node.getName();
    made.color = math::Vec3{color.r, color.g, color.b} * (1.0F / brightness);
    made.intensity = light.getStandardIntensity() * brightness;
    if (made.type != gltf::GltfLight3D::Type::Directional && std::isfinite(light.range)) {
        made.range = light.range;
    }

    if (light.shadowMask != lighting3d::Light3D::ShadowMask::None) {
        plan.document.nodes[place].shadowMask = static_cast<std::size_t>(light.shadowMask) - 1;
    }

    plan.document.nodes[place].light = plan.document.lights.size();
    plan.document.lights.push_back(std::move(made));
}

void ModelScene3D::addLightProbes(std::size_t place, const nodes::Component& component) {
    const lighting3d::LightProbeGrid3D grid = LightProbeGridComponent3D::Pool::get(component);
    if (!grid.visible) {
        return;
    }

    if (!grid.probes) {
        plan.warnings.insert("The export of a model writes the light probes that a bake or the app gave a grid, so it leaves out a grid whose light the renderer gathers.");
        return;
    }

    const std::array<int, 3>& counts = grid.getCounts();
    plan.document.nodes[place].lightProbes = gltf::GltfNode3D::LightProbes{.size = grid.size, .counts = {static_cast<std::uint32_t>(counts[0]), static_cast<std::uint32_t>(counts[1]), static_cast<std::uint32_t>(counts[2])}, .blendDistance = grid.blendDistance};
    plan.lightProbes.push_back({.node = place, .probes = *grid.probes, .intensity = grid.intensity});
}

// The intensity of the file takes every scale that the renderer gives the light of the faces.
void ModelScene3D::addReflectionProbe(std::size_t place, const nodes::Component& component) {
    const lighting3d::ReflectionProbe3D probe = ReflectionProbeComponent3D::Pool::get(component);
    if (!probe.visible) {
        return;
    }

    if (!isBaked(probe)) {
        plan.warnings.insert("The export of a model writes the reflection probes whose faces a bake made, so it leaves out a probe that captures the world or mirrors another sky.");
        return;
    }

    const lighting3d::Environment3D::Options& sky = probe.environment->getOptions();
    plan.document.nodes[place].reflectionProbe = gltf::GltfNode3D::ReflectionProbe{.size = probe.size, .captureOffset = probe.captureOffset, .blendDistance = probe.blendDistance, .resolution = sky.faces[0].getWidth(), .intensity = probe.intensity * sky.intensity * sky.reflectionIntensity};

    // The copies of a room mirror the same faces, which the file holds once.
    const auto found = std::ranges::find(plan.reflections, sky.faces, &ModelPlan3D::Reflections::faces);
    if (found != plan.reflections.end()) {
        found->nodes.push_back(place);
        return;
    }

    plan.reflections.push_back({.nodes = {place}, .faces = sky.faces});
}

bool ModelScene3D::isBaked(const lighting3d::ReflectionProbe3D& probe) {
    using Probe = lighting3d::ReflectionProbe3D;
    if (!probe.environment || !probe.turnsEnvironment || !probe.boxProjection) {
        return false;
    }

    const lighting3d::Environment3D::Options& sky = probe.environment->getOptions();
    if (sky.sky != lighting3d::Environment3D::Sky::Faces || !math::Quat::approximately(sky.rotation, math::Quat::identity())) {
        return false;
    }

    const int side = sky.faces[0].getWidth();
    return side >= Probe::kMinResolution && side <= Probe::kMaxResolution && std::has_single_bit(static_cast<unsigned>(side));
}

void ModelScene3D::linkChildren() {
    for (std::size_t node = 0; node < parents.size(); ++node) {
        if (parents[node]) {
            plan.document.nodes[node].parent = parents[node];
            plan.document.nodes[*parents[node]].children.push_back(node);
        }
    }
}

} // namespace haylen::graphics3d
