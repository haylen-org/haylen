#include "haylen/3d/graphics/VertexAnimation3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

struct VertexAnimation3D::State {
    Mesh3D mesh;
    graphics::Texture texture;
    std::vector<VertexAnimationData3D::Clip> clips;
    std::vector<std::optional<std::size_t>> materials;
    math::Box3D box;
    std::size_t vertices = 0;
    std::size_t vertexTexels = 0;
};

VertexAnimation3D VertexAnimation3D::create(graphics::Device& device, const VertexAnimationData3D& data, std::string_view label) {
    // The last row of the texture holds zeros past the last texel.
    const std::size_t texels = data.getTexels().size() / 4;
    const std::size_t rows = (texels + VertexAnimationData3D::kTexelsPerRow - 1) / VertexAnimationData3D::kTexelsPerRow;
    if (rows > static_cast<std::size_t>(device.getMaxTextureSize())) {
        throw std::invalid_argument(std::format("The frames of a vertex animation need a texture of {} rows, but this device holds at most {}. Bake fewer clips, a lower rate or a mesh with fewer vertices.", rows, device.getMaxTextureSize()));
    }

    std::vector<std::byte> pixels(rows * VertexAnimationData3D::kTexelsPerRow * 4);
    std::ranges::copy(std::as_bytes(data.getTexels()), pixels.begin());
    const std::array<std::span<const std::byte>, 1> levels{pixels};
    const graphics::Device::TextureData image{.width = static_cast<int>(VertexAnimationData3D::kTexelsPerRow), .height = static_cast<int>(rows), .levels = levels};

    auto made = std::make_shared<State>();
    made->mesh = Mesh3D::create(device, data.getMesh(), {.contour = false, .label = label});
    made->mesh.setBounds(data.getBox());
    made->texture = device.createTexture(image, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear});
    made->clips.assign(data.getClips().begin(), data.getClips().end());
    made->materials.assign(data.getMaterials().begin(), data.getMaterials().end());
    made->box = data.getBox();
    made->vertices = data.getMesh().getVertexCount();
    made->vertexTexels = data.getVertexTexels();
    return VertexAnimation3D(std::move(made));
}

VertexAnimation3D VertexAnimation3D::share(std::shared_ptr<const VertexAnimation3D> owner) noexcept {
    State* held = owner->state.get();
    return VertexAnimation3D(std::shared_ptr<State>(std::move(owner), held));
}

const VertexAnimation3D::State& VertexAnimation3D::getState() const {
    if (!state) {
        throw std::logic_error("The vertex animation is empty. Load one from a file or make one of its data first.");
    }

    return *state;
}

const Mesh3D& VertexAnimation3D::getMesh() const {
    return getState().mesh;
}

const graphics::Texture& VertexAnimation3D::getTexture() const {
    return getState().texture;
}

std::span<const VertexAnimationData3D::Clip> VertexAnimation3D::getClips() const {
    return getState().clips;
}

std::optional<std::size_t> VertexAnimation3D::findClip(std::string_view name) const {
    const std::vector<VertexAnimationData3D::Clip>& clips = getState().clips;
    const auto found = std::ranges::find(clips, name, &VertexAnimationData3D::Clip::name);
    return found != clips.end() ? std::optional(static_cast<std::size_t>(found - clips.begin())) : std::nullopt;
}

std::span<const std::optional<std::size_t>> VertexAnimation3D::getMaterials() const {
    return getState().materials;
}

math::Vec4 VertexAnimation3D::getCustomData(const Playback& playback) const {
    if (playback.clip >= getState().clips.size()) {
        throw std::out_of_range(std::format("The vertex animation has {} clips and none at the place {}.", getState().clips.size(), playback.clip));
    }
    if (!std::isfinite(playback.speed) || !std::isfinite(playback.time) || !std::isfinite(playback.worldTime)) {
        throw std::invalid_argument("A vertex animation plays at a finite speed, from a finite time.");
    }

    // The lead over the time of the world is taken in doubles, so a world that ran for hours starts a clip where it was asked.
    const double lead = static_cast<double>(playback.time) - playback.worldTime * static_cast<double>(playback.speed);
    return {static_cast<float>(lead), playback.speed, static_cast<float>(playback.clip), 0.0F};
}

void VertexAnimation3D::writeTo(Material3D& material) const {
    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("vertex_animation_box") == nullptr) {
        throw std::invalid_argument("Only a material whose surface shader pastes the block \"haylen_vertex_animation3d\" takes a vertex animation. Take the surface \"vertexAnimation\" of \"graphics3d.surfaceShader\", or include \"haylen/3d/vertexanimation3d.glsl\" in the shader.");
    }

    const State& source = getState();
    const math::Vec3 size = source.box.getSize();
    std::array<float, VertexAnimationData3D::kMaxClips * 4> table{};
    for (std::size_t index = 0; index < source.clips.size(); ++index) {
        const VertexAnimationData3D::Clip& clip = source.clips[index];
        table[index * 4] = static_cast<float>(clip.firstFrame);
        table[index * 4 + 1] = static_cast<float>(clip.frameCount);
        table[index * 4 + 2] = clip.framesPerSecond;
        table[index * 4 + 3] = clip.loop ? 1.0F : 0.0F;
    }

    material.set("vertex_animation_box", std::array<float, 4>{source.box.min.x, source.box.min.y, source.box.min.z, static_cast<float>(source.vertices)});
    material.set("vertex_animation_size", std::array<float, 4>{size.x, size.y, size.z, static_cast<float>(source.vertexTexels)});
    material.set("vertex_animation_clips", table);
    material.setTexture("vertex_animation_frames", source.texture);
}

Material3D VertexAnimation3D::makeMaterial(const graphics::Shader& surface, const Material3D& source) const {
    const Material3D::Options& look = source.getOptions();
    Material3D::Options options;
    options.model = look.model == Material3D::Model::Unlit ? Material3D::Model::Unlit : Material3D::Model::Lit;
    options.alphaMode = look.alphaMode;
    options.alphaCutoff = look.alphaCutoff;
    options.depthWrite = look.depthWrite;
    options.blend = look.blend;
    options.blendEquation = look.blendEquation;
    options.depthTest = look.depthTest;
    options.depthBias = look.depthBias;
    options.depthBiasSlope = look.depthBiasSlope;
    options.colorWrite = look.colorWrite;
    options.stencil = look.stencil;
    options.renderOrder = look.renderOrder;
    options.tags = look.tags;
    options.flatShading = look.flatShading;
    options.dither = look.dither;
    options.reactive = look.reactive;
    options.doubleSided = look.doubleSided;
    options.singlePass = look.singlePass;
    options.shadowFaces = look.shadowFaces;
    options.clipPlanes = look.clipPlanes;
    options.clipMode = look.clipMode;
    options.clipShadows = look.clipShadows;
    options.clipCap = look.clipCap;
    if (const Material3D* const cap = source.findClipCap()) {
        options.clipCap = Material3D::ClipCap::of(*cap);
    }

    options.overlay = look.overlay;
    options.toneMapped = look.toneMapped;
    options.fog = look.fog;
    options.reflectionEnvironment = look.reflectionEnvironment;
    options.shader = surface;

    Material3D material = Material3D::create(options);
    writeTo(material);
    const math::Color base = look.baseColor.getLinear();
    const math::Color light = look.emissiveColor.getLinear();
    const bool encoded = look.baseColorTexture.isValid() && look.baseColorTexture.isSampledEncoded();
    material.set("crowd_color", std::array<float, 4>{base.r, base.g, base.b, base.a});
    material.set("crowd_emission", std::array<float, 4>{light.r * look.emissiveStrength, light.g * look.emissiveStrength, light.b * look.emissiveStrength, 0.0F});
    material.set("crowd_settings", std::array<float, 4>{look.roughness, look.metallic, encoded ? 1.0F : 0.0F, 0.0F});

    const std::array<std::array<float, 4>, 2> rows = look.baseColorTransform.getRows();
    std::array<float, 8> placed{};
    std::ranges::copy(rows[1], std::ranges::copy(rows[0], placed.begin()).out);
    material.set("crowd_rows", placed);
    if (look.baseColorTexture.isValid()) {
        material.setTexture("crowd_texture", look.baseColorTexture);
    }

    return material;
}

std::vector<Material3D> VertexAnimation3D::makeMaterials(const graphics::Shader& surface, std::span<const Material3D> sources) const {
    std::vector<Material3D> made;
    made.reserve(getState().materials.size());
    for (const std::optional<std::size_t>& place : getState().materials) {
        if (place && *place >= sources.size()) {
            throw std::invalid_argument(std::format("The vertex animation draws with the material {} of its model, but the list holds {}. Give it the materials of the model that it was baked from.", *place + 1, sources.size()));
        }

        made.push_back(makeMaterial(surface, place ? sources[*place] : Material3D::create({.metallic = 1.0F, .roughness = 1.0F})));
    }

    return made;
}

} // namespace haylen::graphics3d
