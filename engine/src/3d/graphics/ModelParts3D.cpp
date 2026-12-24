#include "3d/graphics/ModelParts3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/graphics/CameraComponent3D.hpp"
#include "3d/graphics/LightComponent3D.hpp"
#include "3d/graphics/MaterialPointer3D.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelMedia3D.hpp"
#include "3d/graphics/ModelRoot3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

ModelParts3D::ModelParts3D(Model3D source, const ModelNodes3D& tree, const ModelInstancer3D::Types& kinds, ModelCopies3D& store, ModelMedia3D& playing) : model(std::move(source)), nodes(tree), types(kinds), copies(store), media(playing) {
    const gltf::GltfDocument3D& objects = *model.getObjects();
    cameras = objects.cameras;
    lights = objects.lights;
    imageLights = objects.imageLights;
    for (const gltf::GltfNode3D& node : objects.nodes) {
        profileLights.push_back(node.profileLight);
    }
}

math::Vec4 ModelParts3D::read(const gltf::GltfAnimationPointer3D& pointer) const {
    using Property = gltf::GltfAnimationPointer3D::Property;
    if (pointer.object == gltf::GltfAnimationPointer3D::Object::Material) {
        return MaterialPointer3D::read(copies.getShownMaterial(ModelRoot3D::of(nodes.getRoot()), pointer.index).getOptions(), pointer);
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::Texture) {
        const ModelRoot3D root = ModelRoot3D::of(nodes.getRoot());
        const bool loop = pointer.property == Property::VideoLoop;
        const float value = loop ? (media.videos.isLooping(root, pointer.index) ? 1.0F : 0.0F) : static_cast<float>(media.videos.getPlayhead(root, pointer.index));
        return {value, 0.0F, 0.0F, 0.0F};
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::AudioSource || pointer.object == gltf::GltfAnimationPointer3D::Object::AudioNode) {
        return {media.voices.read(ModelRoot3D::of(nodes.getRoot()), pointer), 0.0F, 0.0F, 0.0F};
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::Camera) {
        gltf::GltfCamera3D camera = cameras.at(pointer.index);
        return {findCameraValue(camera, pointer.property), 0.0F, 0.0F, 0.0F};
    }

    const gltf::GltfLight3D& light = lights.at(pointer.index);
    switch (pointer.property) {
    case Property::Color:
        return {light.color.x, light.color.y, light.color.z, 0.0F};
    case Property::Range:
        return {light.range.value_or(0.0F), 0.0F, 0.0F, 0.0F};
    case Property::SpotInnerConeAngle:
        return {light.spot.innerConeAngle, 0.0F, 0.0F, 0.0F};
    case Property::SpotOuterConeAngle:
        return {light.spot.outerConeAngle, 0.0F, 0.0F, 0.0F};
    default:
        return {light.intensity, 0.0F, 0.0F, 0.0F};
    }
}

bool ModelParts3D::write(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) {
    if (pointer.object == gltf::GltfAnimationPointer3D::Object::Material) {
        return writeMaterial(pointer, value);
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::Texture) {
        return writeVideo(pointer, value.x);
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::AudioSource || pointer.object == gltf::GltfAnimationPointer3D::Object::AudioNode) {
        return media.voices.write(ModelRoot3D::of(nodes.getRoot()), pointer, value.x);
    }

    if (pointer.object == gltf::GltfAnimationPointer3D::Object::Light) {
        if (!writeLight(lights.at(pointer.index), pointer, value)) {
            return false;
        }

        showLight(pointer.index);
        return true;
    }

    gltf::GltfCamera3D& camera = cameras.at(pointer.index);
    if (!fits(camera, pointer.property, value.x)) {
        return false;
    }

    findCameraValue(camera, pointer.property) = value.x;
    showCamera(pointer.index);
    return true;
}

// A node with a punctual light besides holds the light of its profile on the child that the model places after the nodes of the file.
bool ModelParts3D::setProfileLight(std::size_t node, const gltf::GltfNode3D::ProfileLight& value) {
    if (value.multiplier < 0.0F || std::min({value.color.x, value.color.y, value.color.z}) < 0.0F) {
        return false;
    }

    profileLights.at(node) = value;
    std::size_t holder = node;
    if (model.getObjects()->nodes[node].light) {
        const std::span<const ModelData3D::Node> all = model.getNodes();
        const auto child = std::find_if(all.begin() + static_cast<std::ptrdiff_t>(nodes.size()), all.end(), [node](const ModelData3D::Node& entry) { return entry.parent == node; });
        holder = static_cast<std::size_t>(child - all.begin());
    }

    const nodes3d::Node3D& placed = nodes.getPlaced(holder);
    const nodes::Component component = placed.isValid() ? placed.findComponent(types.light) : nodes::Component();
    if (!component.isValid()) {
        return true;
    }

    lighting3d::Light3D light = LightComponent3D::getLight(component);
    if (light.profile) {
        const lighting3d::Light3D made = ModelData3D::readProfileLight(value, *light.profile);
        light.color = made.color;
        light.intensity = made.intensity;
        light.range = made.range;
        LightComponent3D::setLight(component, light);
    }

    return true;
}

bool ModelParts3D::setImageLight(std::size_t light, float intensity, math::Quat rotation) {
    if (intensity < 0.0F) {
        return false;
    }

    gltf::GltfImageLight3D& entry = imageLights.at(light);
    entry.intensity = intensity;
    entry.rotation = rotation;
    const gltf::GltfDocument3D& objects = *model.getObjects();
    const bool shows = !objects.scenes.empty() && objects.scenes[objects.scene.value_or(0)].imageLight == light;
    if (shows && model.getEnvironment()) {
        lighting3d::Environment3D environment = *model.getEnvironment();
        lighting3d::Environment3D::Options options = environment.getOptions();
        options.intensity = intensity;
        options.ambientIntensity = intensity;
        options.rotation = rotation;
        environment.setOptions(options);
    }

    return true;
}

// A pointer names a property of the projection that its camera has, and the aspect ratio and the far plane of a perspective only where the file gives them.
float& ModelParts3D::findCameraValue(gltf::GltfCamera3D& camera, gltf::GltfAnimationPointer3D::Property property) {
    using Property = gltf::GltfAnimationPointer3D::Property;
    switch (property) {
    case Property::OrthographicXmag:
        return camera.orthographic.xmag;
    case Property::OrthographicYmag:
        return camera.orthographic.ymag;
    case Property::OrthographicZnear:
        return camera.orthographic.znear;
    case Property::OrthographicZfar:
        return camera.orthographic.zfar;
    case Property::PerspectiveAspectRatio:
        return camera.perspective.aspectRatio.value();
    case Property::PerspectiveZnear:
        return camera.perspective.znear;
    case Property::PerspectiveZfar:
        return camera.perspective.zfar.value();
    default:
        return camera.perspective.yfov;
    }
}

bool ModelParts3D::fits(const gltf::GltfCamera3D& camera, gltf::GltfAnimationPointer3D::Property property, float value) noexcept {
    using Property = gltf::GltfAnimationPointer3D::Property;
    if (camera.type == gltf::GltfCamera3D::Type::Orthographic) {
        const bool plane = property == Property::OrthographicZnear || property == Property::OrthographicZfar;
        return plane ? value >= 0.0F : value > 0.0F;
    }

    return value > 0.0F && (property != Property::PerspectiveYfov || value < math::Math::kPi);
}

bool ModelParts3D::writeLight(gltf::GltfLight3D& light, const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) const {
    using Property = gltf::GltfAnimationPointer3D::Property;
    switch (pointer.property) {
    case Property::Color:
        if (std::min({value.x, value.y, value.z}) < 0.0F) {
            return false;
        }

        light.color = {value.x, value.y, value.z};
        return true;
    case Property::Range:
        if (value.x <= 0.0F) {
            return false;
        }

        light.range = value.x;
        return true;
    case Property::SpotInnerConeAngle:
    case Property::SpotOuterConeAngle:
        if (!math::AngleLimit::quarterTurn().holds(value.x)) {
            return false;
        }

        (pointer.property == Property::SpotInnerConeAngle ? light.spot.innerConeAngle : light.spot.outerConeAngle) = math::AngleLimit::quarterTurn().toExact(value.x);
        return true;
    default:
        if (value.x < 0.0F) {
            return false;
        }

        light.intensity = value.x;
        return true;
    }
}

bool ModelParts3D::writeVideo(const gltf::GltfAnimationPointer3D& pointer, float value) const {
    const ModelRoot3D root = ModelRoot3D::of(nodes.getRoot());
    if (pointer.property == gltf::GltfAnimationPointer3D::Property::VideoLoop) {
        media.videos.setLooping(root, pointer.index, value != 0.0F);
        return true;
    }

    if (value < 0.0F) {
        return false;
    }

    media.videos.setPlayhead(root, pointer.index, value);
    return true;
}

// The material of this copy alone takes the value, and what the material refuses leaves it as it was.
bool ModelParts3D::writeMaterial(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) const {
    Material3D material = copies.getAnimatedMaterial(ModelRoot3D::of(nodes.getRoot()), pointer.index);
    Material3D::Options options = material.getOptions();
    MaterialPointer3D::write(options, pointer, value);
    if (options == material.getOptions()) {
        return true;
    }

    try {
        material.setOptions(options);
    } catch (const std::invalid_argument&) {
        return false;
    }

    return true;
}

void ModelParts3D::showCamera(std::size_t camera) const {
    const gltf::GltfCamera3D& source = cameras[camera];
    const ModelData3D::Camera view = ModelData3D::readCamera(source);
    if (view.nearPlane >= view.farPlane) {
        return;
    }

    const std::vector<gltf::GltfNode3D>& all = model.getObjects()->nodes;
    for (std::size_t node = 0; node < all.size(); ++node) {
        const nodes3d::Node3D& placed = nodes.getPlaced(node);
        const nodes::Component component = all[node].camera == camera && placed.isValid() ? placed.findComponent(types.camera) : nodes::Component();
        if (!component.isValid()) {
            continue;
        }

        Camera3D shown = CameraComponent3D::getCamera(component);
        shown.fieldOfView = view.fieldOfView;
        shown.orthographicSize = view.orthographicSize;
        shown.nearPlane = view.nearPlane;
        shown.farPlane = view.farPlane;
        CameraComponent3D::setCamera(component, std::move(shown));
    }
}

void ModelParts3D::showLight(std::size_t light) const {
    const gltf::GltfLight3D& source = lights[light];
    if (source.type == gltf::GltfLight3D::Type::Spot && source.spot.innerConeAngle >= source.spot.outerConeAngle) {
        return;
    }

    const lighting3d::Light3D made = ModelData3D::readLight(source);
    const std::vector<gltf::GltfNode3D>& all = model.getObjects()->nodes;
    for (std::size_t node = 0; node < all.size(); ++node) {
        const nodes3d::Node3D& placed = nodes.getPlaced(node);
        const nodes::Component component = all[node].light == light && placed.isValid() ? placed.findComponent(types.light) : nodes::Component();
        if (!component.isValid()) {
            continue;
        }

        // The shadow map of a spot light covers a cone below a right angle, so a light that the app gave shadows keeps the cone it has at one.
        lighting3d::Light3D shown = LightComponent3D::getLight(component);
        if (shown.castsShadows && made.outerConeAngle >= math::Math::kPi * 0.5F) {
            continue;
        }

        shown.color = made.color;
        shown.intensity = made.intensity;
        shown.range = made.range;
        shown.innerConeAngle = made.innerConeAngle;
        shown.outerConeAngle = made.outerConeAngle;
        LightComponent3D::setLight(component, shown);
    }
}

} // namespace haylen::graphics3d
