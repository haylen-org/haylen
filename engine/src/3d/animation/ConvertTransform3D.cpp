#include "haylen/3d/animation/ConvertTransform3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::animation3d {

ConvertTransform3D::ConvertTransform3D(Settings value) : settings(std::move(value)) {
    const std::array<float, 4> ends{settings.from.min, settings.from.max, settings.to.min, settings.to.max};
    if (!std::ranges::all_of(ends, [](float end) { return std::isfinite(end); })) {
        throw std::invalid_argument("A conversion of a transform needs finite ends of its ranges.");
    }

    if (settings.from.min == settings.from.max) {
        throw std::invalid_argument("A conversion of a transform needs a range of its source whose ends differ.");
    }
}

void ConvertTransform3D::bind(const Skeleton3D& skeleton) {
    const std::optional<std::size_t> from = skeleton.findBone(settings.source);
    const std::optional<std::size_t> to = skeleton.findBone(settings.bone);
    if (!from || !to) {
        throw std::invalid_argument(std::format("The conversion of a transform names the bone \"{}\", which the skeleton lacks.", from ? settings.bone : settings.source));
    }

    source = *from;
    bone = *to;
    sourceRest = skeleton.getBones()[source].rest;
    boneRest = skeleton.getBones()[bone].rest;
}

void ConvertTransform3D::apply(ModifierPose3D& pose) {
    const float measured = measure(pose.getTransform(source), sourceRest, settings.from);
    const float share = std::clamp((measured - settings.from.min) / (settings.from.max - settings.from.min), 0.0F, 1.0F);
    math::Transform3D local = pose.getTransform(bone);
    write(local, boneRest, settings.to, settings.to.min + (settings.to.max - settings.to.min) * share);
    pose.setTransform(bone, local);
}

float ConvertTransform3D::measure(const math::Transform3D& local, const math::Transform3D& rest, const Channel& channel) {
    const math::Vec3 unit = unitOf(channel.axis);
    switch (channel.part) {
    case Part::Position:
        return math::Vec3::dot(local.position - rest.position, unit);
    case Part::Scale: {
        const float restScale = math::Vec3::dot(rest.scale, unit);
        return restScale != 0.0F ? math::Vec3::dot(local.scale, unit) / restScale : 0.0F;
    }
    case Part::Rotation:
        break;
    }

    return (rest.rotation.getInverse() * local.rotation).getTwistAngle(unit);
}

void ConvertTransform3D::write(math::Transform3D& local, const math::Transform3D& rest, const Channel& channel, float value) {
    const math::Vec3 unit = unitOf(channel.axis);
    switch (channel.part) {
    case Part::Position:
        local.position = rest.position + unit * value;
        return;
    case Part::Rotation:
        local.rotation = (rest.rotation * math::Quat::fromAxisAngle(unit, value)).getNormalized();
        return;
    case Part::Scale:
        local.scale = rest.scale + unit * (math::Vec3::dot(rest.scale, unit) * (value - 1.0F));
        return;
    }
}

math::Vec3 ConvertTransform3D::unitOf(Axis axis) noexcept {
    switch (axis) {
    case Axis::X:
        return math::Vec3::right();
    case Axis::Y:
        return math::Vec3::up();
    case Axis::Z:
        break;
    }

    return {0.0F, 0.0F, 1.0F};
}

ConvertTransform3D::Channel ConvertTransform3D::readChannel(const core::JsonReader& description) {
    description.requireObject({"part", "axis", "min", "max"});
    return {
        .part = description.at("part").readName<Part>(),
        .axis = description.at("axis").readName<Axis>(),
        .min = description.at("min").readFloat(),
        .max = description.at("max").readFloat(),
    };
}

std::shared_ptr<ConvertTransform3D> ConvertTransform3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "source", "bone", "from", "to"});
    return std::make_shared<ConvertTransform3D>(Settings{
        .source = description.at("source").readText(),
        .bone = description.at("bone").readText(),
        .from = readChannel(description.at("from")),
        .to = readChannel(description.at("to")),
    });
}

} // namespace haylen::animation3d
