#include "3d/graphics/ModelBehaviorTarget3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <utility>

#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ModelObjects3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

ModelBehaviorTarget3D::ModelBehaviorTarget3D(const ModelCopies3D::Placed& copy, const nodes3d::Node3D& root, const ModelInstancer3D::Types& kinds, ModelCopies3D& copies, ModelMedia3D& media, const Renderer3D& drawing) : model(copy.model), nodes(model, root, copy.nodes, kinds), parts(model, nodes, kinds, copies, media), types(kinds), renderer(drawing), animations(model.getClips().size()) {
    for (std::size_t index = 0; index < animations.size(); ++index) {
        const std::span<const animation3d::Track3D> tracks = model.getClips()[index]->getTracks();
        float start = tracks.empty() ? 0.0F : std::numeric_limits<float>::max();
        for (const animation3d::Track3D& track : tracks) {
            start = std::min(start, track.getStartTime());
        }

        animations[index].range = {.start = start, .end = model.getClips()[index]->getDuration()};
    }
}

std::optional<nodes3d::BehaviorTarget3D::Property> ModelBehaviorTarget3D::findProperty(std::string_view pointer) {
    if (const auto known = found.find(pointer); known != found.end()) {
        return slots[known->second].property;
    }

    std::optional<Slot> slot = makeSlot(pointer);
    if (!slot) {
        return std::nullopt;
    }

    slot->property.id = slots.size();
    slot->text = pointer;
    found.emplace(slot->text, slots.size());
    slots.push_back(std::move(*slot));
    return slots.back().property;
}

nodes3d::BehaviorValue3D ModelBehaviorTarget3D::getProperty(const Property& property) {
    const Slot& slot = slots.at(static_cast<std::size_t>(property.id));
    switch (slot.kind) {
    case Kind::Constant:
        return slot.constant;
    case Kind::Object:
        return readObject(slot.pointer);
    case Kind::Weight:
        return Value::fromFloat(nodes.getWeights(slot.index)[slot.weight]);
    case Kind::Matrix:
        return Value::fromMat4(nodes.getTransform(slot.index).toMatrix());
    case Kind::GlobalMatrix:
        return Value::fromMat4(nodes.getGlobalMatrix(slot.index));
    case Kind::ProfileColor:
        return Value::fromVec3(parts.getProfileLight(slot.index).color);
    case Kind::ProfileMultiplier:
        return Value::fromFloat(parts.getProfileLight(slot.index).multiplier);
    case Kind::EnvironmentIntensity:
        return Value::fromFloat(parts.getImageLight(slot.index).intensity);
    case Kind::EnvironmentRotation:
        return Value::fromQuat(parts.getImageLight(slot.index).rotation);
    default:
        return readView(slot.kind);
    }
}

// The numbers of a graph are doubles, so one past the range of the scene is no finite number here.
void ModelBehaviorTarget3D::setProperty(const Property& property, const nodes3d::BehaviorValue3D& value) {
    Slot& slot = slots.at(static_cast<std::size_t>(property.id));
    Value taken = value;
    const auto numbers = std::span(taken.numbers).first(Value::getCount(value.type));
    bool valid = std::ranges::all_of(numbers, [](double number) { return std::isfinite(static_cast<float>(number)); });
    if (valid && property.rotation) {
        const double length = std::sqrt((numbers[0] * numbers[0]) + (numbers[1] * numbers[1]) + (numbers[2] * numbers[2]) + (numbers[3] * numbers[3]));
        valid = length > 1e-6;
        std::ranges::transform(numbers, numbers.begin(), [length](double number) { return number / length; });
    }

    if ((valid && write(slot, taken)) || slot.warned) {
        return;
    }

    slot.warned = true;
    core::Log::warning("The behavior graph of \"{}\" gave \"{}\" the value {}, which it never takes, so it keeps the value it has. Correct the graph in the tool that made the file.", model.getFile(), slot.text, value.toText());
}

std::size_t ModelBehaviorTarget3D::getNodeCount() const {
    return nodes.size();
}

std::optional<std::size_t> ModelBehaviorTarget3D::getParent(std::size_t node) const {
    return nodes.getParent(node);
}

std::size_t ModelBehaviorTarget3D::getAnimationCount() const {
    return animations.size();
}

nodes3d::BehaviorTarget3D::AnimationRange ModelBehaviorTarget3D::getAnimationRange(std::size_t animation) const {
    return animations.at(animation).range;
}

void ModelBehaviorTarget3D::applyAnimation(std::size_t animation, double time) {
    bind(animation);
    for (Track& track : animations[animation].tracks) {
        sampled.resize(track.source->getComponentCount());
        track.source->sample(static_cast<float>(time), sampled, track.cursor);
        if (track.pointer.property == gltf::GltfAnimationPointer3D::Property::Weights) {
            nodes.setWeights(track.pointer.index, sampled);
            continue;
        }

        std::array<float, 4> numbers{};
        std::ranges::copy(std::span(sampled).first(std::min(sampled.size(), numbers.size())), numbers.begin());
        numbers[0] *= track.scale;
        static_cast<void>(writeObject(track.pointer, {numbers[0], numbers[1], numbers[2], numbers[3]}));
    }
}

void ModelBehaviorTarget3D::sendEvent(std::size_t event, std::span<const nodes3d::BehaviorValue3D> values) {
    sent.push_back({.event = event, .firstValue = sentValues.size(), .valueCount = values.size()});
    sentValues.insert(sentValues.end(), values.begin(), values.end());
}

// A graph that writes a message in every frame fills no log: past a count of one update it says once that more came.
void ModelBehaviorTarget3D::logMessage(std::int32_t severity, std::string_view message) {
    constexpr std::size_t kMaxMessages = 16;
    ++messageCount;
    if (messageCount <= kMaxMessages) {
        core::Log::info("The behavior graph of \"{}\" says, with severity {}: {}", model.getFile(), severity, message);
    } else if (messageCount == kMaxMessages + 1) {
        core::Log::info("The behavior graph of \"{}\" wrote more messages in this frame, which the log leaves out.", model.getFile());
    }
}

void ModelBehaviorTarget3D::clearSent() noexcept {
    sent.clear();
    sentValues.clear();
    messageCount = 0;
}

// A root with a scale of 0 has no inverse, and the graph then takes the point as the world gives it.
math::Vec3 ModelBehaviorTarget3D::toCopy(math::Vec3 point) const {
    const math::Mat4 world = nodes.getRoot().isValid() ? nodes.getRoot().getWorldMatrix() : math::Mat4::identity();
    return world.isInvertible() ? world.getAffineInverse().apply(point) : point;
}

std::optional<ModelBehaviorTarget3D::Slot> ModelBehaviorTarget3D::makeSlot(std::string_view pointer) const {
    if (const std::optional<Value> constant = ModelObjects3D::find(*model.getObjects(), pointer)) {
        return Slot{.kind = Kind::Constant, .property = {.type = constant->type}, .constant = *constant};
    }

    if (std::optional<Slot> slot = makeNodeSlot(pointer)) {
        return slot;
    }

    if (std::optional<Slot> slot = makeEnvironmentSlot(pointer)) {
        return slot;
    }

    if (std::optional<Slot> slot = makeViewSlot(pointer)) {
        return slot;
    }

    return makeObjectSlot(pointer);
}

std::optional<ModelBehaviorTarget3D::Slot> ModelBehaviorTarget3D::makeNodeSlot(std::string_view pointer) const {
    ModelObjects3D::Indices at{};
    const std::vector<gltf::GltfNode3D>& all = model.getObjects()->nodes;
    if (ModelObjects3D::matches(pointer, "/nodes/#/weights/#", at)) {
        const bool holds = at[0] < all.size() && at[1] < nodes.getWeights(at[0]).size();
        return holds ? std::optional(Slot{.kind = Kind::Weight, .property = {.type = Type::Float, .writable = true}, .index = at[0], .weight = at[1]}) : std::nullopt;
    }

    for (const auto& [path, kind] : NodePaths::kNames) {
        if (!ModelObjects3D::matches(pointer, path, at)) {
            continue;
        }

        const bool profile = kind == Kind::ProfileColor || kind == Kind::ProfileMultiplier;
        const bool holds = at[0] < all.size() && (!profile || all[at[0]].profileLight);
        return holds ? std::optional(Slot{.kind = kind, .property = {.type = getType(kind), .writable = profile}, .index = at[0]}) : std::nullopt;
    }

    return std::nullopt;
}

std::optional<ModelBehaviorTarget3D::Slot> ModelBehaviorTarget3D::makeEnvironmentSlot(std::string_view pointer) const {
    ModelObjects3D::Indices at{};
    for (const auto& [path, kind] : EnvironmentPaths::kNames) {
        if (ModelObjects3D::matches(pointer, path, at) && at[0] < model.getObjects()->imageLights.size()) {
            return Slot{.kind = kind, .property = {.type = getType(kind), .writable = true, .rotation = kind == Kind::EnvironmentRotation}, .index = at[0]};
        }
    }

    return std::nullopt;
}

std::optional<ModelBehaviorTarget3D::Slot> ModelBehaviorTarget3D::makeViewSlot(std::string_view pointer) {
    constexpr std::string_view kCamera = "/extensions/KHR_interactivity/activeCamera/";
    if (!pointer.starts_with(kCamera)) {
        return std::nullopt;
    }

    const std::optional<Kind> kind = ViewPaths::fromName(pointer.substr(kCamera.size()));
    return kind ? std::optional(Slot{.kind = *kind, .property = {.type = getType(*kind), .rotation = *kind == Kind::ViewRotation}}) : std::nullopt;
}

ModelBehaviorTarget3D::Type ModelBehaviorTarget3D::getType(Kind kind) noexcept {
    switch (kind) {
    case Kind::Matrix:
    case Kind::GlobalMatrix:
        return Type::Float4x4;
    case Kind::ProfileColor:
    case Kind::ViewPosition:
        return Type::Float3;
    case Kind::EnvironmentRotation:
    case Kind::ViewRotation:
        return Type::Float4;
    default:
        return Type::Float;
    }
}

std::optional<ModelBehaviorTarget3D::Slot> ModelBehaviorTarget3D::makeObjectSlot(std::string_view pointer) const {
    const std::optional<gltf::GltfAnimationPointer3D> named = gltf::GltfAnimationPointer3D::parse(pointer);
    if (!named || !holds(*named)) {
        return std::nullopt;
    }

    const bool rotation = named->object == gltf::GltfAnimationPointer3D::Object::Node && named->property == gltf::GltfAnimationPointer3D::Property::Rotation;
    return Slot{.kind = Kind::Object, .property = {.type = readObject(*named).type, .writable = true, .rotation = rotation}, .pointer = *named};
}

bool ModelBehaviorTarget3D::holds(const gltf::GltfAnimationPointer3D& pointer) const {
    const gltf::GltfDocument3D& objects = *model.getObjects();
    switch (pointer.object) {
    case gltf::GltfAnimationPointer3D::Object::Node:
        return pointer.index < objects.nodes.size() && holdsNode(pointer);
    case gltf::GltfAnimationPointer3D::Object::Camera:
        return pointer.index < objects.cameras.size() && holdsCamera(pointer);
    case gltf::GltfAnimationPointer3D::Object::Light:
        return pointer.index < objects.lights.size() && holdsLight(pointer);
    case gltf::GltfAnimationPointer3D::Object::Material:
        return pointer.index < objects.materials.size() && pointer.isHeldBy(objects.materials[pointer.index]);
    case gltf::GltfAnimationPointer3D::Object::Texture:
        return pointer.index < objects.textures.size() && objects.textures[pointer.index].video;
    case gltf::GltfAnimationPointer3D::Object::AudioSource:
        return pointer.index < objects.audioSources.size();
    case gltf::GltfAnimationPointer3D::Object::AudioNode:
        return pointer.graph < objects.audioGraphs.size() && pointer.index < objects.audioGraphs[pointer.graph].graph.nodes.size();
    case gltf::GltfAnimationPointer3D::Object::Mesh:
        break;
    }

    return false;
}

// The weights of a node are properties of their own each, and a node with a static matrix has no rotation and no scale that anything may change.
bool ModelBehaviorTarget3D::holdsNode(const gltf::GltfAnimationPointer3D& pointer) const {
    using PointerProperty = gltf::GltfAnimationPointer3D::Property;
    const gltf::GltfNode3D& node = model.getObjects()->nodes[pointer.index];
    switch (pointer.property) {
    case PointerProperty::Translation:
        return true;
    case PointerProperty::Rotation:
    case PointerProperty::Scale:
        return !node.matrix;
    case PointerProperty::Visible:
        return node.extensions.contains("KHR_node_visibility");
    case PointerProperty::Selectable:
        return node.extensions.contains("KHR_node_selectability");
    case PointerProperty::Hoverable:
        return node.extensions.contains("KHR_node_hoverability");
    default:
        return false;
    }
}

bool ModelBehaviorTarget3D::holdsCamera(const gltf::GltfAnimationPointer3D& pointer) const {
    using PointerProperty = gltf::GltfAnimationPointer3D::Property;
    const gltf::GltfCamera3D& camera = model.getObjects()->cameras[pointer.index];
    const bool orthographic = camera.type == gltf::GltfCamera3D::Type::Orthographic;
    switch (pointer.property) {
    case PointerProperty::OrthographicXmag:
    case PointerProperty::OrthographicYmag:
    case PointerProperty::OrthographicZnear:
    case PointerProperty::OrthographicZfar:
        return orthographic;
    case PointerProperty::PerspectiveAspectRatio:
        return !orthographic && camera.perspective.aspectRatio;
    case PointerProperty::PerspectiveZfar:
        return !orthographic && camera.perspective.zfar;
    default:
        return !orthographic;
    }
}

bool ModelBehaviorTarget3D::holdsLight(const gltf::GltfAnimationPointer3D& pointer) const {
    using PointerProperty = gltf::GltfAnimationPointer3D::Property;
    const gltf::GltfLight3D& light = model.getObjects()->lights[pointer.index];
    switch (pointer.property) {
    case PointerProperty::Range:
        return light.range.has_value();
    case PointerProperty::SpotInnerConeAngle:
    case PointerProperty::SpotOuterConeAngle:
        return light.type == gltf::GltfLight3D::Type::Spot;
    default:
        return true;
    }
}

nodes3d::BehaviorValue3D ModelBehaviorTarget3D::readObject(const gltf::GltfAnimationPointer3D& pointer) const {
    using PointerProperty = gltf::GltfAnimationPointer3D::Property;
    if (pointer.object != gltf::GltfAnimationPointer3D::Object::Node) {
        const math::Vec4 value = parts.read(pointer);
        if (pointer.isBoolean()) {
            return Value::fromBool(value.x != 0.0F);
        }

        switch (pointer.getType()) {
        case gltf::GltfAccessor3D::Type::Vec2:
            return Value::fromVec2({value.x, value.y});
        case gltf::GltfAccessor3D::Type::Vec3:
            return Value::fromVec3({value.x, value.y, value.z});
        case gltf::GltfAccessor3D::Type::Vec4:
            return Value::fromVec4(value);
        default:
            return Value::fromFloat(value.x);
        }
    }

    switch (pointer.property) {
    case PointerProperty::Rotation:
        return Value::fromQuat(nodes.getTransform(pointer.index).rotation);
    case PointerProperty::Scale:
        return Value::fromVec3(nodes.getTransform(pointer.index).scale);
    case PointerProperty::Visible:
        return Value::fromBool(nodes.isVisible(pointer.index));
    case PointerProperty::Selectable:
        return Value::fromBool(nodes.isAllowed(pointer.index, ModelNodes3D::Action::Select));
    case PointerProperty::Hoverable:
        return Value::fromBool(nodes.isAllowed(pointer.index, ModelNodes3D::Action::Hover));
    default:
        return Value::fromVec3(nodes.getTransform(pointer.index).position);
    }
}

// The camera of a copy that no view of the last frame showed has no values, and neither has a property of the projection that the camera does not use.
nodes3d::BehaviorValue3D ModelBehaviorTarget3D::readView(Kind kind) const {
    const nodes3d::Node3D& root = nodes.getRoot();
    const std::shared_ptr<RenderWorld3D> world = root.isValid() ? static_cast<const MeshComponent3D&>(*types.mesh).find(root.getTree()) : nullptr;
    const Renderer3D::ActiveView* view = world ? renderer.findActiveView(*world) : nullptr;
    constexpr double kMissing = std::numeric_limits<double>::quiet_NaN();
    if (kind == Kind::ViewPosition) {
        return view != nullptr ? Value::fromVec3(toCopy(view->position)) : Value::getDefault(Type::Float3);
    }

    if (kind == Kind::ViewRotation) {
        return view != nullptr ? Value::fromQuat(math::Transform3D{.rotation = root.getWorldRotation(), .scale = root.getWorldScale()}.applyInverseRotation(view->rotation)) : Value::getDefault(Type::Float4);
    }

    const bool ofOrthographic = kind >= Kind::ViewXmag;
    if (view == nullptr || view->orthographic != ofOrthographic) {
        return Value::fromFloat(kMissing);
    }

    switch (kind) {
    case Kind::ViewAspectRatio:
        return Value::fromFloat(view->reach.x / view->reach.y);
    case Kind::ViewYfov:
        return Value::fromFloat(2.0 * std::atan(static_cast<double>(view->reach.y)));
    case Kind::ViewXmag:
        return Value::fromFloat(view->reach.x);
    case Kind::ViewYmag:
        return Value::fromFloat(view->reach.y);
    case Kind::ViewPerspectiveZnear:
    case Kind::ViewOrthographicZnear:
        return Value::fromFloat(view->nearPlane);
    default:
        return Value::fromFloat(view->farPlane);
    }
}

bool ModelBehaviorTarget3D::write(const Slot& slot, const Value& value) {
    switch (slot.kind) {
    case Kind::Object:
        return writeObject(slot.pointer, value.getVec4());
    case Kind::Weight: {
        const std::span<const float> held = nodes.getWeights(slot.index);
        sampled.assign(held.begin(), held.end());
        sampled[slot.weight] = static_cast<float>(value.getFloat());
        nodes.setWeights(slot.index, sampled);
        return true;
    }
    case Kind::ProfileColor:
    case Kind::ProfileMultiplier: {
        gltf::GltfNode3D::ProfileLight light = parts.getProfileLight(slot.index);
        if (slot.kind == Kind::ProfileColor) {
            light.color = value.getVec3();
        } else {
            light.multiplier = static_cast<float>(value.getFloat());
        }

        return parts.setProfileLight(slot.index, light);
    }
    case Kind::EnvironmentIntensity:
        return parts.setImageLight(slot.index, static_cast<float>(value.getFloat()), parts.getImageLight(slot.index).rotation);
    case Kind::EnvironmentRotation:
        return parts.setImageLight(slot.index, parts.getImageLight(slot.index).intensity, value.getQuat());
    default:
        return false;
    }
}

bool ModelBehaviorTarget3D::writeObject(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) {
    return pointer.object == gltf::GltfAnimationPointer3D::Object::Node ? writeNode(pointer, value) : parts.write(pointer, value);
}

bool ModelBehaviorTarget3D::writeNode(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) {
    using PointerProperty = gltf::GltfAnimationPointer3D::Property;
    switch (pointer.property) {
    case PointerProperty::Translation:
        nodes.setPosition(pointer.index, {value.x, value.y, value.z});
        return true;
    case PointerProperty::Rotation:
        nodes.setRotation(pointer.index, {value.x, value.y, value.z, value.w});
        return true;
    case PointerProperty::Scale:
        nodes.setScale(pointer.index, {value.x, value.y, value.z});
        return true;
    case PointerProperty::Visible:
        nodes.setVisible(pointer.index, value.x != 0.0F);
        return true;
    case PointerProperty::Selectable:
        nodes.setAllowed(pointer.index, ModelNodes3D::Action::Select, value.x != 0.0F);
        return true;
    case PointerProperty::Hoverable:
        nodes.setAllowed(pointer.index, ModelNodes3D::Action::Hover, value.x != 0.0F);
        return true;
    default:
        return false;
    }
}

void ModelBehaviorTarget3D::bind(std::size_t index) {
    Animation& animation = animations.at(index);
    if (animation.bound) {
        return;
    }

    animation.bound = true;
    for (const animation3d::Track3D& track : model.getClips()[index]->getTracks()) {
        bindTrack(track, animation.tracks);
    }
}

// A clip names the nodes of its file by the names that the model keeps for them, and the property of a material, a video or a sound by its pointer.
void ModelBehaviorTarget3D::bindTrack(const animation3d::Track3D& track, std::vector<Track>& tracks) const {
    const std::string_view property = track.getProperty();
    if (property == animation3d::Clip3D::kMaterialTrack || property == animation3d::Clip3D::kVideoTrack || property == animation3d::Clip3D::kSoundTrack) {
        const std::optional<gltf::GltfAnimationPointer3D> pointer = gltf::GltfAnimationPointer3D::parse(track.getTarget());
        if (pointer && holds(*pointer)) {
            tracks.push_back({.source = &track, .pointer = *pointer});
        }

        return;
    }

    const std::span<const ModelData3D::Node> all = model.getNodes().first(nodes.size());
    const auto node = std::ranges::find(all, track.getTarget(), &ModelData3D::Node::name);
    if (node == all.end()) {
        return;
    }

    const std::optional<gltf::GltfAnimationPointer3D> pointer = findKeyed(static_cast<std::size_t>(node - all.begin()), property);
    if (pointer && (pointer->property == gltf::GltfAnimationPointer3D::Property::Weights || holds(*pointer))) {
        tracks.push_back({.source = &track, .pointer = *pointer, .scale = pointer->property == gltf::GltfAnimationPointer3D::Property::OrthographicYmag ? 0.5F : 1.0F});
    }
}

std::optional<gltf::GltfAnimationPointer3D> ModelBehaviorTarget3D::findKeyed(std::size_t index, std::string_view property) const {
    using Object = gltf::GltfAnimationPointer3D::Object;
    using PointerProperty = gltf::GltfAnimationPointer3D::Property;
    struct Keyed {
        std::string_view name{};
        Object object = Object::Node;
        PointerProperty property = PointerProperty::Translation;
    };

    constexpr std::array<Keyed, 16> kKeyed{{
        {"position", Object::Node, PointerProperty::Translation},
        {"rotation", Object::Node, PointerProperty::Rotation},
        {"scale", Object::Node, PointerProperty::Scale},
        {"weights", Object::Node, PointerProperty::Weights},
        {"visible", Object::Node, PointerProperty::Visible},
        {"selectable", Object::Node, PointerProperty::Selectable},
        {"hoverable", Object::Node, PointerProperty::Hoverable},
        {"camera3d.fieldOfView", Object::Camera, PointerProperty::PerspectiveYfov},
        {"camera3d.orthographicSize", Object::Camera, PointerProperty::OrthographicYmag},
        {"camera3d.nearPlane", Object::Camera, PointerProperty::PerspectiveZnear},
        {"camera3d.farPlane", Object::Camera, PointerProperty::PerspectiveZfar},
        {"light3d.color", Object::Light, PointerProperty::Color},
        {"light3d.intensity", Object::Light, PointerProperty::Intensity},
        {"light3d.range", Object::Light, PointerProperty::Range},
        {"light3d.innerConeAngle", Object::Light, PointerProperty::SpotInnerConeAngle},
        {"light3d.outerConeAngle", Object::Light, PointerProperty::SpotOuterConeAngle},
    }};
    const auto keyed = std::ranges::find(kKeyed, property, &Keyed::name);
    if (keyed == kKeyed.end()) {
        return std::nullopt;
    }

    if (keyed->object == Object::Node) {
        return gltf::GltfAnimationPointer3D{.object = Object::Node, .index = index, .property = keyed->property};
    }

    const gltf::GltfDocument3D& objects = *model.getObjects();
    const std::optional<std::size_t> part = keyed->object == Object::Camera ? objects.nodes[index].camera : objects.nodes[index].light;
    if (!part) {
        return std::nullopt;
    }

    // Both projections of a camera take their planes from the same property of the component.
    gltf::GltfAnimationPointer3D pointer{.object = keyed->object, .index = *part, .property = keyed->property};
    const bool orthographic = keyed->object == Object::Camera && objects.cameras[*part].type == gltf::GltfCamera3D::Type::Orthographic;
    if (orthographic && pointer.property == PointerProperty::PerspectiveZnear) {
        pointer.property = PointerProperty::OrthographicZnear;
    } else if (orthographic && pointer.property == PointerProperty::PerspectiveZfar) {
        pointer.property = PointerProperty::OrthographicZfar;
    }

    return pointer;
}

} // namespace haylen::graphics3d
