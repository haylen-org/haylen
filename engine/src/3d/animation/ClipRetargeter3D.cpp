#include "3d/animation/ClipRetargeter3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::animation3d {

using enum Humanoid3D::Bone;

ClipRetargeter3D::ClipRetargeter3D(const Clip3D& retargetedClip, const BoneMap3D& sourceMap, const BoneMap3D& targetMap, const Clip3D::Retargeting& options) : clip(retargetedClip), from(sourceMap), to(targetMap), framesPerSecond(options.framesPerSecond), source(measure(sourceMap)), target(measure(targetMap)) {
    if (!std::isfinite(framesPerSecond) || framesPerSecond <= 0.0F) {
        throw std::invalid_argument(std::format("Retargeting the clip \"{}\" needs a number of frames per second above 0, not {}.", clip.getName(), framesPerSecond));
    }

    bind(options.ignoredBones);
    before = (target.frame * source.frame.getInverse()).getNormalized();
    ratio = target.height / source.height;
    drive();
}

ClipRetargeter3D::Aim ClipRetargeter3D::getAim(Humanoid3D::Bone humanoid) noexcept {
    const math::Vec3 up{0.0F, 1.0F, 0.0F};
    const math::Vec3 down{0.0F, -1.0F, 0.0F};
    const math::Vec3 left{1.0F, 0.0F, 0.0F};
    const math::Vec3 right{-1.0F, 0.0F, 0.0F};
    const math::Vec3 ahead{0.0F, 0.0F, 1.0F};

    switch (humanoid) {
    case Hips:
        return {.direction = up, .toward = {Spine}};
    case Spine:
        return {.direction = up, .toward = {Chest, UpperChest, Neck, Head}};
    case Chest:
        return {.direction = up, .toward = {UpperChest, Neck, Head}};
    case UpperChest:
        return {.direction = up, .toward = {Neck, Head}};
    case Neck:
        return {.direction = up, .toward = {Head}};
    case LeftUpperLeg:
        return {.direction = down, .toward = {LeftLowerLeg}};
    case LeftLowerLeg:
        return {.direction = down, .toward = {LeftFoot}};
    case LeftFoot:
        return {.direction = ahead, .toward = {LeftToes}};
    case RightUpperLeg:
        return {.direction = down, .toward = {RightLowerLeg}};
    case RightLowerLeg:
        return {.direction = down, .toward = {RightFoot}};
    case RightFoot:
        return {.direction = ahead, .toward = {RightToes}};
    case LeftShoulder:
        return {.direction = left, .toward = {LeftUpperArm}};
    case LeftUpperArm:
        return {.direction = left, .toward = {LeftLowerArm}};
    case LeftLowerArm:
        return {.direction = left, .toward = {LeftHand}};
    case LeftHand:
        return {.direction = left, .toward = {LeftMiddleProximal}};
    case LeftIndexProximal:
        return {.direction = left, .toward = {LeftIndexIntermediate}};
    case LeftIndexIntermediate:
        return {.direction = left, .toward = {LeftIndexDistal}};
    case LeftMiddleProximal:
        return {.direction = left, .toward = {LeftMiddleIntermediate}};
    case LeftMiddleIntermediate:
        return {.direction = left, .toward = {LeftMiddleDistal}};
    case LeftRingProximal:
        return {.direction = left, .toward = {LeftRingIntermediate}};
    case LeftRingIntermediate:
        return {.direction = left, .toward = {LeftRingDistal}};
    case LeftLittleProximal:
        return {.direction = left, .toward = {LeftLittleIntermediate}};
    case LeftLittleIntermediate:
        return {.direction = left, .toward = {LeftLittleDistal}};
    case RightShoulder:
        return {.direction = right, .toward = {RightUpperArm}};
    case RightUpperArm:
        return {.direction = right, .toward = {RightLowerArm}};
    case RightLowerArm:
        return {.direction = right, .toward = {RightHand}};
    case RightHand:
        return {.direction = right, .toward = {RightMiddleProximal}};
    case RightIndexProximal:
        return {.direction = right, .toward = {RightIndexIntermediate}};
    case RightIndexIntermediate:
        return {.direction = right, .toward = {RightIndexDistal}};
    case RightMiddleProximal:
        return {.direction = right, .toward = {RightMiddleIntermediate}};
    case RightMiddleIntermediate:
        return {.direction = right, .toward = {RightMiddleDistal}};
    case RightRingProximal:
        return {.direction = right, .toward = {RightRingIntermediate}};
    case RightRingIntermediate:
        return {.direction = right, .toward = {RightRingDistal}};
    case RightLittleProximal:
        return {.direction = right, .toward = {RightLittleIntermediate}};
    case RightLittleIntermediate:
        return {.direction = right, .toward = {RightLittleDistal}};
    default:
        return {};
    }
}

std::optional<ClipRetargeter3D::Part> ClipRetargeter3D::findPart(std::string_view property) noexcept {
    if (property == "position") {
        return Part::Position;
    }
    if (property == "rotation") {
        return Part::Rotation;
    }
    if (property == "scale") {
        return Part::Scale;
    }

    return std::nullopt;
}

// The space of the body stands on the rest pose: up from the hips to the head, to the left from the right leg to the left leg, and ahead across the two.
ClipRetargeter3D::Body ClipRetargeter3D::measure(const BoneMap3D& map) {
    const Skeleton3D& skeleton = map.getSkeleton();
    std::vector<math::Transform3D> local;
    local.reserve(skeleton.getBoneCount());
    for (const Skeleton3D::Bone& bone : skeleton.getBones()) {
        local.push_back(bone.rest);
    }

    Body body;
    body.rest.resize(skeleton.getBoneCount());
    place(skeleton, local, body.rest);

    const math::Vec3 hips = getPlace(map, body, Hips);
    const math::Vec3 rise = getPlace(map, body, Head) - hips;
    const math::Vec3 spread = getPlace(map, body, LeftUpperLeg) - getPlace(map, body, RightUpperLeg);
    constexpr float kShortest = 1e-6F;
    if (rise.getLength() <= kShortest) {
        throw std::invalid_argument("The skeleton of a bone map has its head at its hips, so its body has no up to retarget by.");
    }

    const math::Vec3 up = rise.getNormalized();
    const math::Vec3 side = spread - up * math::Vec3::dot(spread, up);
    if (side.getLength() <= kShortest) {
        throw std::invalid_argument("The skeleton of a bone map has its legs in a line with its spine, so its body has no sides to retarget by.");
    }

    const math::Vec3 left = side.getNormalized();
    const math::Vec3 ahead = math::Vec3::cross(left, up);
    body.frame = math::Quat::fromMatrix(math::Mat3::fromColumns(left, up, ahead));

    const math::Vec3 feet = (getPlace(map, body, LeftFoot) + getPlace(map, body, RightFoot)) * 0.5F;
    body.height = math::Vec3::dot(hips - feet, up);
    if (body.height <= kShortest) {
        throw std::invalid_argument("The skeleton of a bone map has its feet at or above its hips, so the motion of the hips has no height to scale by.");
    }

    return body;
}

math::Vec3 ClipRetargeter3D::getPlace(const BoneMap3D& map, const Body& body, Humanoid3D::Bone humanoid) {
    return body.rest[*map.findBone(humanoid)].position;
}

void ClipRetargeter3D::place(const Skeleton3D& skeleton, std::span<const math::Transform3D> local, std::span<math::Transform3D> model) {
    const std::span<const Skeleton3D::Bone> bones = skeleton.getBones();
    for (std::size_t index = 0; index < bones.size(); ++index) {
        const std::optional<std::size_t> parent = bones[index].parent;
        model[index] = parent ? model[*parent] * local[index] : local[index];
    }
}

// Every track that moves a bone of the skeleton of the clip must reach the other skeleton through the maps, so nothing that the clip moves is lost without a word.
void ClipRetargeter3D::bind(std::span<const std::string> ignoredBones) {
    const Skeleton3D& skeleton = from.getSkeleton();
    ignored.assign(skeleton.getBoneCount(), false);
    for (const std::string& name : ignoredBones) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The bone \"{}\" of \"ignoredBones\" is not a bone of the skeleton of the clip \"{}\".", name, clip.getName()));
        }

        ignored[*bone] = true;
    }

    const std::span<const Track3D> tracks = clip.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::optional<std::size_t> bone = skeleton.findBone(track.getTarget());
        const std::optional<Part> part = findPart(track.getProperty());
        if (!bone || !part) {
            kept.push_back(index);
            continue;
        }
        if (ignored[*bone]) {
            continue;
        }

        const Track3D::Type expected = *part == Part::Rotation ? Track3D::Type::Quat : Track3D::Type::Vec3;
        if (track.getType() != expected) {
            throw std::invalid_argument(std::format("The clip \"{}\" holds {} as a \"{}\" track, while a bone takes a \"{}\" track there.", clip.getName(), track.describe(), core::EnumNames<Track3D::Type>::name(track.getType()), core::EnumNames<Track3D::Type>::name(expected)));
        }

        const std::optional<Humanoid3D::Bone> humanoid = from.findHumanoid(*bone);
        if (!humanoid && !isAboveHips(*bone)) {
            throw std::invalid_argument(std::format("The clip \"{}\" moves the bone \"{}\", which the bone map of its skeleton leaves out. Map it to a bone of the profile, or leave it out with \"ignoredBones\".", clip.getName(), track.getTarget()));
        }
        if (humanoid && !to.findBone(*humanoid) && !to.hasBoneBelow(*humanoid)) {
            throw std::invalid_argument(std::format("The clip \"{}\" moves \"{}\" with the bone \"{}\", which the bone map of the other skeleton lacks. Map it there, or leave the bone out with \"ignoredBones\".", clip.getName(), core::EnumNames<Humanoid3D::Bone>::name(*humanoid), track.getTarget()));
        }

        bindings.push_back({.track = index, .bone = *bone, .part = *part});
    }
}

// Each bone of the target that both maps give follows its bone of the source, in the order of the bones of the target, so every bone finds its parent placed.
void ClipRetargeter3D::drive() {
    const std::span<const Skeleton3D::Bone> sourceBones = from.getSkeleton().getBones();
    const std::size_t count = to.getSkeleton().getBoneCount();
    for (std::size_t bone = 0; bone < count; ++bone) {
        const std::optional<Humanoid3D::Bone> humanoid = to.findHumanoid(bone);
        const std::optional<std::size_t> sourceBone = humanoid ? from.findBone(*humanoid) : std::nullopt;
        if (!sourceBone || ignored[*sourceBone]) {
            continue;
        }

        // The turn of a bone of the target is the turn of its bone of the source from the pose of the profile, carried into the space of the body of the target and applied to the pose of the profile of the target.
        const math::Quat sourceRest = correct(from, source, *humanoid) * source.rest[*sourceBone].rotation;
        const math::Quat targetRest = correct(to, target, *humanoid) * target.rest[bone].rotation;
        const math::Quat after = sourceRest.getInverse() * source.frame * target.frame.getInverse() * targetRest;

        const auto scaled = std::ranges::find_if(bindings, [&sourceBone](const Binding& binding) { return binding.bone == *sourceBone && binding.part == Part::Scale; });
        std::optional<std::size_t> scale;
        if (scaled != bindings.end()) {
            const math::Vec3 restScale = sourceBones[*sourceBone].rest.scale;
            if (restScale.x == 0.0F || restScale.y == 0.0F || restScale.z == 0.0F) {
                throw std::invalid_argument(std::format("The clip \"{}\" scales the bone \"{}\", whose rest scale is 0 on an axis, so its scale has no ratio to carry over.", clip.getName(), sourceBones[*sourceBone].name));
            }

            scale = scaled->track;
        }

        driven.push_back({.bone = bone, .source = *sourceBone, .after = after.getNormalized(), .hips = *humanoid == Hips, .scale = scale});
    }
}

// The turn in the space of the skeleton that brings a bone of the rest pose to the direction of the profile, while the bone that it points to is one that both maps give, so both skeletons measure from the same pose.
math::Quat ClipRetargeter3D::correct(const BoneMap3D& map, const Body& body, Humanoid3D::Bone humanoid) const {
    const Aim aim = getAim(humanoid);
    if (!aim.direction) {
        return math::Quat::identity();
    }

    for (const std::optional<Humanoid3D::Bone>& toward : aim.toward) {
        if (!toward) {
            break;
        }
        if (!from.findBone(*toward) || !to.findBone(*toward)) {
            continue;
        }

        const math::Vec3 reach = getPlace(map, body, *toward) - getPlace(map, body, humanoid);
        if (reach.getLength() <= 1e-6F) {
            return math::Quat::identity();
        }

        return math::Quat::between(reach.getNormalized(), body.frame.rotate(*aim.direction));
    }

    return math::Quat::identity();
}

bool ClipRetargeter3D::isAboveHips(std::size_t bone) const noexcept {
    const std::span<const Skeleton3D::Bone> bones = from.getSkeleton().getBones();
    std::optional<std::size_t> walk = bones[*from.findBone(Hips)].parent;
    while (walk) {
        if (*walk == bone) {
            return true;
        }

        walk = bones[*walk].parent;
    }

    return false;
}

// The keys fall at the rate of the options from the start, and the last one at the end of the clip.
std::vector<float> ClipRetargeter3D::getTimes() const {
    const double duration = clip.getDuration();
    const double frames = std::floor(duration * framesPerSecond);
    if (frames + 2.0 > static_cast<double>(Track3D::kMaxKeys)) {
        throw std::invalid_argument(std::format("Retargeting the clip \"{}\" at {} frames per second makes more than the {} keys that a track holds. Pick a lower rate.", clip.getName(), framesPerSecond, Track3D::kMaxKeys));
    }

    // A frame that the rounding of floats puts on the end of the clip is its end.
    std::vector<float> times;
    times.reserve(static_cast<std::size_t>(frames) + 2);
    for (std::size_t frame = 0; frame <= static_cast<std::size_t>(frames); ++frame) {
        const float time = static_cast<float>(static_cast<double>(frame) / framesPerSecond);
        if (time < clip.getDuration()) {
            times.push_back(time);
        }
    }

    times.push_back(clip.getDuration());
    return times;
}

void ClipRetargeter3D::sample(float time, std::span<math::Transform3D> local, std::span<std::size_t> cursors, std::span<float> values) const {
    const std::span<const Skeleton3D::Bone> bones = from.getSkeleton().getBones();
    for (std::size_t index = 0; index < bones.size(); ++index) {
        local[index] = bones[index].rest;
    }

    const std::span<const Track3D> tracks = clip.getTracks();
    for (std::size_t index = 0; index < bindings.size(); ++index) {
        const Binding& binding = bindings[index];
        const Track3D& track = tracks[binding.track];
        const std::span<float> value = values.first(track.getComponentCount());
        track.sample(time, value, cursors[index]);

        math::Transform3D& transform = local[binding.bone];
        switch (binding.part) {
        case Part::Position:
            transform.position = {value[0], value[1], value[2]};
            break;
        case Part::Rotation:
            transform.rotation = math::Quat{value[0], value[1], value[2], value[3]}.getNormalized();
            break;
        case Part::Scale:
            transform.scale = {value[0], value[1], value[2]};
            break;
        }
    }
}

Clip3D ClipRetargeter3D::retarget() const {
    const std::vector<float> times = getTimes();
    const Skeleton3D& sourceSkeleton = from.getSkeleton();
    const std::span<const Skeleton3D::Bone> targetBones = to.getSkeleton().getBones();
    std::vector<math::Transform3D> sourceLocal(sourceSkeleton.getBoneCount());
    std::vector<math::Transform3D> sourceModel(sourceSkeleton.getBoneCount());
    std::vector<math::Transform3D> targetModel(targetBones.size());
    std::vector<std::size_t> cursors(bindings.size(), 0);
    std::array<float, 4> values{};
    std::vector<std::vector<float>> rotations(driven.size());
    std::vector<std::vector<float>> positions(driven.size());
    std::vector<std::vector<float>> scales(driven.size());

    for (const float time : times) {
        sample(time, sourceLocal, cursors, values);
        place(sourceSkeleton, sourceLocal, sourceModel);

        std::size_t next = 0;
        for (std::size_t bone = 0; bone < targetBones.size(); ++bone) {
            const std::optional<std::size_t> parent = targetBones[bone].parent;
            const math::Transform3D parentModel = parent ? targetModel[*parent] : math::Transform3D::identity();
            math::Transform3D local = targetBones[bone].rest;
            if (next < driven.size() && driven[next].bone == bone) {
                const Driven& follower = driven[next];
                const math::Quat turn = before * sourceModel[follower.source].rotation * follower.after;
                math::Quat localTurn = (parentModel.rotation.getInverse() * turn).getNormalized();
                std::vector<float>& turns = rotations[next];
                if (!turns.empty() && math::Quat::dot(math::Quat{turns[turns.size() - 4], turns[turns.size() - 3], turns[turns.size() - 2], turns.back()}, localTurn) < 0.0F) {
                    localTurn = math::Quat{-localTurn.x, -localTurn.y, -localTurn.z, -localTurn.w};
                }

                local.rotation = localTurn;
                turns.insert(turns.end(), {localTurn.x, localTurn.y, localTurn.z, localTurn.w});

                if (follower.hips) {
                    const math::Vec3 moved = sourceModel[follower.source].position - source.rest[follower.source].position;
                    const math::Vec3 placed = target.rest[bone].position + before.rotate(moved * ratio);
                    local.position = parent ? parentModel.applyInverse(placed) : placed;
                    positions[next].insert(positions[next].end(), {local.position.x, local.position.y, local.position.z});
                }
                if (follower.scale) {
                    local.scale = targetBones[bone].rest.scale * sourceLocal[follower.source].scale / sourceSkeleton.getBones()[follower.source].rest.scale;
                    scales[next].insert(scales[next].end(), {local.scale.x, local.scale.y, local.scale.z});
                }

                ++next;
            }

            targetModel[bone] = parent ? parentModel * local : local;
        }
    }

    std::vector<Track3D> tracks;
    for (std::size_t index = 0; index < driven.size(); ++index) {
        const Driven& follower = driven[index];
        const std::string& name = targetBones[follower.bone].name;
        tracks.emplace_back(Track3D::Description{.target = name, .property = "rotation", .type = Track3D::Type::Quat, .times = times, .values = std::move(rotations[index])});
        if (follower.hips) {
            tracks.emplace_back(Track3D::Description{.target = name, .property = "position", .type = Track3D::Type::Vec3, .times = times, .values = std::move(positions[index])});
        }
        if (follower.scale) {
            tracks.emplace_back(Track3D::Description{.target = name, .property = "scale", .type = Track3D::Type::Vec3, .times = times, .values = std::move(scales[index])});
        }
    }

    for (const std::size_t index : kept) {
        tracks.push_back(clip.getTracks()[index]);
    }

    const std::span<const animation::Event> events = clip.getEvents();
    return Clip3D({.name = clip.getName(), .tracks = std::move(tracks), .events = {events.begin(), events.end()}, .duration = clip.getDuration()});
}

} // namespace haylen::animation3d
