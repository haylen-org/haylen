#include "haylen/3d/animation/PoseSampler3D.hpp"

#include <array>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/animation/PoseBlend3D.hpp"

namespace haylen::animation3d {

PoseSampler3D::PoseSampler3D(std::shared_ptr<const Clip3D> sampled, std::shared_ptr<const Skeleton3D> posed) : clip(std::move(sampled)), skeleton(std::move(posed)) {
    if (!clip || !skeleton) {
        throw std::invalid_argument("A pose sampler needs a clip and the skeleton it poses.");
    }

    const std::span<const Track3D> tracks = clip->getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::optional<std::size_t> bone = skeleton->findBone(track.getTarget());
        if (!bone) {
            continue;
        }

        const std::string& property = track.getProperty();
        Part part = Part::Position;
        Track3D::Type expected = Track3D::Type::Vec3;
        if (property == "rotation") {
            part = Part::Rotation;
            expected = Track3D::Type::Quat;
        } else if (property == "scale") {
            part = Part::Scale;
        } else if (property != "position") {
            continue;
        }

        if (track.getType() != expected) {
            std::string message = std::format("{} of the clip \"{}\" holds {} values, while the {} of a bone takes {} values.", track.describe(), clip->getName(), core::EnumNames<Track3D::Type>::name(track.getType()), property, core::EnumNames<Track3D::Type>::name(expected));
            message.front() = 'T';
            throw std::invalid_argument(message);
        }

        bindings.push_back({.track = index, .bone = *bone, .part = part});
    }
}

void PoseSampler3D::checkSpans(std::span<math::Transform3D> local, std::span<std::size_t> cursors) const {
    if (local.size() != skeleton->getBoneCount() || cursors.size() != bindings.size()) {
        throw std::invalid_argument(std::format("A sample of the clip \"{}\" into a pose takes {} bones and {} cursors, while {} and {} were given.", clip->getName(), skeleton->getBoneCount(), bindings.size(), local.size(), cursors.size()));
    }
}

void PoseSampler3D::sample(float time, std::span<math::Transform3D> local, std::span<std::size_t> cursors) const {
    checkSpans(local, cursors);

    const std::span<const Track3D> tracks = clip->getTracks();
    std::array<float, 4> value{};
    for (std::size_t index = 0; index < bindings.size(); ++index) {
        const Binding& binding = bindings[index];
        math::Transform3D& transform = local[binding.bone];
        switch (binding.part) {
        case Part::Position:
            tracks[binding.track].sample(time, std::span(value).first(3), cursors[index]);
            transform.position = {value[0], value[1], value[2]};
            break;
        case Part::Rotation:
            tracks[binding.track].sample(time, value, cursors[index]);
            transform.rotation = {value[0], value[1], value[2], value[3]};
            break;
        case Part::Scale:
            tracks[binding.track].sample(time, std::span(value).first(3), cursors[index]);
            transform.scale = {value[0], value[1], value[2]};
            break;
        }
    }
}

// A weight and a mask of a layer hold shares from 0 to 1, and the mask one for each bone or none.
void PoseSampler3D::checkLayer(float weight, std::span<const float> boneWeights) const {
    if (!(weight >= 0.0F && weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the layer of the clip \"{}\" must be from 0 to 1, while it was given {}.", clip->getName(), weight));
    }
    if (!boneWeights.empty() && boneWeights.size() != skeleton->getBoneCount()) {
        throw std::invalid_argument(std::format("The mask of the layer of the clip \"{}\" holds one weight for each of the {} bones, while it holds {}.", clip->getName(), skeleton->getBoneCount(), boneWeights.size()));
    }
    for (const float boneWeight : boneWeights) {
        if (!(boneWeight >= 0.0F && boneWeight <= 1.0F)) {
            throw std::invalid_argument(std::format("The weights of the mask of the layer of the clip \"{}\" must be from 0 to 1, while one is {}.", clip->getName(), boneWeight));
        }
    }
}

void PoseSampler3D::sampleLayer(float time, std::span<math::Transform3D> local, std::span<std::size_t> cursors, float weight, std::span<const float> boneWeights, bool additive) const {
    checkSpans(local, cursors);
    checkLayer(weight, boneWeights);

    const std::span<const Track3D> tracks = clip->getTracks();
    std::array<float, 4> value{};
    for (std::size_t index = 0; index < bindings.size(); ++index) {
        const Binding& binding = bindings[index];
        const float share = boneWeights.empty() ? weight : weight * boneWeights[binding.bone];
        math::Transform3D& transform = local[binding.bone];
        switch (binding.part) {
        case Part::Position: {
            tracks[binding.track].sample(time, std::span(value).first(3), cursors[index]);
            const math::Vec3 position{value[0], value[1], value[2]};
            transform.position = additive ? PoseBlend3D::addPosition(transform.position, position, share) : PoseBlend3D::overrideVector(transform.position, position, share);
            break;
        }
        case Part::Rotation: {
            tracks[binding.track].sample(time, value, cursors[index]);
            const math::Quat rotation{value[0], value[1], value[2], value[3]};
            transform.rotation = additive ? PoseBlend3D::addRotation(transform.rotation, rotation, share) : PoseBlend3D::overrideRotation(transform.rotation, rotation, share);
            break;
        }
        case Part::Scale: {
            tracks[binding.track].sample(time, std::span(value).first(3), cursors[index]);
            const math::Vec3 scale{value[0], value[1], value[2]};
            transform.scale = additive ? PoseBlend3D::addScale(transform.scale, scale, share) : PoseBlend3D::overrideVector(transform.scale, scale, share);
            break;
        }
        }
    }
}

void PoseSampler3D::sampleBlend(float time, std::span<math::Transform3D> local, std::span<std::size_t> cursors, float weight, std::span<const float> boneWeights) const {
    sampleLayer(time, local, cursors, weight, boneWeights, false);
}

void PoseSampler3D::sampleAdditive(float time, std::span<math::Transform3D> local, std::span<std::size_t> cursors, float weight, std::span<const float> boneWeights) const {
    sampleLayer(time, local, cursors, weight, boneWeights, true);
}

} // namespace haylen::animation3d
