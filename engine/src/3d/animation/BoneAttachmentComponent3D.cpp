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

BoneAttachmentComponent3D::BoneAttachmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const AnimatorComponent3D> animatorType) : ComponentType3D(describe<Settings>(types)), animators(std::move(animatorType)) {}

void BoneAttachmentComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    constexpr core::TypeDescriptor::Flags kSaved{.serialize = true, .inspect = true};
    type.name("BoneAttachmentComponent3D").field<&Settings::bone>("bone", {.flags = kSaved}).field<&Settings::offsetPosition>("offsetPosition", {.flags = kSaved, .unit = "meters"}).field<&Settings::offsetRotation>("offsetRotation", {.flags = kSaved});
}

std::unique_ptr<nodes3d::ComponentPool3D> BoneAttachmentComponent3D::createPool(nodes3d::NodeTree3D& tree) const {
    return std::make_unique<Pool>(*this, tree);
}

BoneAttachmentComponent3D::Pool::Pool(const BoneAttachmentComponent3D& componentType, nodes3d::NodeTree3D& owner) noexcept : ComponentPool3D(componentType), animators(componentType.animators), tree(owner) {}

void BoneAttachmentComponent3D::Pool::add(const nodes3d::Node3D&, std::span<const Value> values) {
    Attachment attachment;
    for (const Value& value : values) {
        write(attachment.settings, *value.property, value.value);
    }

    attachments.push_back(std::move(attachment));
}

void BoneAttachmentComponent3D::Pool::remove(std::size_t index) {
    attachments[index] = std::move(attachments.back());
    attachments.pop_back();
}

core::Variant BoneAttachmentComponent3D::Pool::get(std::size_t index, const core::TypeDescriptor::Property& property) const {
    return property.read(&attachments[index].settings);
}

void BoneAttachmentComponent3D::Pool::set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) {
    Attachment& attachment = attachments[index];
    write(attachment.settings, property, value);
    attachment.skeleton.reset();
    attachment.warned = false;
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
        attachment.index = animator->skeleton->findBone(attachment.settings.bone);
    }

    if (animator == nullptr || !animator->pose || animator->skeleton != attachment.skeleton || !attachment.index) {
        if (!attachment.warned) {
            core::Log::warning("The bone attachment of \"{}\" finds no animator above it whose skeleton holds the bone \"{}\", so it stays where it is.", node.getPath(), attachment.settings.bone);
            attachment.warned = true;
        }

        return;
    }

    attachment.warned = false;
    const math::Mat4 offset = math::Transform3D{.position = attachment.settings.offsetPosition, .rotation = attachment.settings.offsetRotation, .scale = {1.0F, 1.0F, 1.0F}}.toMatrix();
    const math::Mat4 bone = animator->pose->getModelMatrices()[*attachment.index] * offset;

    // A node right under its animator takes the matrix of the bone as it is, and a node deeper down takes it through the space of its parent.
    const nodes3d::Node3D parent = node.getParent();
    const math::Mat4 local = parent == holder ? bone : parent.getWorldMatrix().getAffineInverse() * holder.getWorldMatrix() * bone;
    node.setTransform(math::Transform3D::fromMatrix(local));
}

void BoneAttachmentComponent3D::Pool::write(Settings& settings, const core::TypeDescriptor::Property& property, const core::Variant& value) const {
    requireFinite(property, value);
    if (value.getKind() != core::Variant::Kind::Quat) {
        property.write(&settings, value);
        return;
    }

    const math::Quat rotation = value.getQuat();
    const float length = std::sqrt((rotation.x * rotation.x) + (rotation.y * rotation.y) + (rotation.z * rotation.z) + (rotation.w * rotation.w));
    if (!std::isfinite(length) || length <= 0.0F) {
        throw std::invalid_argument("The \"boneAttachment\" component property \"" + property.getName() + "\" takes a rotation with a length.");
    }

    property.write(&settings, core::Variant::fromQuat(rotation.getNormalized()));
}

} // namespace haylen::animation3d
