#include "haylen/2d/animation/Clip2D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <stdexcept>

#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::animation2d {

// The reader of skeletons gives a key no cubic spline, which only the tangents of glTF keys describe, so every other key eases in a straight line.
float Clip2D::Curve::apply(float t) const noexcept {
    if (interpolation == animation::Interpolation::Step) {
        return 0.0F;
    }

    if (interpolation == animation::Interpolation::Bezier) {
        return math::Easing::cubicBezier(t, bezier[0], bezier[1], bezier[2], bezier[3]);
    }

    return math::Easing::apply(easing, t);
}

std::pair<std::size_t, float> Clip2D::locate(const std::vector<Key>& keys, float time) noexcept {
    const auto next = std::ranges::upper_bound(keys, time, {}, &Key::time);
    if (next == keys.begin()) {
        return {0, 0.0F};
    }

    const auto index = static_cast<std::size_t>(next - keys.begin()) - 1;
    if (next == keys.end()) {
        return {index, 0.0F};
    }

    const float span = next->time - keys[index].time;
    return {index, keys[index].curve.apply(span > 0.0F ? (time - keys[index].time) / span : 0.0F)};
}

// A track of a bone takes the share of its bone, a track of a slot the share of its slot and a track of a constraint the share of its constraint, while the targets of plugins belong to no bone and take the share of the channels.
float Clip2D::getShare(const Track& track, const BoneMask2D& mask) noexcept {
    switch (track.property) {
    case Property::Rotate:
    case Property::Translate:
    case Property::Scale:
        return mask.getBoneShare(track.target);
    case Property::Color:
    case Property::Attachment:
    case Property::Deform:
        return mask.getSlotShare(track.target);
    case Property::IkMix:
        return mask.getIkShare(track.target);
    case Property::Channel:
        return mask.getChannelShare();
    }

    return 0.0F;
}

// Angles mix the short way around the circle.
float Clip2D::mixAngle(float from, float to, float alpha) noexcept {
    constexpr float kTurn = std::numbers::pi_v<float> * 2.0F;
    float delta = std::fmod(to - from, kTurn);
    if (delta > std::numbers::pi_v<float>) {
        delta -= kTurn;
    } else if (delta < -std::numbers::pi_v<float>) {
        delta += kTurn;
    }

    return from + delta * alpha;
}

// A ratio raised to the share grows a scale evenly, and a mirrored axis, a ratio below zero, flips from half the share on, since no scale lies between a side and its mirror.
float Clip2D::growScale(float ratio, float share) noexcept {
    const float grown = math::Math::pow(std::abs(ratio), share);
    return ratio < 0.0F && share >= 0.5F ? -grown : grown;
}

void Clip2D::requireMask(const Pose2D& pose, const BoneMask2D& mask) const {
    if (!mask.isEmpty() && mask.getSkeleton() != pose.skeleton) {
        throw std::invalid_argument(std::format("The bone mask that samples the clip \"{}\" weighs the bones of another skeleton than the pose. Make the mask for the skeleton of the pose.", name));
    }
}

void Clip2D::sample(Pose2D& pose, float time, float weight, const BoneMask2D& mask) const {
    requireMask(pose, mask);
    ++pose.revision;
    const float at = duration > 0.0F ? std::clamp(time, 0.0F, duration) : 0.0F;
    const Skeleton2D& skeleton = *pose.skeleton;

    for (const Track& track : tracks) {
        const float trackWeight = weight * getShare(track, mask);
        if (track.keys.empty() || trackWeight <= 0.0F) {
            continue;
        }

        const bool switches = trackWeight >= 0.5F;
        const auto [index, share] = locate(track.keys, at);
        const Key& key = track.keys[index];
        const Key& next = track.keys[std::min(index + 1, track.keys.size() - 1)];
        const auto value = [&key, &next, share](std::size_t component) { return key.values[component] + (next.values[component] - key.values[component]) * share; };

        switch (track.property) {
        case Property::Rotate: {
            Pose2D::BonePose& bone = pose.bones[track.target];
            bone.rotation = mixAngle(bone.rotation, skeleton.getBones()[track.target].rotation + value(0), trackWeight);
            break;
        }
        case Property::Translate: {
            Pose2D::BonePose& bone = pose.bones[track.target];
            const math::Vec2 keyed = skeleton.getBones()[track.target].position + math::Vec2{value(0), value(1)};
            bone.position += (keyed - bone.position) * trackWeight;
            break;
        }
        case Property::Scale: {
            Pose2D::BonePose& bone = pose.bones[track.target];
            const math::Vec2 keyed = skeleton.getBones()[track.target].scale * math::Vec2{value(0), value(1)};
            bone.scale += (keyed - bone.scale) * trackWeight;
            break;
        }
        case Property::Color: {
            math::Color& slot = pose.slots[track.target].color;
            slot = math::Color::lerp(slot, {value(0), value(1), value(2), value(3)}, trackWeight);
            break;
        }
        case Property::Attachment:
            if (switches) {
                const std::string& attachment = track.names[index];
                pose.showAttachment(track.target, attachment.empty() ? nullptr : skeleton.findAttachment(pose.skin, track.target, attachment));
            }

            break;
        case Property::Deform: {
            Pose2D::SlotPose& slot = pose.slots[track.target];
            if (slot.attachment == nullptr || slot.attachment->name != track.attachment) {
                break;
            }

            const std::vector<float>& from = track.offsets[index];
            const std::vector<float>& to = track.offsets[std::min(index + 1, track.offsets.size() - 1)];
            slot.deform.resize(from.size(), 0.0F);

            for (std::size_t place = 0; place < from.size(); ++place) {
                const float keyed = from[place] + (to[place] - from[place]) * share;
                slot.deform[place] += (keyed - slot.deform[place]) * trackWeight;
            }

            break;
        }
        case Property::Channel: {
            math::Vec4& channel = pose.channels[track.target];
            const math::Vec4 keyed{value(0), value(1), value(2), value(3)};
            channel = channel + (keyed - channel) * trackWeight;
            break;
        }
        case Property::IkMix:
            pose.ikMixes[track.target] += (value(0) - pose.ikMixes[track.target]) * trackWeight;
            if (switches) {
                pose.ikBends[track.target] = key.values[1] != 0.0F;
            }

            break;
        }
    }

    if (weight * mask.getChannelShare() >= 0.5F && !drawOrder.empty()) {
        const auto next = std::ranges::upper_bound(drawOrder, at, {}, &DrawOrderKey::time);
        if (next != drawOrder.begin()) {
            pose.drawOrder = (next - 1)->order;
        }
    }
}

// The turns, moves and scales of a 2D clip are differences from the rest pose already, and so are the offsets of its deforms, so only the mixes of inverse kinematics and the values of channels take their rest away.
void Clip2D::sampleAdditive(Pose2D& pose, float time, float weight, const BoneMask2D& mask) const {
    requireMask(pose, mask);
    ++pose.revision;
    const float at = duration > 0.0F ? std::clamp(time, 0.0F, duration) : 0.0F;

    for (const Track& track : tracks) {
        const float trackWeight = weight * getShare(track, mask);
        if (track.keys.empty() || trackWeight <= 0.0F) {
            continue;
        }

        const auto [index, share] = locate(track.keys, at);
        const Key& key = track.keys[index];
        const Key& next = track.keys[std::min(index + 1, track.keys.size() - 1)];
        const auto value = [&key, &next, share](std::size_t component) { return key.values[component] + (next.values[component] - key.values[component]) * share; };

        switch (track.property) {
        case Property::Rotate:
            pose.bones[track.target].rotation += value(0) * trackWeight;
            break;
        case Property::Translate:
            pose.bones[track.target].position += math::Vec2{value(0), value(1)} * trackWeight;
            break;
        case Property::Scale: {
            math::Vec2& scale = pose.bones[track.target].scale;
            scale *= math::Vec2{growScale(value(0), trackWeight), growScale(value(1), trackWeight)};
            break;
        }
        case Property::Deform: {
            Pose2D::SlotPose& slot = pose.slots[track.target];
            if (slot.attachment == nullptr || slot.attachment->name != track.attachment) {
                break;
            }

            const std::vector<float>& from = track.offsets[index];
            const std::vector<float>& to = track.offsets[std::min(index + 1, track.offsets.size() - 1)];
            slot.deform.resize(from.size(), 0.0F);

            for (std::size_t place = 0; place < from.size(); ++place) {
                slot.deform[place] += (from[place] + (to[place] - from[place]) * share) * trackWeight;
            }

            break;
        }
        case Property::Channel:
            pose.channels[track.target] = pose.channels[track.target] + ((math::Vec4{value(0), value(1), value(2), value(3)} - pose.channelRests[track.target]) * trackWeight);
            break;
        case Property::IkMix:
            pose.ikMixes[track.target] += (value(0) - pose.ikRestMixes[track.target]) * trackWeight;
            break;
        case Property::Color:
        case Property::Attachment:
            break;
        }
    }
}

} // namespace haylen::animation2d
