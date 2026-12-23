#include "3d/animation/BoneAttachmentComponent3D.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::animation3d {

BoneAttachmentComponent3D::BoneAttachmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const AnimatorComponent3D> animatorType) : ComponentType(types.add<Attachment>()), animators(std::move(animatorType)) {}

void BoneAttachmentComponent3D::Attachment::describe(core::TypeBuilder<Attachment>& type) {
    const core::TypeDescriptor::PropertyOptions saved{.flags = {.serialize = true, .inspect = true}};
    type.name("BoneAttachmentComponent3D");
    type.defaults();
    type.field<&Attachment::bone>("bone", saved);
    type.field<&Attachment::offsetPosition>("offsetPosition", {.flags = saved.flags, .unit = "meters"});
    type.field<&Attachment::offsetRotation>("offsetRotation", saved);
}

std::unique_ptr<nodes::ComponentPool> BoneAttachmentComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, tree);
}

BoneAttachmentComponent3D::Pool::Pool(const BoneAttachmentComponent3D& attachmentType, nodes::NodeTree& owner) noexcept : ComponentPool(attachmentType), animators(attachmentType.animators), tree(owner) {}

void BoneAttachmentComponent3D::Pool::add(const nodes::Node&) {
    attachments.emplace_back();
}

void BoneAttachmentComponent3D::Pool::remove(std::size_t index) {
    attachments[index] = std::move(attachments.back());
    attachments.pop_back();
}

void BoneAttachmentComponent3D::Pool::apply(std::size_t index) {
    Attachment& attachment = attachments[index];
    const math::Vec3 offset = attachment.offsetPosition;
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y) || !std::isfinite(offset.z)) {
        throw std::invalid_argument("The bone attachment property \"offsetPosition\" takes finite numbers.");
    }

    const math::Quat rotation = attachment.offsetRotation;
    const float length = std::sqrt((rotation.x * rotation.x) + (rotation.y * rotation.y) + (rotation.z * rotation.z) + (rotation.w * rotation.w));
    if (!std::isfinite(length) || length <= 0.0F) {
        throw std::invalid_argument("The bone attachment property \"offsetRotation\" takes a rotation with a length.");
    }

    attachment.offsetRotation = rotation.getNormalized();
    attachment.skeleton.reset();
    attachment.warned = false;
}

void BoneAttachmentComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        if (batch.active[index] != 0) {
            follow(attachments[index], nodes3d::Node3D::from(batch.nodes[index]));
        }
    }
}

void BoneAttachmentComponent3D::Pool::follow(Attachment& attachment, nodes3d::Node3D node) {
    nodes3d::Node3D holder = node.getParent();
    while (holder.isValid() && !tree.getComponents().has(holder, *animators)) {
        holder = holder.getParent();
    }

    const AnimatorComponent3D::Animator* animator = holder.isValid() ? &AnimatorComponent3D::find(nodes::Component(holder, animators)).animator : nullptr;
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

    // A parent scaled to zero shows none of its nodes, and no place in the world lies in its space.
    const nodes3d::Node3D parent = node.getParent();
    const math::Vec3 above = parent.getWorldScale();
    if (parent != holder && (above.x == 0.0F || above.y == 0.0F || above.z == 0.0F)) {
        return;
    }

    // A node right under its animator takes the matrix of the bone as it is, and a node deeper down takes it through the space of its parent.
    const math::Mat4 local = parent == holder ? bone : parent.getWorldMatrix().getAffineInverse() * holder.getWorldMatrix() * bone;
    const math::Mat3 axes = local.getLinear();
    const math::Vec3 scale{axes.getColumn(0).getLength(), axes.getColumn(1).getLength(), axes.getColumn(2).getLength()};
    if (scale.x == 0.0F || scale.y == 0.0F || scale.z == 0.0F) {
        // A clip hides a part by scaling its bone to zero, which leaves no rotation to read, so the node hides with the bone and keeps its own.
        node.setTransform({local.getTranslation(), node.getRotation(), scale});
        return;
    }

    node.setTransform(math::Transform3D::fromMatrix(local));
}

} // namespace haylen::animation3d
