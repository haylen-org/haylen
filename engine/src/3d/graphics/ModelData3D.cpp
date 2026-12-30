#include "haylen/3d/graphics/ModelData3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/gltf/MeshSource3D.hpp"
#include "3d/graphics/GltfClouds3D.hpp"
#include "3d/graphics/GltfEnvironment3D.hpp"
#include "3d/graphics/GltfMaterialReader3D.hpp"
#include "3d/graphics/GltfMeshReader3D.hpp"
#include "3d/graphics/GltfProbes3D.hpp"
#include "3d/graphics/GltfSounds3D.hpp"
#include "3d/graphics/GltfStrokes3D.hpp"
#include "3d/graphics/GltfVertices3D.hpp"
#include "3d/graphics/MeshDeformation3D.hpp"
#include "3d/graphics/MeshStream3D.hpp"
#include "3d/graphics/ModelMerger3D.hpp"
#include "3d/graphics/ModelMeter3D.hpp"
#include "haylen/3d/animation/GltfNodeNames3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

ModelData3D ModelData3D::fromGltf(const gltf::GltfDocument3D& document, const gpu::Device::Capabilities& device, const graphics::ImageDecoders& decoders, const Options& options) {
    if (options.proceduralSize < kMinProceduralSize || options.proceduralSize > kMaxProceduralSize) {
        throw std::invalid_argument(std::format("The procedural size of a model must be a whole number from {} to {}, but it is {}.", kMinProceduralSize, kMaxProceduralSize, options.proceduralSize));
    }

    ModelData3D data;
    GltfMaterialReader3D::Result materials = GltfMaterialReader3D::read(document, device, options.language, decoders, options.proceduralSize, options.jobs);
    data.textures = std::move(materials.textures);
    data.materials = std::move(materials.materials);
    data.skippedVideos = materials.skippedVideos;
    data.proceduralNotes = std::move(materials.proceduralNotes);
    data.environment = GltfEnvironment3D::read(document, decoders, data.textures);
    if (options.soundDecoders != nullptr) {
        GltfSounds3D::Result sounds = GltfSounds3D::read(document, *options.soundDecoders);
        data.sounds = std::move(sounds.sounds);
        data.soundNotes = std::move(sounds.notes);
    }

    if (options.anisotropy) {
        data.setAnisotropy(*options.anisotropy, device.maxAnisotropy);
    }

    data.readShapes(document, options, &device);
    data.reflections = GltfProbes3D::readReflections(document, decoders, data.textures, data.nodes);
    data.readBehaviors(document);
    data.keepData = options.keepData;
    if (options.mergeStatic) {
        data.mergeStaticMeshes();
    }

    std::ranges::for_each(data.meshes, [&options](Mesh& mesh) { makeContourNormals(mesh, options.contours); });
    if (options.barycentrics) {
        data.addBarycentrics(*options.barycentrics);
    }

    return data;
}

// A texture that a sampler of the file reads without blending or without mipmaps keeps its one sample.
void ModelData3D::setAnisotropy(int anisotropy, int most) {
    graphics::TextureAssetOptions::checkAnisotropy(anisotropy, most);
    for (Texture& texture : textures) {
        if (texture.options.takesAnisotropy()) {
            texture.options.anisotropy = anisotropy;
        }
    }

    for (Material& material : materials) {
        if (material.maps) {
            material.maps->anisotropy = anisotropy;
        }
    }
}

ModelData3D ModelData3D::fromGltfWithoutImages(const gltf::GltfDocument3D& document) {
    ModelData3D data;
    data.materials = GltfMaterialReader3D::readWithoutImages(document).materials;
    data.readShapes(document, {.contours = false}, nullptr);
    std::ranges::for_each(data.meshes, [](Mesh& mesh) { makeContourNormals(mesh, false); });
    return data;
}

void ModelData3D::addBarycentrics(const MeshTools3D::BarycentricOptions& options) {
    std::ranges::for_each(meshes, [&options](Mesh& mesh) { addBarycentrics(mesh, options); });
}

void ModelData3D::addBarycentrics(Mesh& mesh, const MeshTools3D::BarycentricOptions& options) {
    if (mesh.data.getIndexCount() == 0) {
        return;
    }

    MeshTools3D::WithBarycentrics made = MeshTools3D::addBarycentrics(mesh.data, options);
    mesh.data = std::move(made.mesh);
    if (mesh.contourNormals && !mesh.contourNormals->empty()) {
        std::vector<math::Vec3> normals;
        normals.reserve(made.sources.size());
        for (const std::uint32_t source : made.sources) {
            normals.push_back((*mesh.contourNormals)[source]);
        }

        mesh.contourNormals = std::move(normals);
    }

    if (mesh.skinWeights) {
        mesh.skinWeights = mesh.skinWeights->gather(made.sources);
    }
}

void ModelData3D::mergeStaticMeshes() {
    if (!objects) {
        ModelMerger3D::merge(*this);
    }
}

// The meshes read the sets of texture coordinates that the materials take, so the materials come first.
void ModelData3D::readShapes(const gltf::GltfDocument3D& document, const Options& options, const gpu::Device::Capabilities* device) {
    file = document.file;
    if (const core::Json* packet = document.findXmpPacket(document.asset.extensions)) {
        metadata = *packet;
    }

    ModelMeter3D meter(document, options.limits);
    readSkins(document, meter);
    readNodes(document, meter);
    const std::vector<bool> leveled = gltf::MeshSource3D::findLevelMeshes(document);
    std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>> clouds = readMeshes(document, leveled, meter);
    const std::vector<bool> drawn = readLevels(document, leveled, options, device, meter);
    countHiddenStrokes(document, leveled);
    dropLevelMeshes(leveled, drawn, clouds);
    const std::vector<std::vector<std::size_t>> users = listUsers();
    splitSplats(users, meter);
    splitClouds(users, clouds, meter);
    variants = document.variants;
    readScenes(document);
    readClips(document, meter);
}

// An animator holds its clips by their names, so an animation without a name, or with the name of an animation before it, takes the name `animation` with its place in the file, such as `animation 2`.
void ModelData3D::readClips(const gltf::GltfDocument3D& document, ModelMeter3D& meter) {
    std::set<std::string, std::less<>> names;
    for (std::size_t animation = 0; animation < document.animations.size(); ++animation) {
        meter.takeAnimation(animation);
        animation3d::Clip3D clip = animation3d::Clip3D::fromGltf(document, animation);
        if (clip.getName().empty() || names.contains(clip.getName())) {
            clip = clip.renamed(std::format("animation {}", animation));
        }

        names.insert(clip.getName());
        clips.push_back(std::make_shared<const animation3d::Clip3D>(std::move(clip)));
        const std::vector<gltf::GltfAnimation3D::Channel>& channels = document.animations[animation].channels;
        for (std::size_t channel = 0; channel < channels.size(); ++channel) {
            if (!animation3d::Clip3D::keysGltfChannel(document, animation, channel)) {
                ++skippedChannels;
            }
        }
    }
}

// Every skin of the file bends the one skeleton of all of them, so one animator plays the clips of the file on every skin.
void ModelData3D::readSkins(const gltf::GltfDocument3D& document, ModelMeter3D& meter) {
    if (document.skins.empty()) {
        return;
    }

    skeleton = std::make_shared<const animation3d::Skeleton3D>(animation3d::Skeleton3D::fromGltf(document));
    for (std::size_t skin = 0; skin < document.skins.size(); ++skin) {
        meter.takeSkin(skin);
        skins.push_back(std::make_shared<const animation3d::Skin3D>(animation3d::Skin3D::fromGltf(document, skin, skeleton)));
    }
}

void ModelData3D::readNodes(const gltf::GltfDocument3D& document, ModelMeter3D& meter) {
    std::vector<std::string> names = animation3d::GltfNodeNames3D::of(document);
    nodes.reserve(document.nodes.size());
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const gltf::GltfNode3D& source = document.nodes[index];
        Node node{.name = std::move(names[index]), .parent = source.parent, .children = source.children, .mesh = source.mesh, .skin = source.skin, .weights = source.weights, .visible = source.visible, .selectable = source.selectable, .hoverable = source.hoverable, .data = source.extras};
        node.transform = source.matrix ? math::Transform3D::fromMatrix(*source.matrix) : math::Transform3D{.position = source.translation, .rotation = source.rotation, .scale = source.scale};
        node.bone = skeleton && skeleton->findBone(node.name).has_value();
        node.simulated = isSimulated(source);
        meter.takeCopies(index);
        node.copies = readCopies(document, index);
        node.lightMapPlaces = readLightMapPlaces(document, source);
        if (source.camera) {
            node.camera = readCamera(document.cameras[*source.camera]);
        }

        if (source.light) {
            node.light = readLight(document.lights[*source.light]);
            node.light->shadowMask = readShadowMask(source);
        }

        if (source.lightProbes) {
            node.lightProbes = GltfProbes3D::readGrid(document, index);
        }

        node.emitter = source.audioEmitter;
        nodes.push_back(std::move(node));
    }

    readProfileLights(document);
}

// A node that places a light of `KHR_lights_punctual` besides the light of its profile, which one node of a tree holds one of, places the light of its profile on a child of its own after the nodes of the file, named after the node with ` profile` after it, so the nodes of the file keep their places.
void ModelData3D::readProfileLights(const gltf::GltfDocument3D& document) {
    std::vector<std::optional<lighting3d::LightProfile3D>> profiles(document.lightProfiles.size());
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const std::optional<gltf::GltfNode3D::ProfileLight>& source = document.nodes[index].profileLight;
        if (!source) {
            continue;
        }

        std::optional<lighting3d::LightProfile3D>& profile = profiles[source->profile];
        if (!profile) {
            profile = readProfile(document, source->profile);
        }

        lighting3d::Light3D light = readProfileLight(*source, *profile);
        light.shadowMask = readShadowMask(document.nodes[index]);
        if (!nodes[index].light) {
            nodes[index].light = light;
            continue;
        }

        nodes[index].children.push_back(nodes.size());
        nodes.push_back({.name = nodes[index].name + " profile", .parent = index, .light = light});
    }
}

// The errors of the text of a profile name its file beside the document, or its place in the document.
lighting3d::LightProfile3D ModelData3D::readProfile(const gltf::GltfDocument3D& document, std::size_t profile) {
    const gltf::GltfLightProfile3D& source = document.lightProfiles[profile];
    const std::string name = source.path.empty() ? std::format("light profile {} of {}", profile, document.file) : source.path;
    const std::span<const std::uint8_t> bytes = document.getLightProfileBytes(profile);
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    try {
        return lighting3d::LightProfile3D::fromIes(text, name);
    } catch (const std::invalid_argument& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidLight, error.what());
    }
}

// The light of a profile is a point light whose intensity is the one of the brightest direction of the profile times the multiplier of the node, with the linear color of the node, which shines from a point along the negative `z` axis of the node with its width along the `x` axis, and reaches as far as a light of the file without a range.
lighting3d::Light3D ModelData3D::readProfileLight(const gltf::GltfNode3D::ProfileLight& source, const lighting3d::LightProfile3D& profile) {
    lighting3d::Light3D options;
    options.type = lighting3d::Light3D::Type::Point;
    options.color = math::Color::fromLinear({.r = source.color.x, .g = source.color.y, .b = source.color.z, .a = 1.0F});
    options.intensity = profile.getPeakIntensity() * source.multiplier;
    options.range = std::max(1.0F, std::sqrt(options.intensity / kLightReachIlluminance));
    options.sourceRadius = 0.0F;
    options.profile = profile;
    return options;
}

lighting3d::Light3D::ShadowMask ModelData3D::readShadowMask(const gltf::GltfNode3D& node) noexcept {
    return node.shadowMask ? static_cast<lighting3d::Light3D::ShadowMask>(*node.shadowMask + 1) : lighting3d::Light3D::ShadowMask::None;
}

// A body with a motion moves its node, while one without moves with the body above it or stays.
bool ModelData3D::isSimulated(const gltf::GltfNode3D& node) {
    const auto body = node.extensions.find("KHR_physics_rigid_bodies");
    return body != node.extensions.end() && body->is_object() && body->contains("motion");
}

std::vector<math::Vec4> ModelData3D::readLightMapPlaces(const gltf::GltfDocument3D& document, const gltf::GltfNode3D& node) {
    const std::optional<std::size_t> accessor = node.findInstanceAttribute(gltf::GltfNode3D::kLightMapPlaces);
    if (!accessor) {
        return node.lightMapPlace ? std::vector<math::Vec4>{*node.lightMapPlace} : std::vector<math::Vec4>();
    }

    const std::vector<float> values = gltf::AccessorReader3D::readFloats(document, *accessor);
    std::vector<math::Vec4> places(values.size() / 4);
    for (std::size_t copy = 0; copy < places.size(); ++copy) {
        places[copy] = {values[copy * 4], values[copy * 4 + 1], values[copy * 4 + 2], values[copy * 4 + 3]};
    }

    return places;
}

// Each copy is its translation times its rotation times its scale, as the transform of a node is, and an attribute that the node lacks leaves its part of every copy as it is.
std::vector<math::Mat4> ModelData3D::readCopies(const gltf::GltfDocument3D& document, std::size_t node) {
    const gltf::GltfNode3D& source = document.nodes[node];
    if (source.instanceAttributes.empty()) {
        return {};
    }

    const std::size_t count = static_cast<std::size_t>(document.accessors[source.instanceAttributes.front().accessor].count);
    if (count > Copies3D::kMaxCount) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::LimitExceeded, std::format("The node {} of the glTF file \"{}\" places {} copies of its mesh, more than the {} that one batch draws. Split the copies over several nodes.", node, document.file, count, Copies3D::kMaxCount));
    }

    const std::optional<std::size_t> translationAccessor = source.findInstanceAttribute("TRANSLATION");
    const std::optional<std::size_t> rotationAccessor = source.findInstanceAttribute("ROTATION");
    const std::optional<std::size_t> scaleAccessor = source.findInstanceAttribute("SCALE");
    const std::vector<float> translations = translationAccessor ? gltf::AccessorReader3D::readFloats(document, *translationAccessor) : std::vector<float>();
    const std::vector<float> rotations = rotationAccessor ? gltf::AccessorReader3D::readFloats(document, *rotationAccessor) : std::vector<float>();
    const std::vector<float> scales = scaleAccessor ? gltf::AccessorReader3D::readFloats(document, *scaleAccessor) : std::vector<float>();

    std::vector<math::Mat4> copies(count);
    for (std::size_t copy = 0; copy < count; ++copy) {
        math::Vec3 translation{0.0F, 0.0F, 0.0F};
        math::Quat rotation;
        math::Vec3 scale{1.0F, 1.0F, 1.0F};
        if (!translations.empty()) {
            translation = {translations[copy * 3], translations[copy * 3 + 1], translations[copy * 3 + 2]};
        }

        if (!rotations.empty()) {
            rotation = {rotations[copy * 4], rotations[copy * 4 + 1], rotations[copy * 4 + 2], rotations[copy * 4 + 3]};
        }

        if (!scales.empty()) {
            scale = {scales[copy * 3], scales[copy * 3 + 1], scales[copy * 3 + 2]};
        }

        copies[copy] = math::Mat4::compose(translation, rotation, scale);
    }

    return copies;
}

// A glTF orthographic view gives the half of its height, and its width follows the aspect of the view that draws it, as the aspect of a perspective does.
ModelData3D::Camera ModelData3D::readCamera(const gltf::GltfCamera3D& camera) {
    if (camera.type == gltf::GltfCamera3D::Type::Orthographic) {
        const gltf::GltfCamera3D::Orthographic& view = camera.orthographic;
        return {.projection = Camera3D::Projection::Orthographic, .orthographicSize = 2.0F * view.ymag, .nearPlane = view.znear, .farPlane = view.zfar};
    }

    const gltf::GltfCamera3D::Perspective& view = camera.perspective;
    const float farPlane = view.zfar.value_or(std::numeric_limits<float>::infinity());
    return {.projection = Camera3D::Projection::Perspective, .fieldOfView = view.yfov, .nearPlane = view.znear, .farPlane = farPlane};
}

// The units of `KHR_lights_punctual` are those of the render world, candela for a point or spot light and lux for a directional one, its colors are linear, and its point and spot lights are infinitely small.
lighting3d::Light3D ModelData3D::readLight(const gltf::GltfLight3D& light) {
    lighting3d::Light3D options;
    options.color = math::Color::fromLinear({.r = light.color.x, .g = light.color.y, .b = light.color.z, .a = 1.0F});
    options.intensity = light.intensity;
    switch (light.type) {
    case gltf::GltfLight3D::Type::Directional:
        options.type = lighting3d::Light3D::Type::Directional;
        return options;
    case gltf::GltfLight3D::Type::Point:
        options.type = lighting3d::Light3D::Type::Point;
        break;
    case gltf::GltfLight3D::Type::Spot:
        options.type = lighting3d::Light3D::Type::Spot;
        options.innerConeAngle = light.spot.innerConeAngle;
        options.outerConeAngle = light.spot.outerConeAngle;
        break;
    }

    options.sourceRadius = 0.0F;
    options.range = light.range.value_or(std::max(1.0F, std::sqrt(light.intensity / kLightReachIlluminance)));
    return options;
}

// A mesh that a node bends with a skin takes the joints and weights of its vertices against the largest skin that bends it. A mesh that draws only as a level of a node leaves its place to the mesh of that node, which brings it.
std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>> ModelData3D::readMeshes(const gltf::GltfDocument3D& document, const std::vector<bool>& leveled, ModelMeter3D& meter) {
    std::vector<std::size_t> jointCounts(document.meshes.size(), 0);
    for (const gltf::GltfNode3D& node : document.nodes) {
        if (node.mesh && node.skin) {
            jointCounts[*node.mesh] = std::max(jointCounts[*node.mesh], document.skins[*node.skin].joints.size());
        }
    }

    std::vector<std::size_t> whole;
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        if (!document.meshes[mesh].source && !leveled[mesh]) {
            whole.push_back(mesh);
        }
    }

    GltfVertices3D vertices(document, whole);
    std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>> others(document.meshes.size());
    meshes.reserve(document.meshes.size());
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        if (document.meshes[mesh].source || leveled[mesh]) {
            meshes.push_back({.variantMaterials = std::vector<std::vector<std::optional<std::size_t>>>(document.variants.size()), .name = document.meshes[mesh].name});
            continue;
        }

        meter.takeMesh(mesh);
        GltfMeshReader3D::Result read = GltfMeshReader3D::read(document, mesh, jointCounts[mesh], materials, vertices);
        skippedPrimitives += read.skippedPrimitives;
        if (!read.clouds.empty()) {
            read.mesh.cloud = read.clouds.front();
            others[mesh].assign(read.clouds.begin() + 1, read.clouds.end());
        }

        meshes.push_back(std::move(read.mesh));
    }

    return others;
}

// A node of `MSFT_lod` with the shares of the screen of its levels draws one mesh of its own, whose levels of detail are the meshes of the nodes of its levels in the place of its mesh. A level takes the share of the side of the view whose square is the share of the screen of the file. Nodes with the same levels, such as the trees of a forest, share one mesh, which takes the place of the finest one in the file while no node draws that one alone. Returns the places that a mesh with levels took.
std::vector<bool> ModelData3D::readLevels(const gltf::GltfDocument3D& document, const std::vector<bool>& leveled, const Options& options, const gpu::Device::Capabilities* device, ModelMeter3D& meter) {
    std::map<std::tuple<std::vector<std::size_t>, std::vector<float>, std::vector<float>, std::size_t>, std::size_t> made;
    std::vector<bool> drawn(document.meshes.size(), false);
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const gltf::GltfNode3D& source = document.nodes[index];
        if (source.lodCoverages.empty()) {
            continue;
        }

        std::vector<std::size_t> levelMeshes{findLevelMesh(document, index, index)};
        for (const std::size_t level : source.lods) {
            levelMeshes.push_back(findLevelMesh(document, index, level));
        }

        std::vector<float> screenSizes;
        for (const float coverage : source.lodCoverages) {
            screenSizes.push_back(std::sqrt(coverage));
        }

        const std::size_t jointCount = source.skin ? document.skins[*source.skin].joints.size() : 0;
        const std::size_t finest = levelMeshes.front();
        const bool takesPlace = leveled[finest] && !drawn[finest];
        const auto [place, added] = made.try_emplace({levelMeshes, screenSizes, source.lodErrors, jointCount}, takesPlace ? finest : meshes.size());
        nodes[index].mesh = place->second;
        if (!added) {
            continue;
        }

        std::ranges::for_each(levelMeshes, [&meter](std::size_t mesh) { meter.takeMesh(mesh); });
        const std::shared_ptr<const gltf::MeshSource3D>& stored = document.meshes[levelMeshes.front()].source;
        GltfMeshReader3D::Result read;
        GltfMeshReader3D::Levels levels = GltfMeshReader3D::planLevels(document, index, levelMeshes, screenSizes, source.lodErrors, jointCount, materials, read);
        levels.separateSkin = stored != nullptr;
        GltfMeshReader3D::readLevels(document, levels, stored ? levelMeshes.size() - 1 : 0, read.mesh);
        if (stored) {
            read.mesh.stream = std::make_shared<const MeshStream3D>(document, MeshStream3D::Options{.source = stored, .meshes = std::move(levelMeshes), .levels = std::move(levels), .contours = options.contours, .barycentrics = options.barycentrics, .preskins = device != nullptr && MeshDeformation3D::preskins(*device)});
        }

        if (takesPlace) {
            drawn[finest] = true;
            meshes[finest] = std::move(read.mesh);
        } else {
            meshes.push_back(std::move(read.mesh));
        }
    }

    return drawn;
}

// The meshes that no mesh with levels took the place of drew only as its lower levels, so they leave the model, and an app that goes through its meshes finds each shape once.
void ModelData3D::dropLevelMeshes(const std::vector<bool>& leveled, const std::vector<bool>& drawn, std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>>& clouds) {
    std::vector<std::optional<std::size_t>> places(meshes.size());
    std::vector<Mesh> kept;
    std::vector<std::vector<std::shared_ptr<const PointCloudData3D>>> keptClouds;
    for (std::size_t mesh = 0; mesh < meshes.size(); ++mesh) {
        const bool stored = mesh < leveled.size();
        if (stored && leveled[mesh] && !drawn[mesh]) {
            continue;
        }

        places[mesh] = kept.size();
        kept.push_back(std::move(meshes[mesh]));
        if (stored) {
            keptClouds.push_back(std::move(clouds[mesh]));
        }
    }

    meshes = std::move(kept);
    clouds = std::move(keptClouds);
    for (Node& node : nodes) {
        node.mesh = node.mesh ? places[*node.mesh] : std::nullopt;
    }
}

// The levels of detail of a node and the copies of a mesh draw triangles alone, so the lines, the points and the clouds of the meshes behind them stay out.
void ModelData3D::countHiddenStrokes(const gltf::GltfDocument3D& document, const std::vector<bool>& leveled) {
    std::vector<bool> hidden(document.meshes.size(), false);
    for (const gltf::GltfNode3D& node : document.nodes) {
        if (node.mesh && (!node.lodCoverages.empty() || !node.instanceAttributes.empty())) {
            hidden[*node.mesh] = true;
        }
    }

    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        const bool counted = !document.meshes[mesh].source && !leveled[mesh] && !meshes[mesh].lines && !meshes[mesh].points;
        if (hidden[mesh] && !counted) {
            skippedPrimitives += GltfStrokes3D::count(document, mesh);
        }

        if (hidden[mesh] && (document.meshes[mesh].source || leveled[mesh] || meshes[mesh].cloud)) {
            skippedPrimitives += GltfClouds3D::count(document, mesh);
        }
    }
}

std::vector<std::vector<std::size_t>> ModelData3D::listUsers() const {
    std::vector<std::vector<std::size_t>> users(meshes.size());
    for (std::size_t node = 0; node < nodes.size(); ++node) {
        if (nodes[node].mesh) {
            users[*nodes[node].mesh].push_back(node);
        }
    }

    return users;
}

// A mesh with triangles and gaussian splats keeps its triangles, and its cloud moves to a mesh of its own at the end of the meshes, which a node of its own under each node of the mesh draws, named after that node with ` splats`, so every node draws either triangles or a cloud.
void ModelData3D::splitSplats(std::span<const std::vector<std::size_t>> users, const ModelMeter3D& meter) {
    const std::size_t meshCount = meshes.size();
    for (std::size_t mesh = 0; mesh < meshCount; ++mesh) {
        if (!meshes[mesh].splats || meshes[mesh].data.submeshes.empty()) {
            continue;
        }

        Mesh split{.splats = std::move(meshes[mesh].splats), .name = meshes[mesh].name};
        meshes[mesh].splats.reset();
        addMeshBeside(users[mesh], std::move(split), " splats", meter);
    }
}

// A node draws one cloud of points, so each cloud of a mesh past its first one moves to a mesh of its own, whose nodes take the name of the node of the mesh with ` points` and the place of the cloud, such as `scan points 2`.
void ModelData3D::splitClouds(std::span<const std::vector<std::size_t>> users, std::span<const std::vector<std::shared_ptr<const PointCloudData3D>>> clouds, const ModelMeter3D& meter) {
    for (std::size_t mesh = 0; mesh < clouds.size(); ++mesh) {
        for (std::size_t place = 0; place < clouds[mesh].size(); ++place) {
            addMeshBeside(users[mesh], {.cloud = clouds[mesh][place], .name = meshes[mesh].name}, std::format(" points {}", place + 2), meter);
        }
    }
}

void ModelData3D::addMeshBeside(std::span<const std::size_t> users, Mesh added, std::string_view end, const ModelMeter3D& meter) {
    meter.checkNodes(nodes.size() + users.size());
    const std::size_t place = meshes.size();
    meshes.push_back(std::move(added));
    for (const std::size_t node : users) {
        Node child{.name = nodes[node].name + std::string(end), .parent = node, .mesh = place};
        nodes[node].children.push_back(nodes.size());
        nodes.push_back(std::move(child));
    }
}

// The mesh of a level takes the place of the mesh of the node with the levels, so the node of a level holds a mesh with the skin of that node and nothing that its place would move or show.
std::size_t ModelData3D::findLevelMesh(const gltf::GltfDocument3D& document, std::size_t node, std::size_t level) {
    const gltf::GltfNode3D& source = document.nodes[node];
    const gltf::GltfNode3D& entry = document.nodes[level];
    if (!entry.mesh) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidValue, std::format("The node {} of the glTF file \"{}\" is a level of detail of node {} without a mesh. Give the node with the levels of \"MSFT_lod\" and each of its levels a mesh, since the levels of a node are the levels of its mesh.", level, document.file, node));
    }

    if (level != node && (entry.skin != source.skin || !entry.children.empty() || !entry.instanceAttributes.empty() || entry.camera || entry.light)) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidValue, std::format("The node {} of the glTF file \"{}\" is a lower level of detail of node {} with children, copies, a camera, a light or another skin. Keep only a mesh with the skin of node {} on it, since its mesh takes the place of the mesh of that node.", level, document.file, node, node));
    }

    return *entry.mesh;
}

void ModelData3D::readScenes(const gltf::GltfDocument3D& document) {
    scene = document.scene.value_or(0);
    std::set<std::string, std::less<>> names;
    for (std::size_t index = 0; index < document.scenes.size(); ++index) {
        const gltf::GltfScene3D& source = document.scenes[index];
        const bool taken = names.contains(source.name);
        scenes.push_back({.name = source.name.empty() || taken ? std::format("scene {}", index) : source.name, .roots = source.nodes, .emitters = source.audioEmitters});
        names.insert(scenes.back().name);
    }

    if (!scenes.empty()) {
        return;
    }

    Scene& whole = scenes.emplace_back(Scene{.name = "scene 0"});
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (!document.nodes[node].parent) {
            whole.roots.push_back(node);
        }
    }
}

// A mesh of gaussian splats alone has no triangles, so it draws no contour.
void ModelData3D::makeContourNormals(Mesh& mesh, bool contours) {
    mesh.contourNormals = contours && !mesh.data.submeshes.empty() ? mesh.data.makeContourNormals() : std::vector<math::Vec3>{};
}

// The graphs read the hierarchy, the materials and the parts of the file while a copy of the model lives, and never its bytes, which are in the textures, the meshes and the clips by then.
void ModelData3D::readBehaviors(const gltf::GltfDocument3D& document) {
    if (document.behaviors.empty()) {
        return;
    }

    std::set<std::string, std::less<>> names;
    for (std::size_t index = 0; index < document.behaviors.size(); ++index) {
        const std::string& name = document.behaviors[index].name;
        behaviors.push_back(name.empty() || names.contains(name) ? std::format("graph {}", index) : name);
        names.insert(behaviors.back());
    }

    auto held = std::make_shared<gltf::GltfDocument3D>();
    held->file = document.file;
    held->asset = document.asset;
    held->scene = document.scene;
    held->scenes = document.scenes;
    held->nodes = document.nodes;
    held->meshes = document.meshes;
    held->materials = document.materials;
    held->textures = document.textures;
    held->cameras = document.cameras;
    held->lights = document.lights;
    held->imageLights = document.imageLights;
    held->skins = document.skins;
    held->animations = document.animations;
    held->behaviors = document.behaviors;
    held->behavior = document.behavior;
    held->extensionsUsed = document.extensionsUsed;
    held->audioSources = document.audioSources;
    held->audioEmitters = document.audioEmitters;
    held->audioGraphs = document.audioGraphs;
    held->lightProfiles.reserve(document.lightProfiles.size());
    for (const gltf::GltfLightProfile3D& profile : document.lightProfiles) {
        held->lightProfiles.push_back({.name = profile.name});
    }

    objects = std::move(held);
}

} // namespace haylen::graphics3d
