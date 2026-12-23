#include "3d/graphics/MaterialBlocks3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The number of a model as the standard surface reads it, a shading model of `haylen/3d/surface3d.glsl` for the models that the lights reach, and what a surface without lights shows for the others, by the numbers of `mesh3d.glsl`.
int MaterialBlocks3D::getModelNumber(Material3D::Model model) noexcept {
    switch (model) {
    case Material3D::Model::Lit:
    case Material3D::Model::Unlit:
        break;
    case Material3D::Model::Toon:
    case Material3D::Model::Matcap:
        return 1;
    case Material3D::Model::Hair:
    case Material3D::Model::Normal:
        return 2;
    case Material3D::Model::ShadowOnly:
    case Material3D::Model::Depth:
        return 3;
    case Material3D::Model::Lambert:
    case Material3D::Model::Distance:
        return 4;
    case Material3D::Model::BlinnPhong:
        return 5;
    }

    return 0;
}

// A texture of sRGB values that the sampler does not decode, such as the bytes of an image or the half floats of an image of Display P3, reaches the program as it is, and the program decodes it. A material without a normal texture takes a normal scale of 0, so the white texture in its place leaves the normal of the surface as it is.
MaterialBlocks3D::Surface MaterialBlocks3D::makeSurface(const Material3D::Options& options, float alphaDraw, float noise) noexcept {
    const math::Color base = options.baseColor.getLinear();
    const math::Color emissive = options.emissiveColor.getLinear();
    const math::Color attenuation = options.attenuationColor.getLinear();
    const float baseEncoded = options.baseColorTexture.isSampledEncoded() ? 1.0F : 0.0F;
    const float emissiveEncoded = options.emissiveTexture.isSampledEncoded() ? 1.0F : 0.0F;
    const float normalScale = options.normalTexture.isValid() ? options.normalScale : 0.0F;
    const float strength = options.emissiveStrength;
    // The fade runs from 0 at its start to 1 at its end, whichever way the distances go.
    const bool fades = options.fadeStart != options.fadeEnd;
    const float fadeScale = fades ? 1.0F / (options.fadeEnd - options.fadeStart) : 0.0F;
    Surface block{
        .baseColor = {base.r, base.g, base.b, base.a},
        .settings = {options.alphaCutoff, baseEncoded, alphaDraw, noise},
        .surface = {options.metallic, options.roughness, normalScale, options.occlusionStrength},
        .emission = {emissive.r * strength, emissive.g * strength, emissive.b * strength, emissiveEncoded},
        .transmission = {options.transmission, options.ior, options.thickness, 1.0F / options.attenuationDistance},
        .attenuation = {attenuation.r, attenuation.g, attenuation.b, static_cast<float>(options.refraction)},
        .volume = {options.dispersion, options.fadeStart, fadeScale, fades ? 1.0F : 0.0F},
        .projection = {static_cast<float>(options.projection), options.projectionScale, options.projectionSharpness, options.stochasticTiling ? 1.0F : 0.0F},
        .model = {static_cast<float>(getModelNumber(options.model)), options.rangeStart, 1.0F / (options.rangeEnd - options.rangeStart), options.matcapTexture.isSampledEncoded() ? 1.0F : 0.0F},
        .sky = {static_cast<float>(options.environmentMapping), static_cast<float>(options.environmentBlend), options.environmentStrength, 0.0F},
    };

    // Every texture reads the half of its eye by the layout of the material, in the fourth number of its first row.
    const std::array<const Material3D::TextureTransform*, 5> transforms = Material3D::getTransforms(options);
    for (std::size_t index = 0; index < transforms.size(); ++index) {
        const Rows rows = makeRows(*transforms[index]);
        block.textures[index * 2] = rows.first;
        block.textures[index * 2][3] = static_cast<float>(options.imageLayout);
        block.textures[index * 2 + 1] = rows.second;
    }

    return block;
}

// The rows of a texture transform turn its texture coordinates by the texture transform of glTF, the scale, then the turn and then the offset, and name its set of texture coordinates in the fourth number of the second row.
MaterialBlocks3D::Rows MaterialBlocks3D::makeRows(const Material3D::TextureTransform& transform) noexcept {
    const std::array<std::array<float, 4>, 2> rows = transform.getRows();
    return {.first = rows[0], .second = rows[1]};
}

// The rows of each map of the material turn its texture coordinates as those of a texture do, and name its layer and its wraps besides its set of texture coordinates, whose codes are the values of `graphics::Texture::Wrap`.
MaterialBlocks3D::Extensions MaterialBlocks3D::makeExtensions(const Material3D::Options& options) noexcept {
    const math::Color sheen = options.sheenColor.getLinear();
    const math::Color specular = options.specularColor.getLinear();
    const math::Color diffuse = options.diffuseTransmissionColor.getLinear();
    const math::Color flake = options.flakeColor.getLinear();
    const math::Color subsurface = options.subsurfaceColor.getLinear();
    const math::Color scatter = options.transmissionScatterColor.getLinear();
    const math::Color& radiusScale = options.subsurfaceRadiusScale;
    const float radius = options.subsurfaceRadius;
    Extensions block{
        .clearcoat = {options.clearcoat, options.clearcoatRoughness, options.clearcoatNormalScale, options.retroreflection},
        .sheen = {sheen.r, sheen.g, sheen.b, options.sheenRoughness},
        .specular = {specular.r, specular.g, specular.b, options.specular},
        .iridescence = {options.iridescence, options.iridescenceIor, options.iridescenceThicknessMinimum, options.iridescenceThicknessMaximum},
        .anisotropy = {options.anisotropy, std::cos(options.anisotropyRotation), std::sin(options.anisotropyRotation), options.lightMapBicubic ? 1.0F : 0.0F},
        .diffuseTransmission = {diffuse.r, diffuse.g, diffuse.b, options.diffuseTransmission},
        .flakes = {options.flakes, options.flakeDensity, options.flakeTilt, options.flakeRoughness},
        .flakeColor = {flake.r, flake.g, flake.b, 0.0F},
        .subsurface = {subsurface.r, subsurface.g, subsurface.b, options.subsurface},
        .subsurfaceRadius = {radius * radiusScale.r, radius * radiusScale.g, radius * radiusScale.b, options.subsurfaceAnisotropy},
        .relief = {options.heightScale, options.detailNormalScale, options.lightMapRange, options.bumpScale},
        .displacement = {options.displacementScale, options.displacementBias, options.normalSpace == Material3D::NormalSpace::Object && options.normalTexture.isValid() ? 1.0F : 0.0F, std::exp2(std::min(options.lightMapMaxLod, kMostLevels))},
        .shading = {options.toonBands, options.toonSoftness, options.hairShift, options.transmissionScatterAnisotropy},
        .transmissionScatter = {scatter.r, scatter.g, scatter.b, options.transmissionScatter},
    };

    const std::array<const Material3D::Map*, 29> maps = Material3D::getMaps(options);
    for (std::size_t index = 0; index < maps.size(); ++index) {
        const Material3D::Map& map = *maps[index];
        Rows rows = makeRows(map.transform);
        rows.first[3] = static_cast<float>(map.layer);
        rows.second[3] += 2.0F * static_cast<float>(map.wrapU) + 8.0F * static_cast<float>(map.wrapV);
        block.maps[index * 2] = rows.first;
        block.maps[index * 2 + 1] = rows.second;
    }

    return block;
}

} // namespace haylen::graphics3d
