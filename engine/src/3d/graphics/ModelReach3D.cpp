#include "3d/graphics/ModelReach3D.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

std::optional<ModelReach3D::Reach> ModelReach3D::measure(const Model3D& model) {
    ModelReach3D measured(model);
    measured.addPose();
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : model.getClips()) {
        measured.rest();
        measured.playClip(*clip);
    }

    return measured.reach;
}

ModelReach3D::ModelReach3D(const Model3D& measured) : model(measured), transforms(measured.getNodes().size()), matrices(measured.getNodes().size()), weights(measured.getNodes().size()) {
    if (model.getSkeleton()) {
        pose.emplace(model.getSkeleton());
    }

    rest();
}

void ModelReach3D::rest() {
    const std::span<const ModelData3D::Node> nodes = model.getNodes();
    for (std::size_t node = 0; node < nodes.size(); ++node) {
        transforms[node] = nodes[node].transform;
        weights[node] = nodes[node].weights;
        if (weights[node].empty() && nodes[node].mesh) {
            const std::span<const float> starts = model.getMeshWeights(*nodes[node].mesh);
            weights[node].assign(starts.begin(), starts.end());
        }
    }

    if (pose) {
        pose->setRest();
    }
}

void ModelReach3D::playClip(const animation3d::Clip3D& clip) {
    const auto steps = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(clip.getDuration() * kStepsPerSecond)), 1, kMaxSteps);
    std::vector<float> values(clip.getValueCount());
    std::vector<std::size_t> cursors(clip.getTracks().size());
    std::optional<animation3d::PoseSampler3D> bones;
    std::vector<std::size_t> boneCursors;
    if (pose) {
        // The sampler shares the clip only while this call runs.
        bones.emplace(std::shared_ptr<const animation3d::Clip3D>(std::shared_ptr<const animation3d::Clip3D>(), &clip), model.getSkeleton());
        boneCursors.resize(bones->getBoundTrackCount());
    }

    for (std::size_t step = 0; step <= steps; ++step) {
        const float time = clip.getDuration() * static_cast<float>(step) / static_cast<float>(steps);
        clip.sample(time, values, cursors);
        for (std::size_t track = 0; track < clip.getTracks().size(); ++track) {
            readTrack(clip, track, values);
        }

        if (bones) {
            bones->sample(time, pose->getLocalTransforms(), boneCursors);
        }

        addPose();
    }
}

void ModelReach3D::readTrack(const animation3d::Clip3D& clip, std::size_t track, std::span<const float> values) {
    using Type = animation3d::Track3D::Type;
    const animation3d::Track3D& read = clip.getTracks()[track];
    const std::span<const ModelData3D::Node> nodes = model.getNodes();
    const auto found = std::ranges::find(nodes, read.getTarget(), &ModelData3D::Node::name);
    if (found == nodes.end()) {
        return;
    }

    const auto node = static_cast<std::size_t>(found - nodes.begin());
    const std::span<const float> value = values.subspan(clip.getValueOffset(track), read.getComponentCount());
    if (read.getType() == Type::Vec3 && read.getProperty() == "position") {
        transforms[node].position = {value[0], value[1], value[2]};
    } else if (read.getType() == Type::Quat && read.getProperty() == "rotation") {
        transforms[node].rotation = {value[0], value[1], value[2], value[3]};
    } else if (read.getType() == Type::Vec3 && read.getProperty() == "scale") {
        transforms[node].scale = {value[0], value[1], value[2]};
    } else if (read.getType() == Type::Weights && read.getProperty() == "weights") {
        weights[node].assign(value.begin(), value.end());
    }
}

void ModelReach3D::addPose() {
    if (pose) {
        pose->computeModelMatrices();
    }

    for (const std::size_t root : model.getRoots()) {
        addNode(root, math::Mat4::identity());
    }
}

// A node that is a bone stands where the pose has it, and a mesh of a skin where its joints carry it, whatever its node does.
void ModelReach3D::addNode(std::size_t node, const math::Mat4& parent) {
    const ModelData3D::Node& source = model.getNodes()[node];
    const std::optional<std::size_t> bone = source.bone && pose ? model.getSkeleton()->findBone(source.name) : std::nullopt;
    matrices[node] = bone ? pose->getModelMatrices()[*bone] : parent * transforms[node].toMatrix();
    if (source.mesh && model.getMeshes()[*source.mesh].isValid()) {
        addMesh(node);
    }

    for (const std::size_t child : source.children) {
        addNode(child, matrices[node]);
    }
}

void ModelReach3D::addMesh(std::size_t node) {
    const ModelData3D::Node& source = model.getNodes()[node];
    const Mesh3D& mesh = model.getMeshes()[*source.mesh];
    const std::span<const float> reaches = mesh.getMorphReaches();
    float morphed = 0.0F;
    for (std::size_t target = 0; target < std::min(reaches.size(), weights[node].size()); ++target) {
        morphed += std::abs(weights[node][target]) * reaches[target];
    }

    if (source.skin && pose) {
        const animation3d::Skin3D& skin = *model.getSkins()[*source.skin];
        palette.resize(skin.getJointCount());
        skin.computePalette(*pose, palette);
        for (const Mesh3D::JointBounds& joint : mesh.getJointBounds()) {
            add(RenderWorld3D::placeBounds({.center = joint.sphere.center, .radius = joint.sphere.radius + morphed}, palette[joint.joint]));
        }

        return;
    }

    const math::Sphere3D whole{.center = mesh.getSphere().center, .radius = mesh.getSphere().radius + morphed};
    if (source.copies.empty()) {
        add(RenderWorld3D::placeBounds(whole, matrices[node]));
    }

    for (const math::Mat4& copy : source.copies) {
        add(RenderWorld3D::placeBounds(whole, matrices[node] * copy));
    }
}

void ModelReach3D::add(const math::Sphere3D& sphere) {
    const float radius = math::Vec2{sphere.center.x, sphere.center.z}.getLength() + sphere.radius;
    const float bottom = sphere.center.y - sphere.radius;
    const float top = sphere.center.y + sphere.radius;
    if (!reach) {
        reach = {.radius = radius, .bottom = bottom, .top = top};
        return;
    }

    reach = {.radius = std::max(reach->radius, radius), .bottom = std::min(reach->bottom, bottom), .top = std::max(reach->top, top)};
}

} // namespace haylen::graphics3d
