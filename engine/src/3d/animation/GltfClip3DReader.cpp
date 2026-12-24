#include "3d/animation/GltfClip3DReader.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/animation/GltfAccessors3D.hpp"
#include "3d/gltf/FormatNames3D.hpp"
#include "haylen/3d/animation/GltfNodeNames3D.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::animation3d {

GltfClip3DReader::GltfClip3DReader(const gltf::GltfDocument3D& file, std::size_t index) : document(file), animation(index), source(file.animations[index]), names(GltfNodeNames3D::of(file)), keyedWeights(file.nodes.size(), false) {}

void GltfClip3DReader::fail(gltf::GltfReadError3D::Problem problem, const std::string& reason) const {
    throw gltf::GltfReadError3D(problem, std::format("The animation {} of the glTF file \"{}\" does not make a clip, since {}. Export the model again from the tool that made it, so it follows glTF 2.0.", animation, document.file, reason));
}

Clip3D GltfClip3DReader::read(const gltf::GltfDocument3D& file, std::size_t index) {
    if (index >= file.animations.size()) {
        throw std::out_of_range(std::format("The glTF file \"{}\" has {} animations, so it has no animation {}.", file.file, file.animations.size(), index));
    }

    GltfClip3DReader reader(file, index);
    return reader.read();
}

bool GltfClip3DReader::keys(const gltf::GltfAnimation3D::Channel& channel) {
    if (channel.path != gltf::GltfAnimation3D::Path::Pointer) {
        return channel.node.has_value();
    }

    using Property = gltf::GltfAnimationPointer3D::Property;
    const std::optional<gltf::GltfAnimationPointer3D> pointer = gltf::GltfAnimationPointer3D::parse(channel.pointer);
    return pointer && pointer->property != Property::OrthographicXmag && pointer->property != Property::PerspectiveAspectRatio;
}

// The morph weights that a node keys itself win over those that a pointer gives its mesh, so the nodes that key their own are known before the tracks of the meshes.
Clip3D GltfClip3DReader::read() {
    for (const gltf::GltfAnimation3D::Channel& channel : source.channels) {
        const std::optional<gltf::GltfAnimationPointer3D> pointer = channel.path == gltf::GltfAnimation3D::Path::Pointer ? gltf::GltfAnimationPointer3D::parse(channel.pointer) : std::nullopt;
        const bool pointed = pointer && pointer->object == gltf::GltfAnimationPointer3D::Object::Node && pointer->property == gltf::GltfAnimationPointer3D::Property::Weights;
        const std::optional<std::size_t> node = pointed ? std::optional(pointer->index) : channel.path == gltf::GltfAnimation3D::Path::Weights ? channel.node : std::nullopt;
        if (node && *node < keyedWeights.size()) {
            keyedWeights[*node] = true;
        }
    }

    tracks.reserve(source.channels.size());
    for (std::size_t channel = 0; channel < source.channels.size(); ++channel) {
        addChannel(channel);
    }

    // The tracks name nodes by names of their own and come from channels of one property each, so what the clip refuses is two channels of one property of a node.
    try {
        return Clip3D({.name = source.name, .tracks = std::move(tracks)});
    } catch (const std::invalid_argument& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::AnimationTarget, std::format("The animation {} of the glTF file \"{}\" does not make a clip. {} Export the model again from the tool that made it, so it follows glTF 2.0.", animation, document.file, error.what()));
    }
}

void GltfClip3DReader::addChannel(std::size_t channel) {
    const gltf::GltfAnimation3D::Channel& entry = source.channels[channel];
    if (!keys(entry)) {
        return;
    }

    if (entry.path == gltf::GltfAnimation3D::Path::Pointer) {
        addPointer(channel, *gltf::GltfAnimationPointer3D::parse(entry.pointer));
        return;
    }

    const std::size_t node = *entry.node;
    if (node >= document.nodes.size()) {
        fail(gltf::GltfReadError3D::Problem::InvalidIndex, std::format("channel {} names node {}, which the file lacks", channel, node));
    }

    switch (entry.path) {
    case gltf::GltfAnimation3D::Path::Translation:
        tracks.push_back(readChannel(channel, {.target = names[node], .property = "position", .type = Track3D::Type::Vec3, .expected = gltf::GltfAccessor3D::Type::Vec3}));
        break;
    case gltf::GltfAnimation3D::Path::Rotation:
        tracks.push_back(readChannel(channel, {.target = names[node], .property = "rotation", .type = Track3D::Type::Quat, .expected = gltf::GltfAccessor3D::Type::Vec4}));
        break;
    case gltf::GltfAnimation3D::Path::Scale:
        tracks.push_back(readChannel(channel, {.target = names[node], .property = "scale", .type = Track3D::Type::Vec3, .expected = gltf::GltfAccessor3D::Type::Vec3}));
        break;
    case gltf::GltfAnimation3D::Path::Weights:
        tracks.push_back(readChannel(channel, {.target = names[node], .property = "weights", .type = Track3D::Type::Weights, .morphTargets = getMorphTargets(channel, node)}));
        break;
    case gltf::GltfAnimation3D::Path::Pointer:
        break;
    }
}

// A property of a camera or a light keys the component of every node that holds it, and a property of a material, of the video of a texture or of a source or a graph of sounds keys a track of the graphics of 3D, which finds what it changes in each copy of the model.
void GltfClip3DReader::addPointer(std::size_t channel, const gltf::GltfAnimationPointer3D& pointer) {
    using Object = gltf::GltfAnimationPointer3D::Object;
    using Property = gltf::GltfAnimationPointer3D::Property;
    if (pointer.object == Object::Node && pointer.index >= document.nodes.size()) {
        fail(gltf::GltfReadError3D::Problem::InvalidIndex, std::format("channel {} names node {}, which the file lacks", channel, pointer.index));
    }

    switch (pointer.object) {
    case Object::Node: {
        const std::string& target = names[pointer.index];
        switch (pointer.property) {
        case Property::Translation:
            tracks.push_back(readChannel(channel, {.target = target, .property = "position", .type = Track3D::Type::Vec3, .expected = gltf::GltfAccessor3D::Type::Vec3}));
            return;
        case Property::Rotation:
            tracks.push_back(readChannel(channel, {.target = target, .property = "rotation", .type = Track3D::Type::Quat, .expected = gltf::GltfAccessor3D::Type::Vec4}));
            return;
        case Property::Scale:
            tracks.push_back(readChannel(channel, {.target = target, .property = "scale", .type = Track3D::Type::Vec3, .expected = gltf::GltfAccessor3D::Type::Vec3}));
            return;
        case Property::Weights:
            tracks.push_back(readChannel(channel, {.target = target, .property = "weights", .type = Track3D::Type::Weights, .morphTargets = getMorphTargets(channel, pointer.index)}));
            return;
        case Property::Selectable:
            tracks.push_back(readChannel(channel, {.target = target, .property = "selectable", .type = Track3D::Type::Boolean}));
            return;
        case Property::Hoverable:
            tracks.push_back(readChannel(channel, {.target = target, .property = "hoverable", .type = Track3D::Type::Boolean}));
            return;
        default:
            tracks.push_back(readChannel(channel, {.target = target, .property = "visible", .type = Track3D::Type::Boolean}));
            return;
        }
    }
    case Object::Mesh:
        addMeshWeights(channel, pointer.index);
        return;
    case Object::Camera:
        switch (pointer.property) {
        case Property::OrthographicYmag:
            addParts(channel, pointer, "camera3d.orthographicSize", Track3D::Type::Number, 2.0F);
            return;
        case Property::OrthographicZnear:
        case Property::PerspectiveZnear:
            addParts(channel, pointer, "camera3d.nearPlane", Track3D::Type::Number, 1.0F);
            return;
        case Property::OrthographicZfar:
        case Property::PerspectiveZfar:
            addParts(channel, pointer, "camera3d.farPlane", Track3D::Type::Number, 1.0F);
            return;
        default:
            addParts(channel, pointer, "camera3d.fieldOfView", Track3D::Type::Number, 1.0F);
            return;
        }
    case Object::Light:
        switch (pointer.property) {
        case Property::Color:
            addParts(channel, pointer, "light3d.color", Track3D::Type::Color, 1.0F);
            return;
        case Property::Range:
            addParts(channel, pointer, "light3d.range", Track3D::Type::Number, 1.0F);
            return;
        case Property::SpotInnerConeAngle:
            addParts(channel, pointer, "light3d.innerConeAngle", Track3D::Type::Number, 1.0F);
            return;
        case Property::SpotOuterConeAngle:
            addParts(channel, pointer, "light3d.outerConeAngle", Track3D::Type::Number, 1.0F);
            return;
        default:
            addParts(channel, pointer, "light3d.intensity", Track3D::Type::Number, 1.0F);
            return;
        }
    case Object::Material: {
        // An index of refraction of 0 stands for a surface without one, which `KHR_materials_ior` keeps from any animation.
        if (pointer.property == Property::Ior && document.materials[pointer.index].ior == 0.0F) {
            return;
        }

        const gltf::GltfAccessor3D::Type type = pointer.getType();
        const Track3D::Type keyType = type == gltf::GltfAccessor3D::Type::Vec4 ? Track3D::Type::Vec4 : type == gltf::GltfAccessor3D::Type::Vec3 ? Track3D::Type::Vec3 : type == gltf::GltfAccessor3D::Type::Vec2 ? Track3D::Type::Vec2 : Track3D::Type::Number;
        tracks.push_back(readChannel(channel, {.target = source.channels[channel].pointer, .property = std::string(Clip3D::kMaterialTrack), .type = keyType, .expected = type, .range = gltf::PointerRange3D::find(pointer.property)}));
        return;
    }
    case Object::Texture:
        tracks.push_back(readChannel(channel, {.target = source.channels[channel].pointer, .property = std::string(Clip3D::kVideoTrack), .type = pointer.isBoolean() ? Track3D::Type::Boolean : Track3D::Type::Number, .expected = gltf::GltfAccessor3D::Type::Scalar}));
        return;
    case Object::AudioNode:
    case Object::AudioSource:
        tracks.push_back(readChannel(channel, {.target = source.channels[channel].pointer, .property = std::string(Clip3D::kSoundTrack), .type = pointer.isBoolean() ? Track3D::Type::Boolean : Track3D::Type::Number, .expected = gltf::GltfAccessor3D::Type::Scalar}));
        return;
    }
}

void GltfClip3DReader::addMeshWeights(std::size_t channel, std::size_t mesh) {
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (document.nodes[node].mesh == mesh && !keyedWeights[node]) {
            tracks.push_back(readChannel(channel, {.target = names[node], .property = "weights", .type = Track3D::Type::Weights, .morphTargets = getMorphTargets(channel, node)}));
        }
    }
}

void GltfClip3DReader::addParts(std::size_t channel, const gltf::GltfAnimationPointer3D& pointer, const std::string& property, Track3D::Type type, float scale) {
    const bool camera = pointer.object == gltf::GltfAnimationPointer3D::Object::Camera;
    const gltf::GltfAccessor3D::Type expected = type == Track3D::Type::Color ? gltf::GltfAccessor3D::Type::Vec3 : gltf::GltfAccessor3D::Type::Scalar;
    const std::optional<gltf::PointerRange3D> range = gltf::PointerRange3D::find(pointer.property);
    bool reported = false;
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<std::size_t> part = camera ? document.nodes[node].camera : document.nodes[node].light;
        if (part == pointer.index) {
            tracks.push_back(readChannel(channel, {.target = names[node], .property = property, .type = type, .expected = expected, .scale = scale, .range = range, .reported = reported}));
            reported = true;
        }
    }
}

// The weights of a channel are the morph targets of the mesh of its node, one for each target at each key.
std::size_t GltfClip3DReader::getMorphTargets(std::size_t channel, std::size_t node) const {
    const std::optional<std::size_t> mesh = document.nodes[node].mesh;
    const std::size_t targets = mesh && *mesh < document.meshes.size() ? document.meshes[*mesh].getTargetCount() : 0;
    if (targets == 0) {
        fail(gltf::GltfReadError3D::Problem::AnimationTarget, std::format("channel {} animates the morph weights of node {}, whose mesh has no morph targets", channel, node));
    }

    return targets;
}

Track3D GltfClip3DReader::readChannel(std::size_t channel, const Binding& binding) const {
    const gltf::GltfAnimation3D::Channel& entry = source.channels[channel];
    if (entry.sampler >= source.samplers.size()) {
        fail(gltf::GltfReadError3D::Problem::InvalidIndex, std::format("channel {} names sampler {}, which the animation lacks", channel, entry.sampler));
    }

    const gltf::GltfAnimation3D::Sampler& sampler = source.samplers[entry.sampler];
    if (sampler.input >= document.accessors.size() || sampler.output >= document.accessors.size()) {
        fail(gltf::GltfReadError3D::Problem::InvalidIndex, std::format("sampler {} names an accessor that the file lacks", entry.sampler));
    }

    if (document.accessors[sampler.input].type != gltf::GltfAccessor3D::Type::Scalar) {
        fail(gltf::GltfReadError3D::Problem::AccessorFormat, std::format("the times of sampler {} are not single numbers", entry.sampler));
    }

    if (document.accessors[sampler.output].type != binding.expected) {
        fail(gltf::GltfReadError3D::Problem::AccessorFormat, std::format("the values of sampler {} are not of the type that channel {} animates", entry.sampler, channel));
    }

    const std::string owner = std::format("sampler {} of animation {} of the glTF file \"{}\"", entry.sampler, animation, document.file);
    Track3D::Description description{.target = binding.target, .property = binding.property, .type = binding.type, .interpolation = sampler.interpolation};
    description.times = GltfAccessors3D::readFloats(document, sampler.input, owner);
    if (description.times.size() > Track3D::kMaxKeys) {
        fail(gltf::GltfReadError3D::Problem::LimitExceeded, std::format("sampler {} has {} keys, while a track holds {} at most", entry.sampler, description.times.size(), Track3D::kMaxKeys));
    }

    description.values = GltfAccessors3D::readFloats(document, sampler.output, owner);
    if (binding.range) {
        description.min = binding.range->min * binding.scale;
        description.max = binding.range->max * binding.scale;
        if (!binding.reported) {
            reportKeys(channel, description.values, sampler.interpolation, binding);
        }
    }

    for (float& value : description.values) {
        value = binding.type == Track3D::Type::Boolean ? (value != 0.0F ? 1.0F : 0.0F) : value * binding.scale;
    }

    // A color of the file gives red, green and blue, and a color of a track holds its alpha too.
    if (binding.type == Track3D::Type::Color) {
        description.values = addAlpha(description.values, sampler.interpolation == animation::Interpolation::CubicSpline);
    }

    // The reader checks the times, the counts and the rotations of a sampler, so what a track refuses of a document made in code is a value of its keys.
    std::optional<Track3D> track;
    try {
        track.emplace(std::move(description));
    } catch (const std::invalid_argument& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidValue, std::format("The animation {} of the glTF file \"{}\" does not make a clip. {} Export the model again from the tool that made it, so it follows glTF 2.0.", animation, document.file, error.what()));
    }

    if (binding.morphTargets != 0 && track->getComponentCount() != binding.morphTargets) {
        fail(gltf::GltfReadError3D::Problem::AccessorFormat, std::format("channel {} gives {} weights to each key, while the mesh of \"{}\" has {} morph targets", channel, track->getComponentCount(), binding.target, binding.morphTargets));
    }

    // Values that the file keeps in 8 or 16 bits need no floats in memory either.
    const gltf::GltfAccessor3D::ComponentType stored = document.accessors[sampler.output].componentType;
    const bool small = !gltf::FormatNames3D::isFloating(stored) && stored != gltf::GltfAccessor3D::ComponentType::UnsignedInt;
    return small && binding.type != Track3D::Type::Boolean ? track->quantized() : std::move(*track);
}

// The track keeps every value inside the range, so the file plays, and its author hears of the key.
void GltfClip3DReader::reportKeys(std::size_t channel, std::span<const float> values, animation::Interpolation interpolation, const Binding& binding) const {
    const std::size_t components = gltf::GltfAccessor3D::getComponentCount(binding.expected);
    const std::optional<float> outside = binding.range->findOutside(values, components, interpolation == animation::Interpolation::CubicSpline);
    if (outside) {
        core::Log::warning("The animation {} of the glTF file \"{}\" keys \"{}\" with the value {}, which must {}, so the clip plays the nearest value that the property takes. Correct the key in the tool that made the file.", animation, document.file, source.channels[channel].pointer, *outside, binding.range->words);
    }
}

// The alpha of a value is 1, and the alpha of the tangents of a cubic spline, which come before and after each value, is 0.
std::vector<float> GltfClip3DReader::addAlpha(const std::vector<float>& values, bool cubicSpline) {
    std::vector<float> colors;
    colors.reserve(values.size() / 3 * 4);
    for (std::size_t element = 0; element < values.size() / 3; ++element) {
        const bool tangent = cubicSpline && element % 3 != 1;
        colors.insert(colors.end(), {values[element * 3], values[element * 3 + 1], values[element * 3 + 2], tangent ? 0.0F : 1.0F});
    }

    return colors;
}

} // namespace haylen::animation3d
