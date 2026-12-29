#include "haylen/2d/animation/Pose2D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/math/Math.hpp"

namespace haylen::animation2d {

Pose2D::Pose2D(std::shared_ptr<const Skeleton2D> poseSkeleton) : skeleton(std::move(poseSkeleton)) {
    if (!skeleton) {
        throw std::invalid_argument("A pose needs the skeleton it poses.");
    }

    skin = *skeleton->findSkin("default");
    bones.resize(skeleton->getBones().size());
    worlds.resize(bones.size());
    slots.resize(skeleton->getSlots().size());
    takeSkinAttachments();
    ikMixes.resize(skeleton->getIkConstraints().size());

    for (const Skeleton2D::IkConstraint& constraint : skeleton->getIkConstraints()) {
        ikRestMixes.push_back(constraint.mix);
    }

    ikBends.resize(ikMixes.size());
    ikTargets.resize(ikMixes.size());
    channels.resize(skeleton->getChannels().size());
    channelRests.resize(channels.size());
    setRest();
    composeWorldTransforms();
}

void Pose2D::setSkin(std::string_view name) {
    const std::optional<std::size_t> found = skeleton->findSkin(name);
    if (!found) {
        throw std::invalid_argument("The skeleton has no skin \"" + std::string(name) + "\".");
    }

    ++revision;
    skin = *found;
    takeSkinAttachments();
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        showAttachment(slot, restAttachments[slot]);
    }
}

void Pose2D::takeSkinAttachments() {
    restAttachments.clear();
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        const std::string& rest = skeleton->getSlots()[slot].attachment;
        restAttachments.push_back(rest.empty() ? nullptr : skeleton->findAttachment(skin, slot, rest));
    }
}

void Pose2D::showAttachment(std::size_t slot, const Skeleton2D::Attachment* attachment) {
    if (slots[slot].attachment != attachment) {
        slots[slot].attachment = attachment;
        slots[slot].deform.clear();
    }
}

const std::string& Pose2D::getSkin() const noexcept {
    return skeleton->getSkins()[skin].name;
}

void Pose2D::setAttachment(std::string_view slot, std::string_view name) {
    ++revision;
    const std::optional<std::size_t> found = skeleton->findSlot(slot);
    if (!found) {
        throw std::invalid_argument("The skeleton has no slot \"" + std::string(slot) + "\".");
    }

    if (name.empty()) {
        restAttachments[*found] = nullptr;
        showAttachment(*found, nullptr);
        return;
    }

    const Skeleton2D::Attachment* attachment = skeleton->findAttachment(skin, *found, name);
    if (attachment == nullptr) {
        throw std::invalid_argument("The slot \"" + std::string(slot) + "\" has no attachment \"" + std::string(name) + "\" in the skin \"" + getSkin() + "\".");
    }

    restAttachments[*found] = attachment;
    showAttachment(*found, attachment);
}

std::size_t Pose2D::findIkConstraint(std::string_view name) const {
    const std::optional<std::size_t> found = skeleton->findIkConstraint(name);
    if (!found) {
        throw std::invalid_argument("The skeleton has no inverse kinematics constraint \"" + std::string(name) + "\".");
    }

    return *found;
}

void Pose2D::setIkTarget(std::string_view constraint, math::Vec2 point) {
    ikTargets[findIkConstraint(constraint)] = point;
    ++revision;
}

void Pose2D::clearIkTarget(std::string_view constraint) {
    ikTargets[findIkConstraint(constraint)].reset();
    ++revision;
}

void Pose2D::setIkMix(std::string_view constraint, float value) {
    ikRestMixes[findIkConstraint(constraint)] = std::clamp(value, 0.0F, 1.0F);
    ++revision;
}

void Pose2D::setRest() {
    ++revision;
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const Skeleton2D::Bone& rest = skeleton->getBones()[bone];
        bones[bone] = {.position = rest.position, .rotation = rest.rotation, .scale = rest.scale};
    }

    drawOrder.resize(slots.size());
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        const Skeleton2D::Slot& rest = skeleton->getSlots()[slot];
        slots[slot].color = rest.color;
        slots[slot].attachment = restAttachments[slot];
        slots[slot].deform.clear();
        drawOrder[slot] = slot;
    }

    for (std::size_t constraint = 0; constraint < ikMixes.size(); ++constraint) {
        ikMixes[constraint] = ikRestMixes[constraint];
        ikBends[constraint] = skeleton->getIkConstraints()[constraint].bendPositive;
    }

    std::ranges::copy(channelRests, channels.begin());
}

void Pose2D::save(Snapshot& snapshot) const {
    snapshot.bones = bones;
    snapshot.slots = slots;
    snapshot.drawOrder = drawOrder;
    snapshot.ikMixes = ikMixes;
    snapshot.ikBends = ikBends;
    snapshot.channels = channels;
}

void Pose2D::restore(const Snapshot& snapshot) {
    ++revision;
    bones = snapshot.bones;
    slots = snapshot.slots;
    drawOrder = snapshot.drawOrder;
    ikMixes = snapshot.ikMixes;
    ikBends = snapshot.ikBends;
    channels = snapshot.channels;
}

// A mask weighs each bone, slot and constraint by its share, and the draw order and the channels, which belong to no bone, by the share of its channels.
void Pose2D::blend(const Snapshot& base, const Snapshot& from, float mix, float weight, const BoneMask2D& mask) {
    if (!mask.isEmpty() && mask.getSkeleton() != skeleton) {
        throw std::invalid_argument("The bone mask of a blend weighs the bones of another skeleton than the pose. Make the mask for the skeleton of the pose.");
    }

    ++revision;
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const float share = weight * mask.getBoneShare(bone);
        const BonePose& faded = from.bones[bone];
        BonePose& to = bones[bone];
        const BonePose& under = base.bones[bone];
        const BonePose blended{.position = math::Vec2::lerp(faded.position, to.position, mix), .rotation = faded.rotation + std::remainder(to.rotation - faded.rotation, std::numbers::pi_v<float> * 2.0F) * mix, .scale = math::Vec2::lerp(faded.scale, to.scale, mix)};
        to = {.position = math::Vec2::lerp(under.position, blended.position, share), .rotation = under.rotation + std::remainder(blended.rotation - under.rotation, std::numbers::pi_v<float> * 2.0F) * share, .scale = math::Vec2::lerp(under.scale, blended.scale, share)};
    }

    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        const float share = weight * mask.getSlotShare(slot);
        SlotPose& to = slots[slot];
        const SlotPose& faded = from.slots[slot];
        const SlotPose& under = base.slots[slot];
        to.color = math::Color::lerp(under.color, math::Color::lerp(faded.color, to.color, mix), share);
        const Skeleton2D::Attachment* posed = to.attachment;
        if (mix * share < 0.5F) {
            to.attachment = share * (1.0F - mix) >= 0.5F ? faded.attachment : under.attachment;
        }

        blendDeform(to, posed, faded, under, mix, share);
    }

    const float channelShare = weight * mask.getChannelShare();
    if (mix * channelShare < 0.5F) {
        drawOrder = channelShare * (1.0F - mix) >= 0.5F ? from.drawOrder : base.drawOrder;
    }

    for (std::size_t constraint = 0; constraint < ikMixes.size(); ++constraint) {
        const float share = weight * mask.getIkShare(constraint);
        ikMixes[constraint] = base.ikMixes[constraint] + (from.ikMixes[constraint] + (ikMixes[constraint] - from.ikMixes[constraint]) * mix - base.ikMixes[constraint]) * share;
        if (mix * share < 0.5F) {
            ikBends[constraint] = share * (1.0F - mix) >= 0.5F ? from.ikBends[constraint] : base.ikBends[constraint];
        }
    }

    for (std::size_t channel = 0; channel < channels.size(); ++channel) {
        const math::Vec4 blended = from.channels[channel] + (channels[channel] - from.channels[channel]) * mix;
        channels[channel] = base.channels[channel] + (blended - base.channels[channel]) * channelShare;
    }
}

void Pose2D::blendDeform(SlotPose& to, const Skeleton2D::Attachment* posed, const SlotPose& faded, const SlotPose& under, float mix, float share) {
    const std::size_t posedCount = posed == to.attachment ? to.deform.size() : 0;
    const std::size_t fadedCount = faded.attachment == to.attachment ? faded.deform.size() : 0;
    const std::size_t underCount = under.attachment == to.attachment ? under.deform.size() : 0;
    to.deform.resize(std::max({posedCount, fadedCount, underCount}));
    for (std::size_t place = 0; place < to.deform.size(); ++place) {
        const float top = place < posedCount ? to.deform[place] : 0.0F;
        const float below = place < fadedCount ? faded.deform[place] : 0.0F;
        const float rest = place < underCount ? under.deform[place] : 0.0F;
        const float blended = below + (top - below) * mix;
        to.deform[place] = rest + (blended - rest) * share;
    }
}

math::Vec4 Pose2D::getChannel(std::string_view track, std::string_view target) const {
    return channels[findChannel(track, target)];
}

void Pose2D::setChannelRest(std::string_view track, std::string_view target, math::Vec4 value) {
    channelRests[findChannel(track, target)] = value;
    ++revision;
}

std::size_t Pose2D::findChannel(std::string_view track, std::string_view target) const {
    const std::optional<std::size_t> channel = skeleton->findChannel(track, target);
    if (!channel) {
        throw std::invalid_argument(std::format("No clip of the skeleton keys the target \"{}\" of the track \"{}\".", target, track));
    }

    return *channel;
}

// Bones come after their parents in the skeleton, so one pass in order composes every world transform.
void Pose2D::composeWorldTransforms() {
    composeWorldTransforms(0, bones.size());
}

void Pose2D::composeWorldTransforms(std::size_t first, std::size_t end) {
    ++revision;
    const math::Transform2D root = math::Transform2D::compose(position, rotation, scale);
    for (std::size_t bone = first; bone < end; ++bone) {
        const BonePose& local = bones[bone];
        const math::Transform2D own = math::Transform2D::compose(local.position, local.rotation, local.scale);
        const std::optional<std::size_t> parent = skeleton->getBones()[bone].parent;
        worlds[bone] = (parent ? worlds[*parent] : root) * own;
    }
}

float Pose2D::worldAngleOf(std::size_t bone) const noexcept {
    return math::Math::atan2(worlds[bone].b, worlds[bone].a);
}

math::Transform2D Pose2D::getParentWorld(std::size_t bone) const noexcept {
    const std::optional<std::size_t> parent = skeleton->getBones()[bone].parent;
    return parent ? worlds[*parent] : math::Transform2D::compose(position, rotation, scale);
}

float Pose2D::getHandedness(const math::Transform2D& world) noexcept {
    return world.getDeterminant() < 0.0F ? -1.0F : 1.0F;
}

// The direction goes through the inverse of the parent, whose sign alone matters to an angle, so a mirrored parent mirrors the turn of the bone.
void Pose2D::aimBone(std::size_t bone, float worldAngle, float mix) {
    const math::Transform2D parentWorld = getParentWorld(bone);
    if (!parentWorld.isInvertible()) {
        return;
    }

    const math::Vec2 aim = math::Vec2::fromAngle(worldAngle) * getHandedness(parentWorld);
    const math::Vec2 local{parentWorld.d * aim.x - parentWorld.c * aim.y, parentWorld.a * aim.y - parentWorld.b * aim.x};
    const float wanted = local.getAngle() + (bones[bone].scale.x < 0.0F ? std::numbers::pi_v<float> : 0.0F);
    constexpr float kTurn = std::numbers::pi_v<float> * 2.0F;
    float delta = std::fmod(wanted - bones[bone].rotation, kTurn);
    if (delta > std::numbers::pi_v<float>) {
        delta -= kTurn;
    } else if (delta < -std::numbers::pi_v<float>) {
        delta += kTurn;
    }

    bones[bone].rotation += delta * mix;
}

// One bone points at the target, and two bones bend at the joint by the law of cosines so the end of the child reaches as near the target as their lengths allow. The joint of a mirrored character bends to the mirrored side.
void Pose2D::solveIk(std::size_t index) {
    const Skeleton2D::IkConstraint& constraint = skeleton->getIkConstraints()[index];
    const float mix = ikMixes[index];
    if (mix <= 0.0F) {
        return;
    }

    const math::Vec2 target = ikTargets[index].value_or(worlds[constraint.target].getTranslation());
    const std::size_t first = constraint.bones.front();
    const math::Vec2 origin = worlds[first].getTranslation();
    if (constraint.bones.size() == 1) {
        aimBone(first, (target - origin).getAngle(), mix);
        composeWorldTransforms();
        return;
    }

    const std::size_t second = constraint.bones[1];
    const math::Vec2 joint = worlds[second].getTranslation();
    const float upper = (joint - origin).getLength();
    const float lower = skeleton->getBones()[second].length * math::Vec2{worlds[second].a, worlds[second].b}.getLength();
    const float reach = std::clamp((target - origin).getLength(), std::fabs(upper - lower), upper + lower);
    const float cosine = upper > 0.0F && reach > 0.0F ? std::clamp((upper * upper + reach * reach - lower * lower) / (2.0F * upper * reach), -1.0F, 1.0F) : 1.0F;
    const float bend = math::Math::acos(cosine) * (ikBends[index] ? 1.0F : -1.0F) * getHandedness(worlds[first]);
    const float toTarget = (target - origin).getAngle();

    // The child points from where the parent puts the joint toward the target, measured from the joint the parent ends at.
    const float jointAngle = (joint - origin).isZero() ? worldAngleOf(first) : (joint - origin).getAngle();
    aimBone(first, worldAngleOf(first) + (toTarget - bend) - jointAngle, mix);
    composeWorldTransforms();
    aimBone(second, (target - worlds[second].getTranslation()).getAngle(), mix);
    composeWorldTransforms();
}

void Pose2D::solveTransform(const Skeleton2D::TransformConstraint& constraint) {
    const math::Transform2D& target = worlds[constraint.target];
    for (const std::size_t bone : constraint.bones) {
        if (constraint.rotateMix > 0.0F) {
            aimBone(bone, worldAngleOf(constraint.target) + constraint.rotation * getHandedness(target), constraint.rotateMix);
        }

        // A parent scaled to nothing has no place inside it for the target, so the bone keeps its position until the parent grows again.
        const math::Transform2D parentWorld = getParentWorld(bone);
        if (constraint.translateMix > 0.0F && parentWorld.isInvertible()) {
            const math::Vec2 wanted = parentWorld.getInverse().apply(target.apply(constraint.offset));
            bones[bone].position += (wanted - bones[bone].position) * constraint.translateMix;
        }

        composeWorldTransforms();
    }
}

void Pose2D::computeWorldTransforms() {
    composeWorldTransforms();
    for (std::size_t constraint = 0; constraint < ikMixes.size(); ++constraint) {
        solveIk(constraint);
    }

    for (const Skeleton2D::TransformConstraint& constraint : skeleton->getTransformConstraints()) {
        solveTransform(constraint);
    }
}

std::optional<math::Vec2> Pose2D::getPoint(std::string_view slot) const {
    const std::optional<std::size_t> found = skeleton->findSlot(slot);
    if (!found) {
        throw std::invalid_argument("The skeleton has no slot \"" + std::string(slot) + "\".");
    }

    const Skeleton2D::Attachment* attachment = slots[*found].attachment;
    if (attachment == nullptr || attachment->kind != Skeleton2D::Attachment::Kind::Point) {
        return std::nullopt;
    }

    return worlds[skeleton->getSlots()[*found].bone].apply(attachment->position);
}

} // namespace haylen::animation2d
