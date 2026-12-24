#include "3d/graphics/ModelClips3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <span>

#include "3d/graphics/ModelRoot3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/gltf/GltfAccessor3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfCamera3D.hpp"
#include "haylen/3d/gltf/GltfLight3D.hpp"
#include "haylen/3d/gltf/GltfNode3D.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void ModelClips3D::add() {
    for (const ModelScene3D::Animated& animated : scene.getAnimated()) {
        for (const std::shared_ptr<const animation3d::Clip3D>& clip : animated.animator.getClips()) {
            const auto [entry, added] = places.try_emplace(clip.get(), plan.clips.size());
            if (added) {
                plan.clips.push_back({.clip = clip});
                targets.emplace_back();
            }

            ModelPlan3D::Clip& made = plan.clips[entry->second];
            const std::span<const animation3d::Track3D> tracks = clip->getTracks();
            std::size_t leftOut = 0;
            std::string example;
            for (std::size_t track = 0; track < tracks.size(); ++track) {
                if (!addTrack(animated, made, track)) {
                    ++leftOut;
                    example = tracks[track].describe();
                }
            }

            if (leftOut != 0) {
                plan.warnings.insert(std::format("The export leaves out {} of the {} tracks of the clip \"{}\", such as {}, since the file holds nothing that they move.", leftOut, tracks.size(), clip->getName(), example));
            }
        }
    }
}

bool ModelClips3D::addTrack(const ModelScene3D::Animated& animated, ModelPlan3D::Clip& clip, std::size_t track) {
    using Path = gltf::GltfAnimation3D::Path;
    using Type = animation3d::Track3D::Type;
    const animation3d::Track3D& keys = clip.clip->getTracks()[track];
    const std::string_view property = keys.getProperty();
    if (property == animation3d::Clip3D::kMaterialTrack) {
        return addMaterial(animated, clip, track);
    }

    if (property == "position" && keys.getType() == Type::Vec3) {
        return addTransform(animated, clip, track, Path::Translation);
    }

    if (property == "rotation" && keys.getType() == Type::Quat) {
        return addTransform(animated, clip, track, Path::Rotation);
    }

    if (property == "scale" && keys.getType() == Type::Vec3) {
        return addTransform(animated, clip, track, Path::Scale);
    }

    const std::optional<std::size_t> node = findNode(scene.getPlaced()[animated.place].node, keys.getTarget());
    if (!node) {
        return false;
    }

    if (keys.getType() == Type::Weights) {
        const std::optional<std::size_t> mesh = plan.document.nodes[*node].mesh;
        if (!mesh || plan.meshes[*mesh].kept->data.morphTargets.size() != keys.getComponentCount()) {
            return false;
        }

        addNodeChannel(clip, track, *node, Path::Weights);
        return true;
    }

    if (keys.getType() == Type::Boolean) {
        return addFlag(*node, clip, track);
    }

    constexpr std::string_view kCamera = "camera3d.";
    constexpr std::string_view kLight = "light3d.";
    if (keys.getType() == Type::Number && property.starts_with(kCamera)) {
        return addCamera(*node, clip, track, property.substr(kCamera.size()));
    }

    return property.starts_with(kLight) && addLight(*node, clip, track, property.substr(kLight.size()));
}

// A bone answers before a node of the same name, as in the animator, and moves in every rig of the skeleton. The bones of an animator whose skeleton bends nothing in the file have no nodes there.
bool ModelClips3D::addTransform(const ModelScene3D::Animated& animated, ModelPlan3D::Clip& clip, std::size_t track, gltf::GltfAnimation3D::Path path) {
    const std::string& target = clip.clip->getTracks()[track].getTarget();
    const std::shared_ptr<const animation3d::Skeleton3D>& skeleton = animated.animator.getSkeleton();
    if (const std::optional<std::size_t> bone = skeleton ? skeleton->findBone(target) : std::nullopt) {
        for (const ModelScene3D::Rig& rig : animated.rigs) {
            addNodeChannel(clip, track, rig.bones[*bone], path);
        }

        return !animated.rigs.empty();
    }

    const std::optional<std::size_t> node = findNode(scene.getPlaced()[animated.place].node, target);
    if (!node || scene.getPlaced()[*node].follows) {
        return false;
    }

    addNodeChannel(clip, track, *node, path);
    return true;
}

// The extension of a flag names it even where it is true, since a pointer moves only what the file holds.
bool ModelClips3D::addFlag(std::size_t node, ModelPlan3D::Clip& clip, std::size_t track) {
    gltf::GltfNode3D& target = plan.document.nodes[node];
    const std::string& property = clip.clip->getTracks()[track].getProperty();
    std::string_view extension;
    bool value = true;
    if (property == "visible") {
        extension = "KHR_node_visibility";
        value = target.visible;
    } else if (property == "selectable") {
        extension = "KHR_node_selectability";
        value = target.selectable;
    } else if (property == "hoverable") {
        extension = "KHR_node_hoverability";
        value = target.hoverable;
    } else {
        return false;
    }

    target.extensions[std::string(extension)][property] = value;
    addPointer(clip, track, std::format("/nodes/{}/extensions/{}/{}", node, extension, property));
    return true;
}

bool ModelClips3D::addCamera(std::size_t node, ModelPlan3D::Clip& clip, std::size_t track, std::string_view property) {
    const std::optional<std::size_t> place = plan.document.nodes[node].camera;
    if (!place) {
        return false;
    }

    const gltf::GltfCamera3D& camera = plan.document.cameras[*place];
    const bool perspective = camera.type == gltf::GltfCamera3D::Type::Perspective;
    const std::string path = std::format("/cameras/{}/{}/", *place, perspective ? "perspective" : "orthographic");
    if (property == "nearPlane") {
        addPointer(clip, track, path + "znear");
        return true;
    }

    if (property == "farPlane" && (!perspective || camera.perspective.zfar)) {
        addPointer(clip, track, path + "zfar");
        return true;
    }

    // A camera that keeps its width gives a horizontal angle, which no factor turns into the vertical one of glTF.
    const bool wide = scene.getPlaced()[node].keepsWidth;
    if (property == "fieldOfView" && perspective && !wide) {
        addPointer(clip, track, path + "yfov");
        return true;
    }

    if (property == "orthographicSize" && !perspective) {
        const float height = wide ? 0.5F / aspect : 0.5F;
        addPointer(clip, track, path + "ymag", {height, 1.0F, 1.0F, 1.0F});
        addPointer(clip, track, path + "xmag", {height * aspect, 1.0F, 1.0F, 1.0F});
        return true;
    }

    return false;
}

bool ModelClips3D::addLight(std::size_t node, ModelPlan3D::Clip& clip, std::size_t track, std::string_view property) {
    const std::optional<std::size_t> place = plan.document.nodes[node].light;
    if (!place) {
        return false;
    }

    const gltf::GltfLight3D& light = plan.document.lights[*place];
    const float brightness = scene.getPlaced()[node].brightness;
    const std::string path = std::format("/extensions/KHR_lights_punctual/lights/{}/", *place);
    const animation3d::Track3D::Type type = clip.clip->getTracks()[track].getType();
    if (type == animation3d::Track3D::Type::Color && property == "color") {
        const float share = 1.0F / brightness;
        addPointer(clip, track, path + "color", {share, share, share, 1.0F}, 3);
        return true;
    }

    if (type != animation3d::Track3D::Type::Number) {
        return false;
    }

    if (property == "intensity") {
        addPointer(clip, track, path + "intensity", {brightness, 1.0F, 1.0F, 1.0F});
        return true;
    }

    if (property == "range" && light.range) {
        addPointer(clip, track, path + "range");
        return true;
    }

    if ((property == "innerConeAngle" || property == "outerConeAngle") && light.type == gltf::GltfLight3D::Type::Spot) {
        addPointer(clip, track, std::format("{}spot/{}", path, property));
        return true;
    }

    return false;
}

// The pointer names a material of the file of the model, whose copy shows a material of the engine that the document may hold under several tints.
bool ModelClips3D::addMaterial(const ModelScene3D::Animated& animated, ModelPlan3D::Clip& clip, std::size_t track) {
    const std::string& target = clip.clip->getTracks()[track].getTarget();
    const std::optional<gltf::GltfAnimationPointer3D> pointer = gltf::GltfAnimationPointer3D::parse(target);
    const nodes3d::Node3D& root = scene.getPlaced()[animated.place].node;
    if (!pointer || pointer->object != gltf::GltfAnimationPointer3D::Object::Material || !copies.findPlaced(root)) {
        return false;
    }

    constexpr std::string_view kMaterials = "/materials/";
    const std::string property = target.substr(target.find('/', kMaterials.size()));
    bool held = false;
    for (const ModelMaterials3D::Shown& shown : materials.find(copies.getShownMaterial(ModelRoot3D::of(root), pointer->index))) {
        gltf::GltfMaterial3D& material = plan.document.materials[shown.material];
        pointer->hold(material);
        if (!pointer->isHeldBy(material)) {
            continue;
        }

        const bool tinted = pointer->property == gltf::GltfAnimationPointer3D::Property::BaseColorFactor;
        const std::array<float, 4> scale = tinted ? std::array{shown.tint.r, shown.tint.g, shown.tint.b, shown.tint.a} : std::array{1.0F, 1.0F, 1.0F, 1.0F};
        addPointer(clip, track, std::format("{}{}{}", kMaterials, shown.material, property), scale);
        held = true;
    }

    return held;
}

// The levels of detail of a node are nodes of their own that take its place, so they move as it does.
void ModelClips3D::addNodeChannel(ModelPlan3D::Clip& clip, std::size_t track, std::size_t node, gltf::GltfAnimation3D::Path path) {
    std::vector<std::size_t> moved{node};
    moved.insert(moved.end(), plan.document.nodes[node].lods.begin(), plan.document.nodes[node].lods.end());
    for (const std::size_t place : moved) {
        ModelPlan3D::Channel channel{.track = track};
        channel.target.node = place;
        channel.target.path = path;
        addChannel(clip, std::move(channel), std::format("{} {}", place, static_cast<int>(path)));
    }
}

void ModelClips3D::addPointer(ModelPlan3D::Clip& clip, std::size_t track, std::string pointer, const std::array<float, 4>& scale, std::size_t components) {
    ModelPlan3D::Channel channel{.track = track, .scale = scale, .components = components};
    channel.target.path = gltf::GltfAnimation3D::Path::Pointer;
    channel.target.pointer = pointer;
    addChannel(clip, std::move(channel), std::move(pointer));
}

// Two animators over the same nodes may hold the same clip, whose channels the file takes once.
void ModelClips3D::addChannel(ModelPlan3D::Clip& clip, ModelPlan3D::Channel channel, std::string target) {
    if (targets[places.at(clip.clip.get())].insert(std::move(target)).second) {
        clip.channels.push_back(std::move(channel));
    }
}

std::optional<std::size_t> ModelClips3D::findNode(const nodes3d::Node3D& root, std::string_view name) const {
    if (root.getName() == name) {
        return scene.find(root);
    }

    for (const nodes3d::Node3D& child : root.getChildren()) {
        if (const std::optional<std::size_t> found = findNode(child, name)) {
            return found;
        }
    }

    return std::nullopt;
}

void ModelClips3D::write(ModelPlan3D& plan, const ModelPlan3D::Clip& clip, ModelAccessors3D& accessors) {
    if (clip.channels.empty()) {
        return;
    }

    gltf::GltfAnimation3D& animation = plan.document.animations.emplace_back();
    animation.name = clip.clip->getName();
    std::map<std::vector<float>, std::size_t> times;
    std::map<SamplerKey, std::size_t> samplers;
    const std::span<const animation3d::Track3D> tracks = clip.clip->getTracks();
    for (const ModelPlan3D::Channel& channel : clip.channels) {
        const SamplerKey key{channel.track, channel.scale, channel.components};
        auto found = samplers.find(key);
        if (found == samplers.end()) {
            // An animation of glTF lasts until its last key, so the first track takes a key at the end of the clip.
            const float duration = animation.samplers.empty() ? clip.clip->getDuration() : 0.0F;
            found = samplers.emplace(key, writeSampler(tracks[channel.track], channel, duration, accessors, animation, times)).first;
        }

        gltf::GltfAnimation3D::Channel& made = animation.channels.emplace_back(channel.target);
        made.sampler = found->second;
    }
}

std::size_t ModelClips3D::writeSampler(const animation3d::Track3D& source, const ModelPlan3D::Channel& channel, float duration, ModelAccessors3D& accessors, gltf::GltfAnimation3D& animation, std::map<std::vector<float>, std::size_t>& times) {
    using Type = animation3d::Track3D::Type;
    using Interpolation = animation::Interpolation;
    const bool curved = source.getInterpolation() == Interpolation::Bezier;
    const animation3d::Track3D track = curved ? source.resampled(kCurveKeys, source.getStartTime(), source.getEndTime()) : source;
    const std::vector<float> values = track.getValues();
    const std::size_t held = track.getComponentCount();
    const std::size_t taken = channel.components != 0 ? channel.components : held;
    const std::size_t keys = track.getKeyCount();

    // One key makes no spline, and the keys of a spline hold a tangent on each side of the value.
    const bool cubic = track.getInterpolation() == Interpolation::CubicSpline;
    const bool spline = cubic && keys > 1;
    std::vector<float> seconds(track.getTimes().begin(), track.getTimes().end());
    std::vector<float> written;
    written.reserve((keys + 1) * taken * (spline ? 3 : 1));
    for (std::size_t key = 0; key < keys; ++key) {
        // The times of glTF rise from key to key, while two keys of a track may share a time.
        if (key > 0 && seconds[key] <= seconds[key - 1]) {
            seconds[key] = std::nextafter(seconds[key - 1], std::numeric_limits<float>::max());
        }

        for (std::size_t slot = 0; slot < (cubic ? 3 : 1); ++slot) {
            const bool value = !cubic || slot == 1;
            if (!value && !spline) {
                continue;
            }

            const std::size_t first = (key * (cubic ? 3 : 1) + slot) * held;
            float length = 1.0F;
            if (value && track.getType() == Type::Quat) {
                length = math::Vec4{values[first], values[first + 1], values[first + 2], values[first + 3]}.getLength();
            }

            for (std::size_t component = 0; component < taken; ++component) {
                const float scale = component < channel.scale.size() ? channel.scale[component] : 1.0F;
                written.push_back(values[first + component] * scale / length);
            }
        }
    }

    if (duration > seconds.back()) {
        seconds.push_back(duration);
        const std::size_t last = written.size() - taken * (spline ? 2 : 1);
        const std::vector<float> end(written.begin() + static_cast<std::ptrdiff_t>(last), written.begin() + static_cast<std::ptrdiff_t>(last + taken));
        if (spline) {
            std::fill(written.end() - static_cast<std::ptrdiff_t>(taken), written.end(), 0.0F);
            written.insert(written.end(), taken, 0.0F);
        }

        written.insert(written.end(), end.begin(), end.end());
        if (spline) {
            written.insert(written.end(), taken, 0.0F);
        }
    }

    const auto [entry, added] = times.try_emplace(seconds, 0);
    if (added) {
        entry->second = accessors.addFloats(seconds, gltf::GltfAccessor3D::Type::Scalar, ModelAccessors3D::Use::Values, true);
    }

    gltf::GltfAnimation3D::Sampler sampler;
    sampler.input = entry->second;
    sampler.interpolation = spline ? Interpolation::CubicSpline : cubic ? Interpolation::Step : track.getInterpolation();
    if (track.getType() == Type::Boolean) {
        std::vector<std::uint8_t> flags;
        flags.reserve(written.size());
        for (const float value : written) {
            flags.push_back(value != 0.0F ? 1 : 0);
        }

        sampler.interpolation = Interpolation::Step;
        sampler.output = accessors.addFlags(flags);
    } else {
        constexpr std::array kTypes{gltf::GltfAccessor3D::Type::Scalar, gltf::GltfAccessor3D::Type::Vec2, gltf::GltfAccessor3D::Type::Vec3, gltf::GltfAccessor3D::Type::Vec4};
        const gltf::GltfAccessor3D::Type type = track.getType() == Type::Weights ? gltf::GltfAccessor3D::Type::Scalar : kTypes[taken - 1];
        sampler.output = accessors.addFloats(written, type, ModelAccessors3D::Use::Values);
    }

    animation.samplers.push_back(std::move(sampler));
    return animation.samplers.size() - 1;
}

} // namespace haylen::graphics3d
