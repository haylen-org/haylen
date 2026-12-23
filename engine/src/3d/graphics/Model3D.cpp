#include "haylen/3d/graphics/Model3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/MeshStream3D.hpp"
#include "3d/graphics/StreamedMesh3D.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

struct Model3D::State {
    std::string file;
    core::Json metadata;
    std::vector<graphics::Texture> textures;
    std::vector<Video> videos;
    std::vector<Material3D> materials;
    std::vector<std::string> materialNames;
    std::vector<Mesh3D> meshes;
    std::vector<std::optional<Splats3D>> meshSplats;
    std::vector<std::shared_ptr<const LineData3D>> meshLines;
    std::vector<std::shared_ptr<const PointData3D>> meshPoints;
    std::vector<std::shared_ptr<const PointCloudData3D>> meshClouds;
    std::vector<std::vector<Material3D>> meshMaterials;
    std::vector<std::vector<std::optional<std::size_t>>> meshSlots;
    std::vector<std::vector<std::vector<Material3D>>> variantMaterials;
    std::vector<std::string> variants;
    std::vector<std::vector<float>> meshWeights;
    std::vector<ModelData3D::Node> nodes;
    std::vector<ModelData3D::Scene> scenes;
    std::size_t scene = 0;
    std::shared_ptr<const animation3d::Skeleton3D> skeleton;
    std::vector<std::shared_ptr<const animation3d::Skin3D>> skins;
    std::vector<std::shared_ptr<const animation3d::Clip3D>> clips;
    std::shared_ptr<const ModelData3D::Sounds> sounds;
    std::size_t skippedPrimitives = 0;
    std::size_t skippedChannels = 0;
    std::optional<lighting3d::Environment3D> environment;
    std::shared_ptr<const gltf::Document> objects;
    std::vector<std::string> behaviors;
};

Model3D Model3D::create(graphics::Device& device, const Shaders3D& shaders, const ModelData3D& data) {
    Upload upload(data, device.getGpu().getCapabilities());
    while (!upload.step(device, shaders)) {}

    return upload.finish();
}

Model3D::Upload::Upload(const ModelData3D& source, const gpu::Device::Capabilities& capabilities, bool keeps) : data(&source), keepContent(keeps), made(std::make_shared<State>()), clouds(source.meshes.size()) {
    made->file = source.file;
    made->metadata = source.metadata;
    for (std::size_t mesh = 0; mesh < source.meshes.size(); ++mesh) {
        const ModelData3D::Mesh& held = source.meshes[mesh];
        if (held.splats) {
            clouds[mesh].emplace(*held.splats, capabilities, Splats3D::Options{.label = held.name});
        }
    }
}

// The textures come first, since the materials take them, and the materials before the meshes, whose slots take the materials.
bool Model3D::Upload::step(graphics::Device& device, const Shaders3D& shaders) {
    if (textures < data->textures.size()) {
        const ModelData3D::Texture& texture = data->textures[textures];
        if (texture.video) {
            made->textures.push_back(device.createDynamicTexture(texture.video->poster, texture.options));
            made->videos.push_back({.texture = made->textures.back(), .source = *texture.video});
        } else {
            graphics::Texture::Options options = texture.options;
            options.keepContent = keepContent;
            made->textures.push_back(device.createTexture(texture.image, options));
        }

        ++textures;
        return false;
    }

    if (materials < data->materials.size()) {
        made->materials.push_back(makeMaterial(device, shaders, data->materials[materials]));
        made->materialNames.push_back(data->materials[materials].name);
        ++materials;
        return false;
    }

    if (meshes < data->meshes.size()) {
        std::optional<Splats3D::Upload>& cloud = clouds[meshes];
        if (cloud && !cloud->step(device)) {
            return false;
        }

        addMesh(device, data->meshes[meshes]);
        ++meshes;
    }

    return meshes == data->meshes.size();
}

Material3D Model3D::Upload::makeMaterial(graphics::Device& device, const Shaders3D& shaders, const ModelData3D::Material& material) const {
    if (material.surface) {
        return makeSurface(device, material.options, *material.surface);
    }

    const auto texture = [this](const std::optional<std::size_t>& index) { return index ? made->textures[*index] : graphics::Texture{}; };
    Material3D::Options options = material.options;
    options.baseColorTexture = texture(material.baseColorTexture);
    options.metallicRoughnessTexture = texture(material.metallicRoughnessTexture);
    options.normalTexture = texture(material.normalTexture);
    options.occlusionTexture = texture(material.occlusionTexture);
    options.emissiveTexture = texture(material.emissiveTexture);
    if (material.impostor) {
        return makeImpostor(shaders, options, *material.impostor, texture(material.impostor->normalDepthTexture));
    }

    if (material.maps) {
        options.mapTexture = MapTexture3D::create(device, *material.maps);
    }

    return Material3D::create(options);
}

// The two rows of the transform place the coordinates of a texture, and the last number of the first tells whether its texels still hold the curve of sRGB. The compiler leaves out the names that no surface reads.
Material3D Model3D::Upload::makeSurface(graphics::Device& device, const Material3D::Options& look, const ModelData3D::Surface& surface) const {
    surface.shader.prepare(device);
    Material3D::Options options = look;
    options.shader = surface.shader;
    Material3D material = Material3D::create(options);
    for (const ModelData3D::Surface::Texture& read : surface.textures) {
        const graphics::Texture texture = read.texture ? made->textures[*read.texture] : graphics::Texture{};
        auto [across, down] = read.transform.getRows();
        across[3] = texture.isValid() && texture.isSampledEncoded() ? 1.0F : 0.0F;
        for (const auto& [end, row] : {std::pair{gltf::Material::Shader::kAcross, across}, std::pair{gltf::Material::Shader::kDown, down}}) {
            const std::string name = read.name + std::string(end);
            if (surface.shader.findUniform(name) != nullptr) {
                material.set(name, row);
            }
        }

        if (texture.isValid() && surface.shader.findTexture(read.name) != nullptr) {
            material.setTexture(read.name, texture);
        }
    }

    return material;
}

Material3D Model3D::Upload::makeImpostor(const Shaders3D& shaders, const Material3D::Options& look, const ModelData3D::Impostor& impostor, const graphics::Texture& normalDepth) {
    Material3D material = Material3D::create({.model = look.model, .alphaMode = look.alphaMode, .alphaCutoff = look.alphaCutoff, .doubleSided = look.doubleSided, .shader = shaders.get("octahedral3d")});
    const auto encoded = [](const graphics::Texture& texture) { return texture.isValid() && texture.isSampledEncoded() ? 1.0F : 0.0F; };
    const float views = static_cast<float>(impostor.views);
    const float hemisphere = impostor.hemisphere ? 1.0F : 0.0F;
    const math::Color color = look.baseColor.getLinear();
    const math::Color light = look.emissiveColor.getLinear();
    material.set("octahedral_sphere", std::array<float, 4>{impostor.center.x, impostor.center.y, impostor.center.z, impostor.radius});
    material.set("octahedral_grid", std::array<float, 4>{views, hemisphere, 0.0F, 0.0F});
    material.set("octahedral_color", std::array<float, 4>{color.r, color.g, color.b, color.a});
    material.set("octahedral_emission", std::array<float, 4>{light.r * look.emissiveStrength, light.g * look.emissiveStrength, light.b * look.emissiveStrength, 0.0F});
    material.set("octahedral_surface", std::array<float, 4>{look.metallic, look.roughness, 0.0F, 0.0F});
    material.set("octahedral_views", std::array<float, 4>{views, hemisphere, encoded(look.baseColorTexture), encoded(look.emissiveTexture)});
    for (const auto& [name, texture] : std::to_array<std::pair<std::string_view, graphics::Texture>>({{"octahedral_colors", look.baseColorTexture}, {"octahedral_normals", normalDepth}, {"octahedral_surfaces", look.metallicRoughnessTexture}, {"octahedral_emissions", look.emissiveTexture}})) {
        if (texture.isValid()) {
            material.setTexture(name, texture);
        }
    }

    return material;
}

// A mesh of splats alone holds no triangles, so it has no mesh on the GPU, and only its cloud draws.
// The meshes of a file with behavior graphs are pickable, so the presses that its graphs hear find them.
void Model3D::Upload::addMesh(graphics::Device& device, const ModelData3D::Mesh& mesh) {
    Mesh3D::Options options{.pickable = data->objects != nullptr, .keepData = data->keepData, .contourNormals = mesh.contourNormals ? &*mesh.contourNormals : nullptr, .skinWeights = mesh.skinWeights ? &*mesh.skinWeights : nullptr, .keepContent = keepContent};
    if (mesh.stream) {
        options.indexType = mesh.stream->getIndexType();
    }

    made->meshes.push_back(mesh.data.submeshes.empty() ? Mesh3D{} : Mesh3D::create(device, mesh.data, options));
    if (mesh.stream) {
        device.addStreamedResource(std::make_shared<StreamedMesh3D>(made->meshes.back(), mesh.stream));
    }

    std::optional<Splats3D>& splats = made->meshSplats.emplace_back();
    if (std::optional<Splats3D::Upload>& cloud = clouds[meshes]) {
        splats = cloud->finish();
        cloud.reset();
    }

    made->meshLines.push_back(mesh.lines);
    made->meshPoints.push_back(mesh.points);
    made->meshClouds.push_back(mesh.cloud);
    made->meshWeights.push_back(mesh.weights);
    made->meshMaterials.push_back(getSlots(mesh.materials));
    made->meshSlots.push_back(mesh.materials);
    std::vector<std::vector<Material3D>>& variants = made->variantMaterials.emplace_back();
    for (const std::vector<std::optional<std::size_t>>& variant : mesh.variantMaterials) {
        variants.push_back(getSlots(variant));
    }
}

// The default material of glTF is a rough white metal, which the primitives of the file without a material share.
std::vector<Material3D> Model3D::Upload::getSlots(std::span<const std::optional<std::size_t>> slotMaterials) {
    std::vector<Material3D> slots;
    slots.reserve(slotMaterials.size());
    for (const std::optional<std::size_t>& material : slotMaterials) {
        if (material) {
            slots.push_back(made->materials[*material]);
            continue;
        }

        if (!fallback) {
            fallback = Material3D::create({.metallic = 1.0F, .roughness = 1.0F});
        }

        slots.push_back(*fallback);
    }

    return slots;
}

Model3D Model3D::Upload::finish() {
    if (meshes < data->meshes.size() || materials < data->materials.size() || textures < data->textures.size()) {
        throw std::logic_error("A model is made once every step of its upload ran.");
    }

    made->variants = data->variants;
    made->nodes = data->nodes;
    made->scenes = data->scenes;
    made->scene = data->scene;
    made->skeleton = data->skeleton;
    made->skins = data->skins;
    made->clips = data->clips;
    made->sounds = data->sounds;
    made->skippedPrimitives = data->skippedPrimitives;
    made->skippedChannels = data->skippedChannels;
    made->objects = data->objects;
    made->behaviors = data->behaviors;
    if (data->environment) {
        made->environment = makeEnvironment(*data->environment);
    }

    return Model3D(std::move(made));
}

lighting3d::Environment3D Model3D::Upload::makeEnvironment(const ModelData3D::Environment& environment) const {
    using Options = lighting3d::Environment3D::Options;
    Options options{.sky = lighting3d::Environment3D::Sky::Faces, .intensity = environment.intensity, .rotation = environment.rotation, .ambient = lighting3d::Environment3D::Ambient::Harmonics, .ambientHarmonics = environment.harmonics, .ambientIntensity = environment.intensity, .resolution = environment.resolution};
    for (std::size_t face = 0; face < options.faces.size(); ++face) {
        options.faces[face] = made->textures[environment.faces[face]];
    }

    return lighting3d::Environment3D::create(options);
}

Model3D Model3D::share(std::shared_ptr<const Model3D> owner) noexcept {
    State* shared = owner->state.get();
    return Model3D(std::shared_ptr<State>(std::move(owner), shared));
}

void Model3D::restore(graphics::Device& device, const Model3D& made) const {
    const State& live = getState();
    const State& fresh = made.getState();
    // clang-format off
    const bool same = live.textures.size() == fresh.textures.size() && std::ranges::equal(live.meshes, fresh.meshes, [](const Mesh3D& mesh, const Mesh3D& other) {
        return mesh.isValid() == other.isValid();
    });
    // clang-format on
    if (!same) {
        throw std::runtime_error("The file of the model changed since the model loaded.");
    }

    // The texture of a video that plays holds its frames again by now, and only one that no video filled takes its poster.
    for (std::size_t texture = 0; texture < live.textures.size(); ++texture) {
        const bool plays = std::ranges::find(live.videos, live.textures[texture], &Video::texture) != live.videos.end() && !live.textures[texture].getResource()->isEmptied();
        if (!plays) {
            device.restoreTexture(live.textures[texture], fresh.textures[texture]);
        }
    }

    for (std::size_t mesh = 0; mesh < live.meshes.size(); ++mesh) {
        if (live.meshes[mesh].isValid()) {
            live.meshes[mesh].takeContent(fresh.meshes[mesh]);
        }
    }
}

Model3D Model3D::take(Model3D fresh) {
    Model3D previous(std::make_shared<State>(std::move(*state)));
    *state = std::move(*fresh.state);
    return previous;
}

const std::string& Model3D::getFile() const {
    return getState().file;
}

const core::Json& Model3D::getMetadata() const {
    return getState().metadata;
}

std::span<const graphics::Texture> Model3D::getTextures() const {
    return getState().textures;
}

std::span<const Model3D::Video> Model3D::getVideos() const {
    return getState().videos;
}

std::span<const Material3D> Model3D::getMaterials() const {
    return getState().materials;
}

std::span<const std::string> Model3D::getMaterialNames() const {
    return getState().materialNames;
}

std::optional<std::size_t> Model3D::findMaterial(std::string_view name) const {
    const std::vector<std::string>& names = getState().materialNames;
    const auto found = std::ranges::find(names, name);
    if (found == names.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - names.begin());
}

std::span<const Mesh3D> Model3D::getMeshes() const {
    return getState().meshes;
}

const std::optional<Splats3D>& Model3D::getSplats(std::size_t mesh) const {
    return getState().meshSplats.at(mesh);
}

const std::shared_ptr<const LineData3D>& Model3D::getLines(std::size_t mesh) const {
    return getState().meshLines.at(mesh);
}

const std::shared_ptr<const PointData3D>& Model3D::getPoints(std::size_t mesh) const {
    return getState().meshPoints.at(mesh);
}

const std::shared_ptr<const PointCloudData3D>& Model3D::getPointCloud(std::size_t mesh) const {
    return getState().meshClouds.at(mesh);
}

std::span<const Material3D> Model3D::getMeshMaterials(std::size_t mesh) const {
    return getState().meshMaterials.at(mesh);
}

std::span<const Material3D> Model3D::getMeshMaterials(std::size_t mesh, std::size_t variant) const {
    return getState().variantMaterials.at(mesh).at(variant);
}

std::optional<std::size_t> Model3D::findMaterialSlot(std::size_t mesh, std::string_view name) const {
    const State& held = getState();
    const std::vector<std::optional<std::size_t>>& slots = held.meshSlots.at(mesh);
    const auto found = std::ranges::find_if(slots, [&held, name](const std::optional<std::size_t>& material) { return material && held.materialNames[*material] == name; });
    if (found == slots.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - slots.begin());
}

std::span<const std::string> Model3D::getMaterialVariants() const {
    return getState().variants;
}

std::optional<std::size_t> Model3D::findMaterialVariant(std::string_view name) const {
    const std::vector<std::string>& variants = getState().variants;
    const auto found = std::ranges::find(variants, name);
    if (found == variants.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - variants.begin());
}

std::span<const float> Model3D::getMeshWeights(std::size_t mesh) const {
    return getState().meshWeights.at(mesh);
}

std::span<const ModelData3D::Node> Model3D::getNodes() const {
    return getState().nodes;
}

std::span<const std::size_t> Model3D::getRoots() const {
    const State& held = getState();
    return held.scenes.at(held.scene).roots;
}

std::span<const ModelData3D::Scene> Model3D::getScenes() const {
    return getState().scenes;
}

std::size_t Model3D::getScene() const {
    return getState().scene;
}

std::optional<std::size_t> Model3D::findScene(std::string_view name) const {
    const std::vector<ModelData3D::Scene>& scenes = getState().scenes;
    const auto found = std::ranges::find(scenes, name, &ModelData3D::Scene::name);
    if (found == scenes.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - scenes.begin());
}

const std::shared_ptr<const animation3d::Skeleton3D>& Model3D::getSkeleton() const {
    return getState().skeleton;
}

std::span<const std::shared_ptr<const animation3d::Skin3D>> Model3D::getSkins() const {
    return getState().skins;
}

std::span<const std::shared_ptr<const animation3d::Clip3D>> Model3D::getClips() const {
    return getState().clips;
}

std::size_t Model3D::getSkippedPrimitives() const {
    return getState().skippedPrimitives;
}

std::size_t Model3D::getSkippedChannels() const {
    return getState().skippedChannels;
}

const std::shared_ptr<const ModelData3D::Sounds>& Model3D::getSounds() const {
    return getState().sounds;
}

const std::optional<lighting3d::Environment3D>& Model3D::getEnvironment() const {
    return getState().environment;
}

std::span<const std::string> Model3D::getBehaviors() const {
    return getState().behaviors;
}

std::size_t Model3D::getBehavior() const {
    const State& held = getState();
    return held.objects ? held.objects->behavior : 0;
}

const std::shared_ptr<const gltf::Document>& Model3D::getObjects() const {
    return getState().objects;
}

const Model3D::State& Model3D::getState() const {
    if (!state) {
        throw std::logic_error("This model holds nothing. Load a model with the asset type \"model3d\" or make one from its meshes.");
    }

    return *state;
}

} // namespace haylen::graphics3d
