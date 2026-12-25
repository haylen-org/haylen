#include "3d/graphics/Substitutes3D.hpp"

#include <algorithm>

#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

bool Substitutes3D::draws(DebugView3D view) noexcept {
    return view == DebugView3D::BaseColor || view == DebugView3D::Uvs || view == DebugView3D::MipLevels || view == DebugView3D::Metallic || view == DebugView3D::Occlusion;
}

const Material3D* Substitutes3D::find(const Material3D& source, const Mesh3D& mesh, DebugView3D view, const graphics::Shader& values, std::uint64_t frame) {
    if (!hasValue(source, mesh, view)) {
        return nullptr;
    }

    // A mesh without texture coordinates reads no texture, so it takes a substitute of its own.
    const bool coordinates = mesh.has(MeshData3D::Semantic::Uv0);
    const std::uint64_t key = (std::uint64_t{source.getId()} << 8U) | (static_cast<std::uint64_t>(view) << 1U) | (coordinates ? 1U : 0U);
    Entry& entry = entries[key];
    entry.frame = frame;
    const bool made = entry.material.isValid();
    if (!made) {
        entry.material = Material3D::create();
    }

    const bool changed = !made || entry.version != source.getVersion();
    entry.version = source.getVersion();
    if (view == DebugView3D::BaseColor) {
        if (changed) {
            copyColor(entry.material, source);
        }

        return &entry.material;
    }

    // The first level that a streamed texture holds changes without a change of the material.
    const Value value = getValue(source.getOptions(), mesh, view);
    if (changed) {
        copyValue(entry.material, source.getOptions(), value, values);
    } else if (view == DebugView3D::MipLevels) {
        entry.material.set("value_settings", value.settings);
    }

    return &entry.material;
}

void Substitutes3D::collect(std::uint64_t frame) {
    if (!entries.empty()) {
        std::erase_if(entries, [frame](const auto& entry) { return entry.second.frame + kKeptFrames < frame; });
    }
}

// Only the standard material tells its values. A surface whose vertices a displacement map moves draws where the shader of the values cannot follow it, and one that reads its textures along a projection or at random reads them at no one place.
bool Substitutes3D::hasValue(const Material3D& source, const Mesh3D& mesh, DebugView3D view) noexcept {
    if (view == DebugView3D::BaseColor) {
        return true;
    }

    if (source.hasShader() || source.isDisplaced()) {
        return false;
    }

    const Material3D::Options& options = source.getOptions();
    const bool coordinates = mesh.has(MeshData3D::Semantic::Uv0);
    const bool placed = options.projection == Material3D::Projection::Uv && !options.stochasticTiling;
    const bool lit = Material3D::isLit(options.model) && options.model != Material3D::Model::ShadowOnly;
    switch (view) {
    case DebugView3D::Uvs:
        return coordinates && placed;
    case DebugView3D::MipLevels:
        return coordinates && placed && options.baseColorTexture.isValid();
    case DebugView3D::Metallic:
        return lit && !Material3D::isSimple(options.model) && (placed || !options.metallicRoughnessTexture.isValid());
    case DebugView3D::Occlusion:
        return lit && (placed || !options.occlusionTexture.isValid());
    default:
        break;
    }

    return false;
}

Substitutes3D::Value Substitutes3D::getValue(const Material3D::Options& options, const Mesh3D& mesh, DebugView3D view) noexcept {
    const bool coordinates = mesh.has(MeshData3D::Semantic::Uv0);
    if (view == DebugView3D::Metallic) {
        const bool textured = coordinates && options.metallicRoughnessTexture.isValid();
        return {.texture = &options.metallicRoughnessTexture, .transform = &options.metallicRoughnessTransform, .settings = {2.0F, options.metallic, textured ? 1.0F : 0.0F, 0.0F}};
    }

    if (view == DebugView3D::Occlusion) {
        const bool textured = coordinates && options.occlusionTexture.isValid();
        return {.texture = &options.occlusionTexture, .transform = &options.occlusionTransform, .settings = {3.0F, 0.0F, textured ? options.occlusionStrength : 0.0F, 0.0F}};
    }

    Value value{.texture = &options.baseColorTexture, .transform = &options.baseColorTransform};
    if (view == DebugView3D::MipLevels) {
        const graphics::Texture& texture = options.baseColorTexture;
        const int first = texture.getLoadedLevel();
        const int last = texture.getOptions().hasMipmaps() ? std::max(texture.getMipLevels() - 1 - first, 0) : 0;
        value.settings = {1.0F, static_cast<float>(last), static_cast<float>(first), 0.0F};
    }

    return value;
}

// The base color with its alpha, without light, emission, the light behind the surface and what draws beside it.
void Substitutes3D::copyColor(Material3D& target, const Material3D& source) {
    target.assign(source);
    Material3D::Options options = source.getOptions();
    options.model = Material3D::Model::Unlit;
    options.emissiveColor = math::Color::black();
    options.emissiveTexture = {};
    options.environmentMapping = Material3D::EnvironmentMapping::None;
    options.reflectionEnvironment.reset();
    options.transmission = 0.0F;
    options.diffuseTransmission = 0.0F;
    options.transmissionScatter = 0.0F;
    options.contourWidth = 0.0F;
    options.wireframeWidth = 0.0F;
    options.wireframeOnly = false;
    options.softDistance = 0.0F;
    options.dither = false;
    options.toneMapped = true;
    target.setOptions(options);
}

// The state that places the surface stays its own: the faces it draws and the bias of its depth. The fog would change the value that the surface shows.
void Substitutes3D::copyValue(Material3D& target, const Material3D::Options& options, const Value& value, const graphics::Shader& values) {
    target.setOptions({.model = Material3D::Model::Unlit, .depthBias = options.depthBias, .depthBiasSlope = options.depthBiasSlope, .doubleSided = options.doubleSided, .fog = false, .shader = values});
    const std::array<std::array<float, 4>, 2> rows = value.transform->getRows();
    target.set("value_settings", value.settings);
    target.set("value_across", rows[0]);
    target.set("value_down", rows[1]);
    target.setTexture("value_texture", *value.texture);
}

} // namespace haylen::graphics3d
