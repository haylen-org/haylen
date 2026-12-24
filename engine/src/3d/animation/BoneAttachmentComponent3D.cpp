#include "3d/animation/BoneAttachmentComponent3D.hpp"

#include <memory>
#include <string>
#include <utility>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::animation3d {

BoneAttachmentComponent3D::BoneAttachmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const AnimatorComponent3D> animatorType) : ComponentType(types.add<Attachment>()), animators(std::move(animatorType)) {}

void BoneAttachmentComponent3D::Attachment::describe(core::TypeBuilder<Attachment>& type) {
    const core::TypeDescriptor::PropertyOptions saved{.flags = {.serialize = true, .inspect = true}};
    type.name("BoneAttachmentComponent3D");
    type.defaults();
    type.field<&Attachment::target>("target", saved);
    type.field<&Attachment::bone>("bone", saved);
    type.field<&Attachment::offsetPosition>("offsetPosition", {.flags = saved.flags, .unit = "meters"});
    type.field<&Attachment::offsetRotation>("offsetRotation", saved);
    type.nested<&Attachment::parts, &nodes3d::Inheritance3D::position>("followPosition", saved);
    type.nested<&Attachment::parts, &nodes3d::Inheritance3D::rotation>("followRotation", saved);
    type.nested<&Attachment::parts, &nodes3d::Inheritance3D::scale>("followScale", saved);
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
    nodes3d::NodePlacer3D::checkPosition("The bone attachment", attachment.offsetPosition);
    attachment.offsetRotation = nodes3d::NodePlacer3D::checkRotation("The bone attachment", attachment.offsetRotation);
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

nodes3d::Node3D BoneAttachmentComponent3D::Pool::findHolder(Attachment& attachment, const nodes3d::Node3D& node) const {
    if (attachment.target.empty()) {
        return nodes3d::NodePlacer3D::findHolder(node, *animators);
    }

    if (!attachment.holder.isValid() || attachment.found != attachment.target) {
        attachment.holder = nodes3d::NodePlacer3D::findNode(node, attachment.target);
        attachment.found = attachment.target;
    }

    return attachment.holder.isValid() && tree.getComponents().has(attachment.holder, *animators) ? attachment.holder : nodes3d::Node3D{};
}

void BoneAttachmentComponent3D::Pool::follow(Attachment& attachment, const nodes3d::Node3D& node) {
    const nodes3d::Node3D holder = findHolder(attachment, node);
    const AnimatorComponent3D::Animator* animator = holder.isValid() ? &AnimatorComponent3D::find(nodes::Component(holder, animators)).animator : nullptr;
    if (animator != nullptr && animator->skeleton && animator->skeleton != attachment.skeleton) {
        attachment.skeleton = animator->skeleton;
        attachment.index = animator->skeleton->findBone(attachment.bone);
    }

    if (animator == nullptr || !animator->pose || animator->skeleton != attachment.skeleton || !attachment.index) {
        if (!attachment.warned) {
            core::Log::warning("The bone attachment of \"{}\" finds no animator {} whose skeleton holds the bone \"{}\", so it stays where it is.", node.getPath(), attachment.target.empty() ? "above it" : "at the node \"" + attachment.target + "\"", attachment.bone);
            attachment.warned = true;
        }

        return;
    }

    attachment.warned = false;
    const math::Mat4 offset = math::Mat4::compose(attachment.offsetPosition, attachment.offsetRotation, {1.0F, 1.0F, 1.0F});

    // A clip hides a part by scaling its bone to zero, which the node takes and keeps its own rotation.
    nodes3d::NodePlacer3D::place(node, holder, animator->pose->getModelMatrices()[*attachment.index] * offset, attachment.parts);
}

} // namespace haylen::animation3d
