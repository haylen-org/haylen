#include "haylen/3d/animation/LimitAngularVelocity3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

LimitAngularVelocity3D::LimitAngularVelocity3D(Settings value) : settings(std::move(value)) {
    if (settings.bones.empty()) {
        throw std::invalid_argument("A limit of angular velocity needs at least one bone.");
    }

    if (!std::isfinite(settings.maxSpeed) || settings.maxSpeed <= 0.0F) {
        throw std::invalid_argument("A limit of angular velocity needs a speed above zero radians per second.");
    }
}

void LimitAngularVelocity3D::bind(const Skeleton3D& skeleton) {
    std::vector<std::size_t> found;
    for (const std::string& name : settings.bones) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The limit of angular velocity names the bone \"{}\", which the skeleton lacks.", name));
        }
        found.push_back(*bone);
    }

    bones = std::move(found);
    rotations.assign(bones.size(), math::Quat::identity());
    reset();
}

void LimitAngularVelocity3D::apply(ModifierPose3D& pose) {
    const float step = settings.maxSpeed * pose.getDeltaSeconds();
    catching = false;
    for (std::size_t index = 0; index < bones.size(); ++index) {
        math::Transform3D local = pose.getTransform(bones[index]);
        if (started) {
            const float angle = math::Quat::angleBetween(rotations[index], local.rotation);
            if (angle > step) {
                local.rotation = math::Quat::slerp(rotations[index], local.rotation, step / angle);
                pose.setTransform(bones[index], local);
                catching = true;
            }
        }

        rotations[index] = local.rotation;
    }

    started = true;
}

void LimitAngularVelocity3D::reset() {
    started = false;
    catching = false;
}

// The values hold whether the rotations were taken, then four numbers for each bone.
void LimitAngularVelocity3D::save(std::vector<float>& values) const {
    values.clear();
    values.push_back(started ? 1.0F : 0.0F);
    for (const math::Quat& rotation : rotations) {
        values.insert(values.end(), {rotation.x, rotation.y, rotation.z, rotation.w});
    }
}

void LimitAngularVelocity3D::restore(std::span<const float> values) {
    if (values.size() != 1 + rotations.size() * 4) {
        throw std::invalid_argument(std::format("The limit of angular velocity keeps {} values for its bones, not {}.", 1 + rotations.size() * 4, values.size()));
    }

    started = values[0] != 0.0F;
    for (std::size_t index = 0; index < rotations.size(); ++index) {
        const float* at = values.data() + 1 + index * 4;
        rotations[index] = math::Quat{.x = at[0], .y = at[1], .z = at[2], .w = at[3]}.getNormalized();
    }
}

std::shared_ptr<LimitAngularVelocity3D> LimitAngularVelocity3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "bones", "maxSpeed"});
    Settings value;
    const core::JsonReader bones = description.at("bones");
    bones.requireList();
    for (std::size_t index = 0; index < bones.size(); ++index) {
        value.bones.push_back(bones.item(index).readText());
    }

    value.maxSpeed = description.readFloat("maxSpeed", value.maxSpeed);
    return std::make_shared<LimitAngularVelocity3D>(std::move(value));
}

} // namespace haylen::animation3d
