#include "3d/animation/BoneAttachmentComponent3D.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/3d/nodes/ComponentStore3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

BoneAttachmentComponent3D::BoneAttachmentComponent3D(std::shared_ptr<const AnimatorComponent3D> animatorType) : properties{Property{.name = "bone", .kind = Kind::String, .defaultValue = "", .description = "The name of the bone it follows in the skeleton of the nearest animator above it."}, Property{.name = "offsetPosition", .kind = Kind::Vec3, .defaultValue = {0.0F, 0.0F, 0.0F}, .description = "How far it lies from the bone, in meters in the space of the bone."}, Property{.name = "offsetRotation", .kind = Kind::Quat, .defaultValue = {0.0F, 0.0F, 0.0F, 1.0F}, .description = "How it turns from the bone."}}, animators(std::move(animatorType)) {}

std::unique_ptr<nodes3d::ComponentPool3D> BoneAttachmentComponent3D::createPool(nodes3d::NodeTree3D& tree) const {
    return std::make_unique<Pool>(animators, tree);
}

BoneAttachmentComponent3D::Pool::Pool(std::shared_ptr<const AnimatorComponent3D> animatorType, nodes3d::NodeTree3D& owner) noexcept : animators(std::move(animatorType)), tree(owner) {}

void BoneAttachmentComponent3D::Pool::add(const nodes3d::Node3D&, const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("The options of a bone attachment are an object of its properties.");
    }

    Attachment attachment;
    for (const auto& [property, value] : options.items()) {
        write(attachment, property, value);
    }

    attachments.push_back(std::move(attachment));
}

void BoneAttachmentComponent3D::Pool::remove(std::size_t index) {
    attachments[index] = std::move(attachments.back());
    attachments.pop_back();
}

core::Json BoneAttachmentComponent3D::Pool::get(std::size_t index, std::string_view property) const {
    return read(attachments[index], property);
}

void BoneAttachmentComponent3D::Pool::set(std::size_t index, std::string_view property, const core::Json& value) {
    Attachment changed = attachments[index];
    write(changed, property, value);
    changed.skeleton.reset();
    changed.warned = false;
    attachments[index] = std::move(changed);
}

core::Json BoneAttachmentComponent3D::Pool::save(std::size_t index) const {
    const Attachment& attachment = attachments[index];
    return {{"bone", read(attachment, "bone")}, {"offsetPosition", read(attachment, "offsetPosition")}, {"offsetRotation", read(attachment, "offsetRotation")}};
}

void BoneAttachmentComponent3D::Pool::run(Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        if (batch.active[index] != 0) {
            follow(attachments[index], batch.nodes[index]);
        }
    }
}

void BoneAttachmentComponent3D::Pool::follow(Attachment& attachment, nodes3d::Node3D node) {
    nodes3d::Node3D holder = node.getParent();
    while (holder.isValid() && !tree.getComponents().has(holder, *animators)) {
        holder = holder.getParent();
    }

    const AnimatorComponent3D::Animator* animator = holder.isValid() ? &AnimatorComponent3D::find(nodes3d::Component3D(holder, animators)).animator : nullptr;
    if (animator != nullptr && animator->skeleton && animator->skeleton != attachment.skeleton) {
        attachment.skeleton = animator->skeleton;
        attachment.index = animator->skeleton->findBone(attachment.bone);
    }

    if (animator == nullptr || !animator->pose || animator->skeleton != attachment.skeleton || !attachment.index) {
        if (!attachment.warned) {
            core::Log::warning("The bone attachment of \"{}\" finds no animator above it whose skeleton holds the bone \"{}\", so it stays where it is.", node.getPath(), attachment.bone);
            attachment.warned = true;
        }

        return;
    }

    attachment.warned = false;
    const math::Mat4 offset = math::Transform3D{.position = attachment.offsetPosition, .rotation = attachment.offsetRotation, .scale = {1.0F, 1.0F, 1.0F}}.toMatrix();
    const math::Mat4 bone = animator->pose->getModelMatrices()[*attachment.index] * offset;

    // A node right under its animator takes the matrix of the bone as it is, and a node deeper down takes it through the space of its parent.
    const nodes3d::Node3D parent = node.getParent();
    const math::Mat4 local = parent == holder ? bone : parent.getWorldMatrix().getAffineInverse() * holder.getWorldMatrix() * bone;
    node.setTransform(math::Transform3D::fromMatrix(local));
}

void BoneAttachmentComponent3D::Pool::write(Attachment& attachment, std::string_view property, const core::Json& value) {
    if (property == "bone") {
        if (!value.is_string()) {
            throw std::invalid_argument("The bone attachment property \"bone\" takes the name of a bone.");
        }

        attachment.bone = value.get<std::string>();
        return;
    }
    if (property == "offsetPosition") {
        attachment.offsetPosition = readVector(value);
        return;
    }
    if (property == "offsetRotation") {
        attachment.offsetRotation = readRotation(value);
        return;
    }

    throw std::invalid_argument(unknown(property));
}

core::Json BoneAttachmentComponent3D::Pool::read(const Attachment& attachment, std::string_view property) {
    if (property == "bone") {
        return attachment.bone;
    }
    if (property == "offsetPosition") {
        return {attachment.offsetPosition.x, attachment.offsetPosition.y, attachment.offsetPosition.z};
    }
    if (property == "offsetRotation") {
        return {attachment.offsetRotation.x, attachment.offsetRotation.y, attachment.offsetRotation.z, attachment.offsetRotation.w};
    }

    throw std::invalid_argument(unknown(property));
}

math::Vec3 BoneAttachmentComponent3D::Pool::readVector(const core::Json& value) {
    if (!value.is_array() || value.size() != 3 || !value[0].is_number() || !value[1].is_number() || !value[2].is_number()) {
        throw std::invalid_argument("The bone attachment property \"offsetPosition\" takes a vector of three numbers.");
    }

    const math::Vec3 vector{value[0].get<float>(), value[1].get<float>(), value[2].get<float>()};
    if (!std::isfinite(vector.x) || !std::isfinite(vector.y) || !std::isfinite(vector.z)) {
        throw std::invalid_argument("The bone attachment property \"offsetPosition\" takes finite numbers.");
    }

    return vector;
}

math::Quat BoneAttachmentComponent3D::Pool::readRotation(const core::Json& value) {
    if (!value.is_array() || value.size() != 4 || !value[0].is_number() || !value[1].is_number() || !value[2].is_number() || !value[3].is_number()) {
        throw std::invalid_argument("The bone attachment property \"offsetRotation\" takes a rotation of four numbers.");
    }

    const math::Quat rotation{.x = value[0].get<float>(), .y = value[1].get<float>(), .z = value[2].get<float>(), .w = value[3].get<float>()};
    const float length = std::sqrt((rotation.x * rotation.x) + (rotation.y * rotation.y) + (rotation.z * rotation.z) + (rotation.w * rotation.w));
    if (!std::isfinite(length) || length <= 0.0F) {
        throw std::invalid_argument("The bone attachment property \"offsetRotation\" takes a rotation with a length.");
    }

    return rotation.getNormalized();
}

std::string BoneAttachmentComponent3D::Pool::unknown(std::string_view property) {
    return "A bone attachment has no property \"" + std::string(property) + "\". It takes \"bone\", \"offsetPosition\" and \"offsetRotation\".";
}

} // namespace haylen::animation3d
