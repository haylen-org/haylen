#include "haylen/3d/graphics/ModelData3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/GltfMaterial3D.hpp"
#include "3d/graphics/GltfMesh3D.hpp"
#include "haylen/3d/animation/GltfNodeNames3D.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

ModelData3D ModelData3D::fromGltf(const gltf::Document& document, const gpu::Device::Capabilities& device) {
    ModelData3D data;
    data.file = document.file;
    if (const core::Json* metadata = document.findXmpPacket(document.asset.extensions)) {
        data.metadata = *metadata;
    }

    GltfMaterial3D::Result materials = GltfMaterial3D::read(document, device);
    data.textures = std::move(materials.textures);
    data.materials = std::move(materials.materials);
    data.readSkins(document);
    data.readNodes(document);
    data.readMeshes(document);
    data.variants = document.variants;
    data.roots = findRoots(document);
    data.readClips(document);
    return data;
}

// An animator holds its clips by their names, so an animation without a name, or with the name of an animation before it, takes the name `animation` with its place in the file, such as `animation 2`.
void ModelData3D::readClips(const gltf::Document& document) {
    for (std::size_t animation = 0; animation < document.animations.size(); ++animation) {
        animation3d::Clip3D clip = animation3d::Clip3D::fromGltf(document, animation);
        const bool taken = std::ranges::any_of(clips, [&clip](const std::shared_ptr<const animation3d::Clip3D>& other) { return other->getName() == clip.getName(); });
        if (clip.getName().empty() || taken) {
            clip = clip.renamed(std::format("animation {}", animation));
        }

        clips.push_back(std::make_shared<const animation3d::Clip3D>(std::move(clip)));
    }
}

// Every skin of the file bends the one skeleton of all of them, so one animator plays the clips of the file on every skin.
void ModelData3D::readSkins(const gltf::Document& document) {
    if (document.skins.empty()) {
        return;
    }

    skeleton = std::make_shared<const animation3d::Skeleton3D>(animation3d::Skeleton3D::fromGltf(document));
    for (std::size_t skin = 0; skin < document.skins.size(); ++skin) {
        skins.push_back(std::make_shared<const animation3d::Skin3D>(animation3d::Skin3D::fromGltf(document, skin, skeleton)));
    }
}

void ModelData3D::readNodes(const gltf::Document& document) {
    std::vector<std::string> names = animation3d::GltfNodeNames3D::of(document);
    nodes.reserve(document.nodes.size());
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const gltf::Node& source = document.nodes[index];
        Node node{.name = std::move(names[index]), .parent = source.parent, .children = source.children, .mesh = source.mesh, .skin = source.skin, .weights = source.weights, .visible = source.visible, .selectable = source.selectable, .hoverable = source.hoverable, .data = source.extras};
        node.transform = source.matrix ? math::Transform3D::fromMatrix(*source.matrix) : math::Transform3D{.position = source.translation, .rotation = source.rotation, .scale = source.scale};
        node.bone = skeleton && skeleton->findBone(node.name).has_value();
        if (source.camera) {
            node.camera = readCamera(document.cameras[*source.camera]);
        }

        if (source.light) {
            node.light = readLight(document.lights[*source.light]);
        }

        nodes.push_back(std::move(node));
    }
}

// A glTF orthographic view gives the half of its height, and its width follows the aspect of the view that draws it, as the aspect of a perspective does.
ModelData3D::Camera ModelData3D::readCamera(const gltf::Camera& camera) {
    if (camera.type == gltf::Camera::Type::Orthographic) {
        const gltf::Camera::Orthographic& view = camera.orthographic;
        return {.projection = Camera3D::Projection::Orthographic, .orthographicSize = 2.0F * view.ymag, .nearPlane = view.znear, .farPlane = view.zfar};
    }

    const gltf::Camera::Perspective& view = camera.perspective;
    const float farPlane = view.zfar.value_or(std::numeric_limits<float>::infinity());
    return {.projection = Camera3D::Projection::Perspective, .fieldOfView = view.yfov, .nearPlane = view.znear, .farPlane = farPlane};
}

// The units of `KHR_lights_punctual` are those of the render world, candela for a point or spot light and lux for a directional one, and its colors are linear.
RenderWorld3D::LightOptions ModelData3D::readLight(const gltf::Light& light) {
    RenderWorld3D::LightOptions options;
    options.color = math::Color::fromLinear({.r = light.color.x, .g = light.color.y, .b = light.color.z, .a = 1.0F});
    options.intensity = light.intensity;
    switch (light.type) {
    case gltf::Light::Type::Directional:
        options.type = RenderWorld3D::LightType::Directional;
        return options;
    case gltf::Light::Type::Point:
        options.type = RenderWorld3D::LightType::Point;
        break;
    case gltf::Light::Type::Spot:
        options.type = RenderWorld3D::LightType::Spot;
        options.innerConeAngle = light.spot.innerConeAngle;
        options.outerConeAngle = light.spot.outerConeAngle;
        break;
    }

    options.range = light.range.value_or(std::max(1.0F, std::sqrt(light.intensity / kLightReachIlluminance)));
    return options;
}

// A mesh that a node bends with a skin takes the joints and weights of its vertices against the largest skin that bends it.
void ModelData3D::readMeshes(const gltf::Document& document) {
    meshes.reserve(document.meshes.size());
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        std::size_t jointCount = 0;
        for (const gltf::Node& node : document.nodes) {
            if (node.mesh == mesh && node.skin) {
                jointCount = std::max(jointCount, document.skins[*node.skin].joints.size());
            }
        }

        GltfMesh3D::Result read = GltfMesh3D::read(document, mesh, jointCount);
        skippedPrimitives += read.skippedPrimitives;
        meshes.push_back(std::move(read.mesh));
    }
}

std::vector<std::size_t> ModelData3D::findRoots(const gltf::Document& document) {
    if (document.scene) {
        return document.scenes[*document.scene].nodes;
    }

    if (!document.scenes.empty()) {
        return document.scenes.front().nodes;
    }

    std::vector<std::size_t> roots;
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (!document.nodes[node].parent) {
            roots.push_back(node);
        }
    }

    return roots;
}

} // namespace haylen::graphics3d
