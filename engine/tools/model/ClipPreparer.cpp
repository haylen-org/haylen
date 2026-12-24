#include "model/ClipPreparer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

void ClipPreparer::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("ClipPreparation");
    type.field<&Options::sampleRate>("sampleRate", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1000.0}, .hint = "The keys that every track that interpolates takes in a second, or 0 to keep the keys of the file."});
    type.field<&Options::maxError>("maxError", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1.0}, .hint = "The largest error that dropped keys and 16-bit steps leave, in meters and radians, or 0 to keep every key."});
    type.field<&Options::quantizeClips>("quantizeClips", {.flags = {.serialize = true, .inspect = true}, .hint = "Keeps the rotations and the morph weights in 16-bit steps, half the bytes of floats."});
    type.field<&Options::inPlace>("inPlace", {.flags = {.serialize = true, .inspect = true}, .hint = "Takes the walk of the root of each skeleton across the ground out of the clips."});
    type.defaults();
}

void ClipPreparer::prepare(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Options& options) {
    if (!options.clips.empty() && document.animations.size() != 1) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" holds {} animations, while clips cut the one animation of a file. Export its animations as one, or leave the clips out of the preparation of the file.", document.file, document.animations.size()));
    }

    if (document.animations.empty()) {
        return;
    }

    ClipPreparer preparer(repacker, document, options);
    core::Json animations = core::Json::array();
    for (std::size_t animation = 0; animation < document.animations.size(); ++animation) {
        const std::vector<Channel> channels = preparer.readChannels(animation);
        const double duration = document.getDuration(animation);
        if (options.clips.empty()) {
            animations.push_back(preparer.writeAnimation(animation, channels, {.name = document.animations[animation].name, .start = 0.0, .end = duration}));
            continue;
        }

        for (const Cut& cut : options.clips) {
            preparer.checkCut(cut, duration);
            animations.push_back(preparer.writeAnimation(animation, channels, {.name = cut.name, .start = cut.start, .end = std::min(cut.end, duration)}));
        }
    }

    // An animation that keeps no channel is no animation of the format.
    std::erase_if(animations.get_ref<core::Json::array_t&>(), [](const core::Json& animation) { return animation["channels"].empty(); });

    // A behavior graph starts an animation by its place in the file.
    const bool moved = !options.clips.empty() || animations.size() != document.animations.size();
    if (moved && !document.behaviors.empty()) {
        throw std::invalid_argument(std::format("The behavior graphs of the glTF file \"{}\" start its animations by their places, which its clips or its tracks would change. Leave \"clips\" and \"tracks\" out of the preparation of the file.", document.file));
    }

    repacker.replaceAnimations(std::move(animations));
}

// A time that a person writes with three decimals may pass the end of the animation by less than a millisecond.
void ClipPreparer::checkCut(const Cut& cut, double duration) const {
    if (cut.start < 0.0 || cut.end <= cut.start || cut.end > duration + 0.001) {
        throw std::invalid_argument(std::format("The clip \"{}\" runs from {} to {} seconds, which is no part of the animation of the glTF file \"{}\", whose length is {} seconds.", cut.name, cut.start, cut.end, document.file, duration));
    }
}

std::vector<ClipPreparer::Channel> ClipPreparer::readChannels(std::size_t animation) const {
    using Track = animation3d::Track3D;
    const gltf::GltfAnimation3D& source = document.animations[animation];
    std::vector<Channel> channels;
    for (std::size_t index = 0; index < source.channels.size(); ++index) {
        const gltf::GltfAnimation3D::Channel& channel = source.channels[index];
        const std::optional<gltf::GltfAnimationPointer3D> pointer = channel.path == gltf::GltfAnimation3D::Path::Pointer ? gltf::GltfAnimationPointer3D::parse(channel.pointer) : std::nullopt;
        const std::optional<Transform> transform = findTransform(channel, pointer);
        if (transform && !options.tracks.empty() && std::ranges::find(options.tracks, *transform) == options.tracks.end()) {
            continue;
        }

        const gltf::GltfAnimation3D::Sampler& sampler = source.samplers[channel.sampler];
        const gltf::GltfAccessor3D& values = document.accessors[sampler.output];
        Track::Type type = Track::Type::Weights;
        if (transform == Transform::Rotation) {
            type = Track::Type::Quat;
        } else if (values.type == gltf::GltfAccessor3D::Type::Vec2) {
            type = Track::Type::Vec2;
        } else if (values.type == gltf::GltfAccessor3D::Type::Vec3) {
            type = Track::Type::Vec3;
        } else if (values.type == gltf::GltfAccessor3D::Type::Vec4) {
            type = Track::Type::Vec4;
        }

        const std::optional<std::size_t> node = pointer && pointer->object == gltf::GltfAnimationPointer3D::Object::Node ? std::optional(pointer->index) : channel.node;
        Track track({.target = std::format("channel {}", index), .property = "value", .type = type, .interpolation = sampler.interpolation, .times = gltf::AccessorReader3D::readFloats(document, sampler.input), .values = gltf::AccessorReader3D::readFloats(document, sampler.output)});
        const bool weights = channel.path == gltf::GltfAnimation3D::Path::Weights || (pointer && pointer->property == gltf::GltfAnimationPointer3D::Property::Weights);
        channels.push_back({.index = index, .node = node, .transform = transform, .boolean = pointer && pointer->isBoolean(), .normalizes = weights || transform == Transform::Rotation, .track = std::move(track)});
    }

    return channels;
}

gltf::GltfAccessor3D::Type ClipPreparer::getAccessorType(animation3d::Track3D::Type type) {
    using Track = animation3d::Track3D;
    switch (type) {
    case Track::Type::Vec2:
        return gltf::GltfAccessor3D::Type::Vec2;
    case Track::Type::Vec3:
        return gltf::GltfAccessor3D::Type::Vec3;
    case Track::Type::Vec4:
    case Track::Type::Quat:
        return gltf::GltfAccessor3D::Type::Vec4;
    default:
        return gltf::GltfAccessor3D::Type::Scalar;
    }
}

std::optional<ClipPreparer::Transform> ClipPreparer::findTransform(const gltf::GltfAnimation3D::Channel& channel, const std::optional<gltf::GltfAnimationPointer3D>& pointer) {
    using Path = gltf::GltfAnimation3D::Path;
    using Property = gltf::GltfAnimationPointer3D::Property;
    const bool node = pointer && pointer->object == gltf::GltfAnimationPointer3D::Object::Node;
    if (channel.path == Path::Translation || (node && pointer->property == Property::Translation)) {
        return Transform::Translation;
    }

    if (channel.path == Path::Rotation || (node && pointer->property == Property::Rotation)) {
        return Transform::Rotation;
    }

    if (channel.path == Path::Scale || (node && pointer->property == Property::Scale)) {
        return Transform::Scale;
    }

    return std::nullopt;
}

// The channels keep their targets, their extras and their extensions, and each one names a sampler of its own.
core::Json ClipPreparer::writeAnimation(std::size_t animation, const std::vector<Channel>& channels, const Cut& cut) {
    const core::Json original = repacker.getJson()["animations"][animation];
    core::Json written = original;
    written["channels"] = core::Json::array();
    written["samplers"] = core::Json::array();
    if (cut.name.empty()) {
        written.erase("name");
    } else {
        written["name"] = cut.name;
    }

    const std::set<std::size_t> walkers = options.inPlace ? findWalkers(channels) : std::set<std::size_t>{};
    std::vector<Edit> edits;
    edits.reserve(channels.size());
    float last = 0.0F;
    for (const Channel& channel : channels) {
        edits.push_back(edit(channel, cut, walkers));
        last = std::max(last, edits.back().track.getEndTime());
    }

    // An optimization keeps one key of a track that never changes, so a clip whose every track rests before its end holds one of them until it.
    const auto duration = static_cast<float>(cut.end - cut.start);
    if (!edits.empty() && last < duration) {
        edits.front().track = holdUntil(edits.front().track, duration);
    }

    for (std::size_t place = 0; place < channels.size(); ++place) {
        core::Json channel = original["channels"][channels[place].index];
        channel["sampler"] = written["samplers"].size();
        written["channels"].push_back(std::move(channel));
        written["samplers"].push_back(writeSampler(channels[place], edits[place]));
    }

    return written;
}

ClipPreparer::Edit ClipPreparer::edit(const Channel& channel, const Cut& cut, const std::set<std::size_t>& walkers) const {
    animation3d::Track3D track = options.clips.empty() ? channel.track : channel.track.trimmed(static_cast<float>(cut.start), static_cast<float>(cut.end));
    if (channel.transform == Transform::Translation && channel.node && walkers.contains(*channel.node)) {
        track = pin(track, *channel.node);
    }

    if (options.sampleRate > 0.0 && track.getInterpolation() != animation::Interpolation::Step) {
        track = track.resampled(static_cast<float>(options.sampleRate), track.getStartTime(), track.getEndTime());
    }

    // Steps take half of the error, and the dropped keys the other half.
    const bool steps = takesSteps(channel, track);
    if (options.maxError > 0.0) {
        track = track.optimized(static_cast<float>(options.maxError) * (steps ? 0.5F : 1.0F));
    }

    return {.track = std::move(track), .steps = steps};
}

// The tangents of cubic splines leave the range of normalized numbers and stretch what a step moves over the time between keys, so splines keep their floats.
bool ClipPreparer::takesSteps(const Channel& channel, const animation3d::Track3D& track) const {
    if (!options.quantizeClips || !channel.normalizes || track.getInterpolation() == animation::Interpolation::CubicSpline) {
        return false;
    }

    const float error = channel.transform == Transform::Rotation ? kStep * kTurnPerStep : kStep;
    if (options.maxError > 0.0 && error > static_cast<float>(options.maxError) * 0.5F) {
        return false;
    }

    // A number that rounding left past one by less than half a step still takes the last step.
    const std::vector<float> values = track.getValues();
    return std::ranges::all_of(values, [](float value) { return std::abs(value) <= 1.0F + kStep * 0.5F; });
}

std::vector<std::uint8_t> ClipPreparer::toShorts(std::span<const float> values) {
    std::vector<std::int16_t> shorts;
    shorts.reserve(values.size());
    for (const float value : values) {
        shorts.push_back(static_cast<std::int16_t>(std::lround(std::clamp(value, -1.0F, 1.0F) / kStep)));
    }

    std::vector<std::uint8_t> bytes(shorts.size() * sizeof(std::int16_t));
    std::memcpy(bytes.data(), shorts.data(), bytes.size());
    return bytes;
}

animation3d::Track3D ClipPreparer::holdUntil(const animation3d::Track3D& track, float time) {
    std::vector<float> times(track.getTimes().begin(), track.getTimes().end());
    std::vector<float> values = track.getValues();
    const std::size_t width = values.size() / times.size();
    const std::vector<float> held(values.end() - static_cast<std::ptrdiff_t>(width), values.end());
    times.push_back(time);
    values.insert(values.end(), held.begin(), held.end());

    // A cubic spline that leaves its last key flat holds the value of the key.
    if (track.getInterpolation() == animation::Interpolation::CubicSpline) {
        const std::size_t components = width / 3;
        const std::size_t flat = values.size() - width;
        std::fill_n(values.begin() + static_cast<std::ptrdiff_t>(flat - components), components, 0.0F);
        std::fill_n(values.begin() + static_cast<std::ptrdiff_t>(flat), components, 0.0F);
        std::fill_n(values.begin() + static_cast<std::ptrdiff_t>(flat + 2 * components), components, 0.0F);
    }

    return animation3d::Track3D({.target = track.getTarget(), .property = track.getProperty(), .type = track.getType(), .interpolation = track.getInterpolation(), .times = std::move(times), .values = std::move(values)});
}

// The highest joint that a channel moves carries the skeleton, such as the hips under a root that stays, and among joints of one height the one with the most nodes under it does, since the targets of inverse kinematics carry nothing.
std::set<std::size_t> ClipPreparer::findWalkers(const std::vector<Channel>& channels) const {
    std::set<std::size_t> moved;
    for (const Channel& channel : channels) {
        if (channel.transform == Transform::Translation && channel.node) {
            moved.insert(*channel.node);
        }
    }

    std::set<std::size_t> walkers;
    for (const gltf::GltfSkin3D& skin : document.skins) {
        std::optional<std::size_t> walker;
        for (const std::size_t joint : skin.joints) {
            if (!moved.contains(joint)) {
                continue;
            }

            const bool higher = !walker || getDepth(joint) < getDepth(*walker);
            const bool level = walker && getDepth(joint) == getDepth(*walker);
            if (higher || (level && countDescendants(joint) > countDescendants(*walker))) {
                walker = joint;
            }
        }

        if (walker) {
            walkers.insert(*walker);
        }
    }

    return walkers;
}

std::size_t ClipPreparer::getDepth(std::size_t node) const {
    std::size_t depth = 0;
    for (std::optional<std::size_t> parent = document.nodes[node].parent; parent; parent = document.nodes[*parent].parent) {
        ++depth;
    }

    return depth;
}

std::size_t ClipPreparer::countDescendants(std::size_t node) const {
    std::size_t count = document.nodes[node].children.size();
    for (const std::size_t child : document.nodes[node].children) {
        count += countDescendants(child);
    }

    return count;
}

// The move of the joint from its first key keeps only its part along the up axis of the file, measured through the nodes above the joint at rest, which turn and scale the values of the track. The change is linear, so the tangents of a cubic spline take it as the values do.
animation3d::Track3D ClipPreparer::pin(const animation3d::Track3D& track, std::size_t node) const {
    math::Mat4 above;
    for (std::optional<std::size_t> parent = document.nodes[node].parent; parent; parent = document.nodes[*parent].parent) {
        above = document.nodes[*parent].getLocalMatrix() * above;
    }

    if (!above.isInvertible()) {
        return track;
    }

    const math::Vec3 up = above.getInverse().applyVector(math::Vec3::up());
    const math::Vec3 height = above.getRow(1).getXyz();
    std::vector<float> values = track.getValues();
    const std::size_t slots = track.getInterpolation() == animation::Interpolation::CubicSpline ? 3 : 1;
    const std::size_t firstValue = slots == 3 ? 3 : 0;
    const math::Vec3 first{values[firstValue], values[firstValue + 1], values[firstValue + 2]};
    for (std::size_t at = 0; at < values.size(); at += 3) {
        const bool tangent = slots == 3 && (at / 3) % 3 != 1;
        const math::Vec3 origin = tangent ? math::Vec3{} : first;
        const math::Vec3 moved = origin + up * math::Vec3::dot(height, math::Vec3{values[at], values[at + 1], values[at + 2]} - origin);
        values[at] = moved.x;
        values[at + 1] = moved.y;
        values[at + 2] = moved.z;
    }

    return animation3d::Track3D({.target = track.getTarget(), .property = track.getProperty(), .type = track.getType(), .interpolation = track.getInterpolation(), .times = {track.getTimes().begin(), track.getTimes().end()}, .values = std::move(values)});
}

// A cubic spline of one key is no sampler of the format, so its value becomes a key of a straight line.
core::Json ClipPreparer::writeSampler(const Channel& channel, const Edit& edited) {
    const animation3d::Track3D& track = edited.track;
    std::vector<float> values = track.getValues();
    animation::Interpolation interpolation = track.getInterpolation();
    if (interpolation == animation::Interpolation::CubicSpline && track.getKeyCount() == 1) {
        const auto width = static_cast<std::ptrdiff_t>(values.size() / 3);
        values = std::vector<float>(values.begin() + width, values.begin() + 2 * width);
        interpolation = animation::Interpolation::Linear;
    }

    const gltf::GltfAccessor3D::Type type = getAccessorType(track.getType());
    GltfRepacker::Data data{.componentType = gltf::GltfAccessor3D::ComponentType::Float, .type = type, .normalized = false, .count = values.size() / gltf::GltfAccessor3D::getComponentCount(type), .bytes = {}, .min = {}, .max = {}, .use = GltfRepacker::Use::Other};
    if (channel.boolean) {
        data.componentType = gltf::GltfAccessor3D::ComponentType::UnsignedByte;
        for (const float value : values) {
            data.bytes.push_back(value == 0.0F ? 0 : 1);
        }
    } else if (edited.steps) {
        data.componentType = gltf::GltfAccessor3D::ComponentType::Short;
        data.normalized = true;
        data.bytes = toShorts(values);
    } else {
        data.bytes.resize(values.size() * sizeof(float));
        std::memcpy(data.bytes.data(), values.data(), data.bytes.size());
    }

    const std::size_t output = repacker.add(std::move(data));
    return {{"input", writeTimes(track.getTimes())}, {"output", output}, {"interpolation", gltf::FormatNames3D::Interpolations::name(interpolation)}};
}

// The tracks with keys at the same times share one accessor of times, which the format asks to name its bounds.
std::size_t ClipPreparer::writeTimes(std::span<const float> times) {
    const auto [entry, added] = writtenTimes.try_emplace(std::vector<float>(times.begin(), times.end()), 0);
    if (added) {
        GltfRepacker::Data data{.componentType = gltf::GltfAccessor3D::ComponentType::Float, .type = gltf::GltfAccessor3D::Type::Scalar, .normalized = false, .count = times.size(), .bytes = std::vector<std::uint8_t>(times.size_bytes()), .min = {times.front()}, .max = {times.back()}, .use = GltfRepacker::Use::Other};
        std::memcpy(data.bytes.data(), times.data(), data.bytes.size());
        entry->second = repacker.add(std::move(data));
    }

    return entry->second;
}

} // namespace haylen::tools::model
