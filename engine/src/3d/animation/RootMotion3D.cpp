#include "3d/animation/RootMotion3D.hpp"

#include <array>
#include <span>

#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::animation3d {

RootMotion3D::RootMotion3D(const Skeleton3D& skeleton, std::size_t rootBone, const Animator3D::RootMotion& rootMotion) : settings(rootMotion), bone(rootBone) {
    const std::span<const Skeleton3D::Bone> bones = skeleton.getBones();
    rest = bones[bone].rest;

    // The parents come before their bones, so the chain from the bone up composes from the top down.
    for (std::optional<std::size_t> above = bones[bone].parent; above; above = bones[*above].parent) {
        parent = bones[*above].rest * parent;
    }

    heading = rest.rotation.getInverse().rotate(parent.applyInverseVector(math::Vec3::forward()));
    up = parent.rotation.getInverse().rotate(math::Vec3::up());
}

void RootMotion3D::bind(const Clip3D& clip, Binding& binding) const {
    binding.position.reset();
    binding.rotation.reset();
    binding.start = {.position = rest.position, .rotation = rest.rotation};
    binding.end = binding.start;

    const std::span<const Track3D> tracks = clip.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        if (track.getTarget() != settings.bone) {
            continue;
        }

        const bool moves = track.getProperty() == "position" && track.getType() == Track3D::Type::Vec3;
        const bool turns = track.getProperty() == "rotation" && track.getType() == Track3D::Type::Quat;
        if (!moves && !turns) {
            continue;
        }

        std::array<float, 4> first{};
        std::array<float, 4> last{};
        std::size_t cursor = 0;
        track.sample(0.0F, std::span(first).first(track.getComponentCount()), cursor);
        track.sample(clip.getDuration(), std::span(last).first(track.getComponentCount()), cursor);
        if (moves) {
            binding.position = clip.getValueOffset(index);
            binding.start.position = {first[0], first[1], first[2]};
            binding.end.position = {last[0], last[1], last[2]};
        } else {
            binding.rotation = clip.getValueOffset(index);
            binding.start.rotation = math::Quat{.x = first[0], .y = first[1], .z = first[2], .w = first[3]}.getNormalized();
            binding.end.rotation = math::Quat{.x = last[0], .y = last[1], .z = last[2], .w = last[3]}.getNormalized();
        }
    }
}

void RootMotion3D::capture(Binding& binding, const ClipPlayer3D& player) const {
    binding.before = read(binding, player.getValues());
}

// A clip that loops jumps back from its end to its start at every wrap, so its motion runs to the end, through the whole passes and on from the start, and backward the other way.
RootMotion3D::Step RootMotion3D::measure(const Binding& binding, const ClipPlayer3D& player) const {
    const Sample now = read(binding, player.getValues());
    const double wraps = player.getLoop() == animation::Loop::Loop ? player.getWraps() : 0.0;
    if (wraps == 0.0) {
        return segment(binding.before, now);
    }

    if (wraps > 0.0) {
        const Step passes = repeat(segment(binding.start, binding.end), wraps - 1.0);
        return compose(compose(segment(binding.before, binding.end), passes), segment(binding.start, now));
    }

    const Step passes = repeat(segment(binding.end, binding.start), -wraps - 1.0);
    return compose(compose(segment(binding.before, binding.start), passes), segment(binding.end, now));
}

void RootMotion3D::pin(math::Transform3D& local) const {
    if (settings.rotation) {
        const float turn = headingOf(local.rotation);
        local.rotation = (math::Quat::fromAxisAngle(up, -turn) * local.rotation).getNormalized();
    }

    const math::Vec3 moved = parent.applyVector(local.position - rest.position);
    const math::Vec3 kept{0.0F, settings.vertical ? 0.0F : moved.y, 0.0F};
    local.position = rest.position + parent.applyInverseVector(kept);
}

RootMotion3D::Step RootMotion3D::compose(const Step& first, const Step& second) noexcept {
    const math::Vec3 turned = math::Quat::fromAxisAngle(math::Vec3::up(), first.turn).rotate(second.position);
    return {.position = first.position + turned, .turn = first.turn + second.turn};
}

RootMotion3D::Step RootMotion3D::mix(const Step& from, const Step& to, float share) noexcept {
    return {.position = math::Vec3::lerp(from.position, to.position, share), .turn = from.turn + (to.turn - from.turn) * share};
}

RootMotion3D::Sample RootMotion3D::read(const Binding& binding, std::span<const float> values) const noexcept {
    Sample sample{.position = rest.position, .rotation = rest.rotation};
    if (binding.position) {
        const float* value = values.data() + *binding.position;
        sample.position = {value[0], value[1], value[2]};
    }
    if (binding.rotation) {
        const float* value = values.data() + *binding.rotation;
        sample.rotation = math::Quat{.x = value[0], .y = value[1], .z = value[2], .w = value[3]}.getNormalized();
    }

    return sample;
}

// The move of a segment turns back by the heading the bone had at its start, since the pose keeps the bone at the heading of its rest while the node takes the turn.
RootMotion3D::Step RootMotion3D::segment(const Sample& from, const Sample& to) const noexcept {
    const math::Vec3 moved = parent.applyVector(to.position - from.position);
    const math::Vec3 position{moved.x, settings.vertical ? moved.y : 0.0F, moved.z};
    if (!settings.rotation) {
        return {.position = position};
    }

    const float start = headingOf(from.rotation);
    const float turn = math::Math::wrapAngle(headingOf(to.rotation) - start);
    return {.position = math::Quat::fromAxisAngle(math::Vec3::up(), -start).rotate(position), .turn = turn};
}

float RootMotion3D::headingOf(const math::Quat& rotation) const noexcept {
    const math::Vec3 facing = parent.applyVector(rotation.rotate(heading));
    return math::Math::atan2(-facing.x, -facing.z);
}

// The moves of the passes turn by the turn of a pass each, so their sum across the ground is a geometric series of turns, which keeps any count of passes one sum.
RootMotion3D::Step RootMotion3D::repeat(const Step& pass, double count) noexcept {
    if (count <= 0.0) {
        return {};
    }

    const auto times = static_cast<float>(count);
    const float turn = pass.turn * times;
    const float height = pass.position.y * times;
    if (pass.turn == 0.0F) {
        return {.position = {pass.position.x * times, height, pass.position.z * times}, .turn = turn};
    }

    const float spread = math::Math::sin(turn * 0.5F) / math::Math::sin(pass.turn * 0.5F);
    const float middle = pass.turn * (times - 1.0F) * 0.5F;
    const float cosines = spread * math::Math::cos(middle);
    const float sines = spread * math::Math::sin(middle);
    const math::Vec3 position{pass.position.x * cosines + pass.position.z * sines, height, pass.position.z * cosines - pass.position.x * sines};
    return {.position = position, .turn = turn};
}

} // namespace haylen::animation3d
