#include "3d/graphics/TraceMaterials3D.hpp"

#include <algorithm>
#include <bit>

#include "3d/graphics/MaterialBlocks3D.hpp"

namespace haylen::graphics3d {

bool TraceMaterials3D::traces(const Material3D& material) noexcept {
    if (!material.isValid() || material.hasShader()) {
        return false;
    }

    const Material3D::Options& options = material.getOptions();
    switch (options.model) {
    case Material3D::Model::Lit:
    case Material3D::Model::Unlit:
    case Material3D::Model::Lambert:
    case Material3D::Model::BlinnPhong:
    case Material3D::Model::Toon:
    case Material3D::Model::Hair:
        break;
    case Material3D::Model::ShadowOnly:
    case Material3D::Model::Normal:
    case Material3D::Model::Depth:
    case Material3D::Model::Distance:
    case Material3D::Model::Matcap:
        return false;
    }

    const bool plainDepth = options.depthTest == Material3D::DepthTest::Nearer || options.depthTest == Material3D::DepthTest::NearerOrEqual;
    const bool plainColor = options.blend == Material3D::Blend::Normal && options.colorWrite == Material3D::ColorWrite{} && options.toneMapped && !options.stencil;
    return plainDepth && plainColor && !options.overlay && !options.wireframeOnly && options.clipPlanes.empty() && options.environmentMapping == Material3D::EnvironmentMapping::None;
}

void TraceMaterials3D::clear() {
    sources.clear();
    records.assign(kVectors, Words{});
    records[kVectors - 2][0] = kLeftOut;
}

void TraceMaterials3D::add(const Material3D& material, math::Vec3 start) {
    const std::size_t first = records.size();
    records.resize(first + kVectors);
    if (!traces(material)) {
        records[first + kVectors - 2][0] = kLeftOut;
        return;
    }

    // A surface of the model `Lambert` reflects no highlight.
    Material3D::Options options = material.getOptions();
    if (options.model == Material3D::Model::Lambert) {
        options.specular = 0.0F;
        options.metallic = 0.0F;
    }

    // No path fades a surface with its distance, so the numbers of the fade carry the start of the projection.
    MaterialBlocks3D::Surface surface = MaterialBlocks3D::makeSurface(options, 0.0F, 0.0F);
    surface.volume = {surface.volume[0], start.x, start.y, start.z};
    const std::array<const graphics::Texture*, 5> textures{&options.baseColorTexture, &options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture};
    std::array<float, 5> layers{};
    for (std::size_t index = 0; index < textures.size(); ++index) {
        // The paths carry the light that reaches a point from every side, so no occlusion darkens it.
        const bool read = textures[index]->isValid() && textures[index] != &options.occlusionTexture;
        const bool colors = textures[index] == &options.baseColorTexture || textures[index] == &options.emissiveTexture;
        layers[index] = read ? findLayer(*textures[index], -1, colors ? TraceTextures3D::Content::Color : TraceTextures3D::Content::Values) : -1.0F;
        if (read) {
            surface.textures[index * 2 + 1][3] += getWraps(textures[index]->getOptions().wrapU, textures[index]->getOptions().wrapV);
        }
    }

    MaterialBlocks3D::Extensions extensions = MaterialBlocks3D::makeExtensions(options);
    const std::array<const Material3D::Map*, 29> maps = Material3D::getMaps(options);
    for (std::size_t map = 0; map < maps.size(); ++map) {
        const bool read = maps[map]->layer >= 0 && options.mapTexture.isValid() && std::ranges::find(kUnreadMaps, map) == kUnreadMaps.end();
        extensions.maps[map * 2][3] = read ? findLayer(options.mapTexture, maps[map]->layer, TraceTextures3D::Content::Values) : -1.0F;
    }

    const auto surfaceRows = std::bit_cast<std::array<Row, sizeof(MaterialBlocks3D::Surface) / sizeof(Row)>>(surface);
    const auto extensionRows = std::bit_cast<std::array<Row, sizeof(MaterialBlocks3D::Extensions) / sizeof(Row)>>(extensions);
    static_assert(surfaceRows.size() + extensionRows.size() + 2 == kVectors);
    const auto record = std::ranges::subrange(records.begin() + static_cast<std::ptrdiff_t>(first), records.end());
    const auto after = std::ranges::transform(surfaceRows, record.begin(), pack).out;
    std::ranges::transform(extensionRows, after, pack);

    const bool blends = options.alphaMode == Material3D::AlphaMode::Blend || options.alphaMode == Material3D::AlphaMode::Hashed;
    const float alphaMode = blends ? 2.0F : (options.alphaMode == Material3D::AlphaMode::Mask ? 1.0F : 0.0F);
    Words& kind = records[first + kVectors - 2];
    kind = pack({0.0F, layers[0], static_cast<float>(options.imageLayout), alphaMode});
    kind[0] = getFlags(options);
    records[first + kVectors - 1] = pack({layers[1], layers[2], layers[3], layers[4]});
}

std::uint32_t TraceMaterials3D::getFlags(const Material3D::Options& options) noexcept {
    const bool volume = options.transmission > 0.0F && options.refraction != Material3D::Refraction::Thin;
    const Material3D::ShadowFaces faces = options.shadowFaces;
    const bool backShadows = faces == Material3D::ShadowFaces::Back || faces == Material3D::ShadowFaces::Both || (faces == Material3D::ShadowFaces::Auto && options.doubleSided && !volume);
    std::uint32_t flags = 0;
    flags |= options.model == Material3D::Model::Unlit ? kUnlit : 0U;
    flags |= options.doubleSided ? kDoubleSided : 0U;
    flags |= options.flatShading ? kFlat : 0U;
    flags |= volume ? kVolume : 0U;
    flags |= faces != Material3D::ShadowFaces::Back ? kFrontShadows : 0U;
    flags |= backShadows ? kBackShadows : 0U;
    return flags;
}

float TraceMaterials3D::getWraps(graphics::Texture::Wrap wrapU, graphics::Texture::Wrap wrapV) noexcept {
    const auto getCode = [](graphics::Texture::Wrap wrap) { return wrap == graphics::Texture::Wrap::Border ? 0.0F : static_cast<float>(wrap); };
    return 2.0F * getCode(wrapU) + 8.0F * getCode(wrapV);
}

TraceMaterials3D::Words TraceMaterials3D::pack(const Row& row) noexcept {
    return std::bit_cast<Words>(row);
}

float TraceMaterials3D::findLayer(const graphics::Texture& texture, int layer, TraceTextures3D::Content content) {
    const TraceTextures3D::Source source{.texture = texture, .layer = layer, .content = content};
    const auto found = std::ranges::find(sources, source);
    const auto place = static_cast<float>(found - sources.begin());
    if (found == sources.end()) {
        sources.push_back(source);
    }

    return place;
}

} // namespace haylen::graphics3d
