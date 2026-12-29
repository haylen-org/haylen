#include "haylen/3d/graphics/Material3D.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "gpu/ImageInfo.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

// The options of a material, the version of its last change and its number, and the values of the uniforms and textures of its surface shader by name, so a reloaded shader takes the ones that still fit it, with their bytes as the blocks of the shader lay them out, packed again once the values or the version of the shader changed.
struct Material3D::State {
    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    ~State() {
        changes.fetch_add(1, std::memory_order_relaxed);
    }

    Options options;
    std::uint32_t id = 0;
    std::uint32_t version = 1;
    std::uint32_t casterVersion = 1;
    std::uint32_t optionsVersion = 1;

    // The material whose options this one took last, with the version that they had, so one that follows another in every frame copies them only once they change.
    std::uint32_t followedId = 0;
    std::uint32_t followedOptions = 0;
    graphics::ShaderValues values;
    std::vector<std::byte> bytes;
    std::uint32_t packedVersion = 0;
    std::uint32_t packedShader = 0;

    // What the variants of the shader take, a bit each, with the version of the contents of the shader that they were read from above them, or 0 until a frame asks for them and once the material took other options. Views that cull at once on several threads ask, so one value holds both, and a frame asks without allocating.
    std::atomic<std::uint64_t> traits{0};

    // The material of the contour with the version of the options that it follows.
    Material3D contour;
    std::uint32_t contourVersion = 0;

    // The material of the lines of the wireframe, which follows the options at once, with the version of the options that its shader and uniforms follow.
    Material3D wireframe;
    std::uint32_t wireframeVersion = 0;

    void pack();

    // The numbers taken so far, from any thread that makes materials.
    static std::atomic<std::uint32_t> lastId;

    // The changes of the contours of materials so far, from any thread that changes one.
    static std::atomic<std::uint32_t> contourChanges;

    // The changes of materials so far and the materials that ended, from any thread.
    static std::atomic<std::uint32_t> changes;
};

std::atomic<std::uint32_t> Material3D::State::lastId{0};
std::atomic<std::uint32_t> Material3D::State::contourChanges{0};
std::atomic<std::uint32_t> Material3D::State::changes{0};

void Material3D::State::pack() {
    const graphics::Shader& shader = options.shader;
    bytes.resize(graphics::ShaderValues::getPackedSize(shader));
    values.pack(shader, bytes);
    packedVersion = version;
    packedShader = shader.getVersion();
}

std::array<std::array<float, 4>, 2> Material3D::TextureTransform::getRows() const noexcept {
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    return {{{cosine * scale.x, sine * scale.y, offset.x, 0.0F}, {-sine * scale.x, cosine * scale.y, offset.y, static_cast<float>(texCoord)}}};
}

Material3D Material3D::create(const Options& options) {
    check(options);
    auto made = std::make_shared<State>();
    made->options = options;
    made->id = ++State::lastId;
    Material3D material(std::move(made));
    material.followWireframe();
    return material;
}

Material3D Material3D::create() {
    return create(Options{});
}

Material3D Material3D::share(std::shared_ptr<const Material3D> owner) noexcept {
    State* shared = owner->state.get();
    return Material3D(std::shared_ptr<State>(std::move(owner), shared));
}

// A new material gives the defaults, and the ranges are the shares that `create` accepts from 0 to 1.
void Material3D::describe(core::TypeBuilder<Material3D>& type) {
    const core::TypeDescriptor::Range share{.min = 0.0, .max = 1.0};
    type.name("Material3D").validity<&Material3D::isValid>();

    describeOption<&Options::model>(type, "model", {.group = "Surface", .hint = "How light reaches the surface, from the full model to cheap ones, a toon, hair, shadows alone or a value in place of the lights."});
    describeOption<&Options::baseColor>(type, "baseColor", {.group = "Surface", .hint = "The color of the surface, which tints the reflections of a metal."});
    describeOption<&Options::metallic>(type, "metallic", {.range = share, .group = "Surface", .hint = "From 0 for a dielectric, such as plastic or wood, to 1 for a metal."});
    describeOption<&Options::roughness>(type, "roughness", {.range = share, .group = "Surface", .hint = "From 0 for a mirror to 1 for a matte surface."});
    describeOption<&Options::normalScale>(type, "normalScale", {.group = "Surface", .hint = "How much the normal texture tilts the surface."});
    describeOption<&Options::occlusionStrength>(type, "occlusionStrength", {.range = share, .group = "Surface", .hint = "How much the occlusion texture darkens the light that comes from every side."});
    describeOption<&Options::emissiveColor>(type, "emissiveColor", {.group = "Emission", .hint = "The color of the light that the surface gives off, which black turns off."});
    describeOption<&Options::emissiveStrength>(type, "emissiveStrength", {.unit = "candela per square meter", .group = "Emission", .hint = "The strength of the light that the surface gives off."});

    describeOption<&Options::alphaMode>(type, "alphaMode", {.group = "Alpha", .hint = "How the alpha of the surface draws, which also picks the queue it draws in."});
    describeOption<&Options::alphaCutoff>(type, "alphaCutoff", {.range = share, .group = "Alpha", .hint = "The alpha that a masked surface draws from."});
    describeOption<&Options::depthWrite>(type, "depthWrite", {.group = "Alpha", .hint = "Whether the surface writes its depth."});
    describeOption<&Options::fadeStart>(type, "fadeStart", {.unit = "meters", .group = "Alpha", .hint = "The distance from the camera where the surface starts to fade out."});
    describeOption<&Options::fadeEnd>(type, "fadeEnd", {.unit = "meters", .group = "Alpha", .hint = "The distance from the camera where the surface is gone."});
    describeOption<&Options::softDistance>(type, "softDistance", {.unit = "meters", .group = "Alpha", .hint = "The distance over which a blended surface of a surface shader fades where it meets the surfaces behind it."});
    describeOption<&Options::doubleSided>(type, "doubleSided", {.group = "Alpha", .hint = "Whether the back faces draw too."});
    describeOption<&Options::singlePass>(type, "singlePass", {.group = "Alpha", .hint = "Whether a double-sided blended surface draws both of its faces in one draw."});
    describeOption<&Options::shadowFaces>(type, "shadowFaces", {.group = "Alpha", .hint = "Which faces cast the shadows of the lights."});
    describeOption<&Options::clipMode>(type, "clipMode", {.group = "Alpha", .hint = "Whether the clip planes cut what lies behind any of them or only what lies behind all of them."});
    describeOption<&Options::clipShadows>(type, "clipShadows", {.group = "Alpha", .hint = "Whether the clip planes cut the shadow of the surface too."});
    describeOption<&Options::overlay>(type, "overlay", {.group = "Alpha", .hint = "Whether the surface draws over everything in front of it."});
    describeOption<&Options::toneMapped>(type, "toneMapped", {.group = "Render", .hint = "Whether the light of the surface takes the exposure, the grading and the tone mapping of its view."});
    describeOption<&Options::fog>(type, "fog", {.group = "Render", .hint = "Whether the fog of its view lies in front of the surface."});

    const core::TypeDescriptor::Range order{.min = kMinRenderOrder, .max = kMaxRenderOrder};
    const core::TypeDescriptor::Range shells{.min = 1, .max = kMaxShells};
    describeOption<&Options::blend>(type, "blend", {.group = "Render", .hint = "How a blended surface lays its light over what lies behind it."});
    describeOption<&Options::depthTest>(type, "depthTest", {.group = "Render", .hint = "Which depth of the view lets a point of the surface draw."});
    describeOption<&Options::depthBias>(type, "depthBias", {.group = "Render", .hint = "How many of the smallest steps of depth the surface moves toward the camera."});
    describeOption<&Options::depthBiasSlope>(type, "depthBiasSlope", {.group = "Render", .hint = "How far the surface moves toward the camera for each step of its slope."});
    describeOption<&Options::renderOrder>(type, "renderOrder", {.range = order, .group = "Render", .hint = "The order of the surface among the surfaces of its queue, from the lowest."});
    describeOption<&Options::shells>(type, "shells", {.range = shells, .group = "Render", .hint = "How many times a surface shader that draws in shells, such as fur, draws the surface from the skin outward."});
    describeOption<&Options::flatShading>(type, "flatShading", {.group = "Render", .hint = "Whether a lit surface shows each face with the normal of its plane."});
    describeOption<&Options::dither>(type, "dither", {.group = "Render", .hint = "Whether the light of the surface takes a noise that hides the bands of a smooth gradient."});
    describeOption<&Options::reactive>(type, "reactive", {.group = "Render", .hint = "Whether a blended surface writes its alpha into the reactive mask that an upscaler reads."});

    describeOption<&Options::contourWidth>(type, "contourWidth", {.group = "Contour", .hint = "The width of the line around the surface and the edges of its parts, in its unit, and 0 for none."});
    describeOption<&Options::contourUnit>(type, "contourUnit", {.group = "Contour", .hint = "Whether the width counts meters, so the line thins with the distance, or points of the screen."});
    describeOption<&Options::contourColor>(type, "contourColor", {.group = "Contour", .hint = "The color of the line, which no light changes."});

    describeOption<&Options::wireframeWidth>(type, "wireframeWidth", {.unit = "points", .group = "Wireframe", .hint = "The width of the lines along the edges of the triangles, and 0 for none."});
    describeOption<&Options::wireframeColor>(type, "wireframeColor", {.group = "Wireframe", .hint = "The color of the lines with its alpha, which no light changes."});
    describeOption<&Options::wireframeOnly>(type, "wireframeOnly", {.group = "Wireframe", .hint = "Whether the lines draw alone, from both sides, without the surface."});

    describeOption<&Options::imageLayout>(type, "imageLayout", {.group = "Projection", .hint = "Whether each eye reads the whole of every texture or its half of a stereo image, side by side or top and bottom."});
    describeOption<&Options::projection>(type, "projection", {.group = "Projection", .hint = "Whether the textures read the texture coordinates of the mesh or the planes of the world or of the mesh."});
    describeOption<&Options::projectionScale>(type, "projectionScale", {.unit = "repeats per meter", .group = "Projection", .hint = "How often a projected texture repeats."});
    describeOption<&Options::projectionSharpness>(type, "projectionSharpness", {.group = "Projection", .hint = "How sharp the blend between the planes of the projection is, from 1 for a soft blend upward."});
    describeOption<&Options::stochasticTiling>(type, "stochasticTiling", {.group = "Projection", .hint = "Whether a texture that repeats over a large surface hides its grid."});

    describeOption<&Options::transmission>(type, "transmission", {.range = share, .group = "Transmission", .hint = "The share of the light behind the surface that passes through it."});
    describeOption<&Options::ior>(type, "ior", {.group = "Transmission", .hint = "The index of refraction, from 1 upward, which bends the light and sets how much a dielectric reflects."});
    describeOption<&Options::refraction>(type, "refraction", {.group = "Transmission", .hint = "The shape of the volume that the light crosses."});
    describeOption<&Options::thickness>(type, "thickness", {.unit = "meters", .group = "Transmission", .hint = "The thickness of the volume that the light crosses."});
    describeOption<&Options::attenuationColor>(type, "attenuationColor", {.group = "Transmission", .hint = "The color that the light takes inside the volume."});
    describeOption<&Options::attenuationDistance>(type, "attenuationDistance", {.unit = "meters", .group = "Transmission", .hint = "The distance after which the light inside the volume takes the attenuation color."});
    describeOption<&Options::dispersion>(type, "dispersion", {.group = "Transmission", .hint = "How far the index of refraction spreads over the colors, 20 over the Abbe number of the glass."});
    describeOption<&Options::caustics>(type, "caustics", {.group = "Transmission", .hint = "Whether the volume focuses the light it lets through into caustics on what lies behind it."});

    describeOption<&Options::specular>(type, "specular", {.range = share, .group = "Specular", .hint = "The strength of the reflection of a dielectric."});
    describeOption<&Options::specularColor>(type, "specularColor", {.group = "Specular", .hint = "The tint of the reflection of a dielectric."});
    describeOption<&Options::clearcoat>(type, "clearcoat", {.range = share, .group = "Clear coat", .hint = "The share of a clear varnish over the surface, as car paint has."});
    describeOption<&Options::clearcoatRoughness>(type, "clearcoatRoughness", {.range = share, .group = "Clear coat", .hint = "The roughness of the varnish."});
    describeOption<&Options::clearcoatNormalScale>(type, "clearcoatNormalScale", {.group = "Clear coat", .hint = "How much the normal map of the varnish tilts it."});
    describeOption<&Options::sheenColor>(type, "sheenColor", {.group = "Sheen", .hint = "The color of the glow of cloth at grazing angles, which black turns off."});
    describeOption<&Options::sheenRoughness>(type, "sheenRoughness", {.range = share, .group = "Sheen", .hint = "The roughness of the glow of cloth."});
    describeOption<&Options::iridescence>(type, "iridescence", {.range = share, .group = "Thin film", .hint = "The share of the colors of a thin film, as a soap bubble shows."});
    describeOption<&Options::iridescenceIor>(type, "iridescenceIor", {.group = "Thin film", .hint = "The index of refraction of the film, from 1 upward."});
    describeOption<&Options::iridescenceThicknessMinimum>(type, "iridescenceThicknessMinimum", {.unit = "nanometers", .group = "Thin film", .hint = "The thinnest the film gets."});
    describeOption<&Options::iridescenceThicknessMaximum>(type, "iridescenceThicknessMaximum", {.unit = "nanometers", .group = "Thin film", .hint = "The thickest the film gets."});
    describeOption<&Options::anisotropy>(type, "anisotropy", {.range = share, .group = "Anisotropy", .hint = "How far the highlight stretches along the tangents, as brushed metal shows."});
    describeOption<&Options::anisotropyRotation>(type, "anisotropyRotation", {.unit = "radians", .group = "Anisotropy", .hint = "The turn of the direction of the stretch."});
    describeOption<&Options::diffuseTransmission>(type, "diffuseTransmission", {.range = share, .group = "Diffuse transmission", .hint = "The share of the light on the back of a thin surface that glows through it, as a leaf or paper shows."});
    describeOption<&Options::diffuseTransmissionColor>(type, "diffuseTransmissionColor", {.group = "Diffuse transmission", .hint = "The color of the light that glows through."});
    describeOption<&Options::transmissionScatter>(type, "transmissionScatter", {.range = share, .group = "Transmission scatter", .hint = "The share of the transmission that scatters into diffuse light, as frosted glass and paper show."});
    describeOption<&Options::transmissionScatterColor>(type, "transmissionScatterColor", {.group = "Transmission scatter", .hint = "The color of the scattered light."});
    describeOption<&Options::transmissionScatterAnisotropy>(type, "transmissionScatterAnisotropy", {.group = "Transmission scatter", .hint = "Between -1 for light that scatters back and 1 for light that scatters through, without either end."});
    describeOption<&Options::flakes>(type, "flakes", {.range = share, .group = "Flakes", .hint = "The share of the flecks of metal in the base, as metallic paint has."});
    describeOption<&Options::flakeDensity>(type, "flakeDensity", {.unit = "cells per unit of the texture coordinates", .group = "Flakes", .hint = "How close the flecks sit."});
    describeOption<&Options::flakeTilt>(type, "flakeTilt", {.range = share, .group = "Flakes", .hint = "How far the flecks tilt."});
    describeOption<&Options::flakeRoughness>(type, "flakeRoughness", {.range = share, .group = "Flakes", .hint = "The roughness of the flecks."});
    describeOption<&Options::flakeColor>(type, "flakeColor", {.group = "Flakes", .hint = "The color of the flecks."});
    describeOption<&Options::retroreflection>(type, "retroreflection", {.range = share, .group = "Retroreflection", .hint = "The share of the reflection that goes back toward the light, as road signs show."});

    describeOption<&Options::subsurface>(type, "subsurface", {.range = share, .group = "Subsurface", .hint = "The share of the light that wanders under the surface, as in skin, wax and marble."});
    describeOption<&Options::subsurfaceColor>(type, "subsurfaceColor", {.group = "Subsurface", .hint = "The color that the light takes under the surface."});
    describeOption<&Options::subsurfaceRadius>(type, "subsurfaceRadius", {.unit = "meters", .group = "Subsurface", .hint = "How far the light wanders before it leaves."});
    describeOption<&Options::subsurfaceRadiusScale>(type, "subsurfaceRadiusScale", {.group = "Subsurface", .hint = "The share of the radius for each color."});
    describeOption<&Options::subsurfaceAnisotropy>(type, "subsurfaceAnisotropy", {.group = "Subsurface", .hint = "Between -1 for light that turns back and 1 for light that goes on, without either end."});

    describeOption<&Options::heightScale>(type, "heightScale", {.unit = "units of the texture coordinates", .group = "Relief", .hint = "How deep the height map carves the surface."});
    describeOption<&Options::detailNormalScale>(type, "detailNormalScale", {.group = "Relief", .hint = "How much the detail normal map tilts the surface."});
    describeOption<&Options::normalSpace>(type, "normalSpace", {.group = "Relief", .hint = "Whether the normal texture holds normals along the tangents of the surface or along the axes of the mesh."});
    describeOption<&Options::bumpScale>(type, "bumpScale", {.unit = "meters", .group = "Relief", .hint = "The height of the white of the bump map over its black."});
    describeOption<&Options::displacementScale>(type, "displacementScale", {.unit = "meters", .group = "Relief", .hint = "How far the white of the displacement map moves the vertices past its black."});
    describeOption<&Options::displacementBias>(type, "displacementBias", {.unit = "meters", .group = "Relief", .hint = "How far the black of the displacement map moves the vertices."});
    describeOption<&Options::lightMapRange>(type, "lightMapRange", {.group = "Light map", .hint = "The scale of the light that the light map holds."});
    describeOption<&Options::lightMapMaxLod>(type, "lightMapMaxLod", {.group = "Light map", .hint = "The smallest level of its image that the light map reads, from 0 for the full image."});
    describeOption<&Options::lightMapBicubic>(type, "lightMapBicubic", {.group = "Light map", .hint = "Whether the light map blends its texels by a cubic curve, which hides their steps up close."});

    describeOption<&Options::toonBands>(type, "toonBands", {.group = "Shading", .hint = "The number of flat bands of light of a toon surface, from 1 upward."});
    describeOption<&Options::toonSoftness>(type, "toonSoftness", {.range = share, .group = "Shading", .hint = "The share of a band that the edges between the bands soften over."});
    describeOption<&Options::hairShift>(type, "hairShift", {.range = core::TypeDescriptor::Range{.min = -1.0, .max = 1.0}, .group = "Shading", .hint = "How far the two highlights of hair shift along its strands."});
    describeOption<&Options::rangeStart>(type, "rangeStart", {.unit = "meters", .group = "Shading", .hint = "The distance up to which the depth and distance models show white."});
    describeOption<&Options::rangeEnd>(type, "rangeEnd", {.unit = "meters", .group = "Shading", .hint = "The distance from which the depth and distance models show black."});
    describeOption<&Options::environmentMapping>(type, "environmentMapping", {.group = "Environment mapping", .hint = "The sky that an unlit surface or a cheap lit model shows, reflected or refracted."});
    describeOption<&Options::environmentBlend>(type, "environmentBlend", {.group = "Environment mapping", .hint = "Whether the sky multiplies the color, mixes with it or adds to it."});
    describeOption<&Options::environmentStrength>(type, "environmentStrength", {.range = share, .group = "Environment mapping", .hint = "How much of the sky joins the color."});
    type.defaults<static_cast<Material3D (*)()>(&Material3D::create)>();
}

bool Material3D::isLit(Model model) noexcept {
    switch (model) {
    case Model::Lit:
    case Model::Lambert:
    case Model::BlinnPhong:
    case Model::Toon:
    case Model::Hair:
    case Model::ShadowOnly:
        return true;
    case Model::Unlit:
    case Model::Normal:
    case Model::Depth:
    case Model::Distance:
    case Model::Matcap:
        break;
    }

    return false;
}

bool Material3D::isSimple(Model model) noexcept {
    return model == Model::Lambert || model == Model::BlinnPhong;
}

bool Material3D::isDisplay(const Options& options) noexcept {
    return !isLit(options.model) && (options.model != Model::Unlit || options.environmentMapping != EnvironmentMapping::None);
}

bool Material3D::isTransmissive(const Options& options) noexcept {
    return options.transmission > 0.0F && (options.model == Model::Lit || options.model == Model::Toon || options.model == Model::Hair);
}

bool Material3D::hasSurfaceTextures() const noexcept {
    const Options& options = state->options;
    return options.metallicRoughnessTexture.isValid() || options.normalTexture.isValid() || options.occlusionTexture.isValid() || options.emissiveTexture.isValid();
}

bool Material3D::hasExtensions() const noexcept {
    const Options& options = state->options;
    const bool reflects = options.specular != 1.0F || options.specularColor != math::Color::white() || options.clearcoat > 0.0F || options.sheenColor != math::Color::black() || options.iridescence > 0.0F || options.anisotropy > 0.0F || options.retroreflection > 0.0F;
    const bool objectNormals = options.normalSpace == NormalSpace::Object && options.normalTexture.isValid();
    if (isSimple(options.model) || isDisplay(options)) {
        return objectNormals || hasExtendedAlpha();
    }

    const bool shades = options.model == Model::Toon || options.model == Model::Hair || options.model == Model::ShadowOnly;
    return shades || reflects || objectNormals || options.diffuseTransmission > 0.0F || options.transmissionScatter > 0.0F || options.flakes > 0.0F || options.subsurface > 0.0F || hasExtendedAlpha();
}

bool Material3D::hasExtendedAlpha() const noexcept {
    const Options& options = state->options;
    return options.mapTexture.isValid() || options.projection != Projection::Uv || options.stochasticTiling;
}

bool Material3D::isDisplaced() const noexcept {
    const Options& options = state->options;
    return !options.shader.isValid() && options.displacementMap.layer >= 0 && (options.displacementScale != 0.0F || options.displacementBias != 0.0F);
}

std::array<const Material3D::Map*, 29> Material3D::getMaps(const Options& options) noexcept {
    return {&options.clearcoatMap, &options.clearcoatRoughnessMap, &options.clearcoatNormalMap, &options.sheenColorMap, &options.sheenRoughnessMap, &options.specularMap, &options.specularColorMap, &options.iridescenceMap, &options.iridescenceThicknessMap, &options.anisotropyMap, &options.diffuseTransmissionMap, &options.diffuseTransmissionColorMap, &options.subsurfaceMap, &options.subsurfaceColorMap, &options.alphaMap, &options.heightMap, &options.detailColorMap, &options.detailNormalMap, &options.lightMap, &options.transmissionMap, &options.thicknessMap, &options.retroreflectionMap, &options.bumpMap, &options.displacementMap, &options.toonRampMap, &options.transmissionScatterMap, &options.transmissionScatterColorMap, &options.lightMapDirection, &options.shadowMask};
}

std::array<const Material3D::TextureTransform*, 5> Material3D::getTransforms(const Options& options) noexcept {
    return {&options.baseColorTransform, &options.metallicRoughnessTransform, &options.normalTransform, &options.occlusionTransform, &options.emissiveTransform};
}

bool Material3D::readsSecondCoordinates(const Options& options) noexcept {
    const std::array<const graphics::Texture*, 5> textures{&options.baseColorTexture, &options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture};
    const std::array<const TextureTransform*, 5> transforms = getTransforms(options);
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (textures[index]->isValid() && transforms[index]->texCoord == 1) {
            return true;
        }
    }

    for (const Map* map : getMaps(options)) {
        if (map->layer >= 0 && map->transform.texCoord == 1) {
            return true;
        }
    }

    return false;
}

const Material3D::Options& Material3D::getOptions() const noexcept {
    return state->options;
}

// A material whose cap names the material itself holds no handle of itself, which would keep it alive for good.
void Material3D::setOptions(const Options& value) {
    if (value.clipCap && value.clipCap->material && *value.clipCap->material == *this) {
        Options own = value;
        own.clipCap->material.reset();
        setOptions(own);
        return;
    }

    check(value);
    if (state->options == value) {
        return;
    }

    takeOptions(value);
}

void Material3D::takeOptions(const Options& value) {
    if (state->options.contourWidth != value.contourWidth || state->options.contourUnit != value.contourUnit) {
        State::contourChanges.fetch_add(1, std::memory_order_relaxed);
    }

    const bool casts = castsOtherwise(value);
    state->options = value;
    ++state->optionsVersion;
    state->followedId = 0;
    noteChange(casts);
    state->traits.store(0, std::memory_order_relaxed);
    followWireframe();
}

// Every option counts unless it is named here, so an option that joins later draws the shadow once too often and never leaves an old one. The alpha of the color cuts a masked caster, so only its light may change.
bool Material3D::castsOtherwise(const Options& value) const {
    Options shown = value;
    const Options& held = state->options;
    shown.baseColor = {held.baseColor.r, held.baseColor.g, held.baseColor.b, value.baseColor.a};
    shown.metallic = held.metallic;
    shown.roughness = held.roughness;
    shown.emissiveColor = held.emissiveColor;
    shown.emissiveStrength = held.emissiveStrength;
    shown.renderOrder = held.renderOrder;
    return shown != held;
}

void Material3D::noteChange(bool casts) noexcept {
    ++state->version;
    state->casterVersion += casts ? 1U : 0U;
    State::changes.fetch_add(1, std::memory_order_relaxed);
}

void Material3D::assign(const Material3D& source) {
    if (source.state == state) {
        return;
    }

    if (state->followedId != source.state->id || state->followedOptions != source.state->optionsVersion) {
        takeOptions(source.state->options);
        state->followedId = source.state->id;
        state->followedOptions = source.state->optionsVersion;
    } else {
        noteChange();
    }

    state->values = source.state->values;
}

void Material3D::assignApart(const Material3D& source) {
    assign(source);
    const Material3D* const closing = source.findClipCap();
    if (closing == nullptr || closing == &source) {
        return;
    }

    Material3D cap = create();
    cap.assign(*closing);
    state->options.clipCap = ClipCap::of(cap);
    state->followedId = 0;
}

std::uint32_t Material3D::getId() const noexcept {
    return state->id;
}

std::uint32_t Material3D::getVersion() const noexcept {
    return state->version;
}

std::uint32_t Material3D::getCasterVersion() const noexcept {
    return state->casterVersion;
}

std::uint32_t Material3D::getOptionsVersion() const noexcept {
    return state->optionsVersion;
}

bool Material3D::hasShader() const noexcept {
    return state->options.shader.isValid();
}

int Material3D::getShells() const {
    const graphics::Shader& shader = state->options.shader;
    if (!shader.isValid()) {
        return 0;
    }

    return (readTraits(shader) & kShellsTrait) != 0 ? state->options.shells : 0;
}

bool Material3D::readsBarycentrics() const {
    const graphics::Shader& shader = state->options.shader;
    return shader.isValid() && (readTraits(shader) & kBarycentricTrait) != 0;
}

bool Material3D::hasCaster() const {
    const graphics::Shader& shader = state->options.shader;
    return !shader.isValid() || (readTraits(shader) & kCasterTrait) != 0;
}

bool Material3D::hasRawShader() const {
    const graphics::Shader& shader = state->options.shader;
    return shader.isValid() && (readTraits(shader) & kRawTrait) != 0;
}

std::uint64_t Material3D::readTraits(const graphics::Shader& shader) const {
    const std::uint64_t version = std::uint64_t{shader.getVersion()} << kTraitsVersionShift;
    const std::uint64_t kept = state->traits.load(std::memory_order_relaxed);
    if (kept >> kTraitsVersionShift == shader.getVersion()) {
        return kept;
    }

    const std::uint64_t shells = declares(shader, kShellsFeature) ? kShellsTrait : 0U;
    const std::uint64_t barycentrics = declares(shader, kBarycentricFeature) ? kBarycentricTrait : 0U;
    const std::uint64_t caster = declares(shader, kCasterFeature) ? kCasterTrait : 0U;
    const std::uint64_t raw = isRawShader(shader) ? kRawTrait : 0U;
    const std::uint64_t traits = version | shells | barycentrics | caster | raw;
    state->traits.store(traits, std::memory_order_relaxed);
    return traits;
}

Material3D::ClipCap Material3D::ClipCap::of(const Material3D& material) {
    return {.closes = true, .material = std::make_shared<const Material3D>(material)};
}

bool Material3D::ClipCap::operator==(const ClipCap& other) const noexcept {
    if (closes != other.closes || (material == nullptr) != (other.material == nullptr)) {
        return false;
    }

    return material == nullptr || *material == *other.material;
}

const Material3D* Material3D::findClipCap() const noexcept {
    const std::optional<ClipCap>& cap = state->options.clipCap;
    if (!cap || !cap->closes) {
        return nullptr;
    }

    return cap->material ? cap->material.get() : this;
}

bool Material3D::staysOpen() const noexcept {
    const std::optional<ClipCap>& cap = state->options.clipCap;
    return cap && !cap->closes;
}

bool Material3D::hasContour() const noexcept {
    return state->options.contourWidth > 0.0F;
}

std::uint32_t Material3D::getChanges() noexcept {
    return State::changes.load(std::memory_order_relaxed);
}

std::uint32_t Material3D::getContourChanges() noexcept {
    return State::contourChanges.load(std::memory_order_relaxed);
}

void Material3D::prepareContour(const graphics::Shader& shader) const {
    const Options& options = state->options;
    if (state->contour.isValid() && state->contourVersion == state->version && state->contour.getOptions().shader == shader) {
        return;
    }

    // The line tests and writes the depth as the surface does, in the same queue and order, and a hidden channel hides it too. It draws only where the stencil of the front faces of the surface lets it, though it is drawn from back faces, and leaves the stencil to the surface.
    std::optional<Stencil> stencil = options.stencil;
    if (stencil) {
        stencil->back.reset();
        stencil->writeMask = 0;
    }

    const Options line{
        .model = Model::Unlit,
        .alphaMode = options.alphaMode,
        .alphaCutoff = options.alphaCutoff,
        .depthWrite = options.depthWrite,
        .depthTest = options.depthTest,
        .depthBias = options.depthBias,
        .depthBiasSlope = options.depthBiasSlope,
        .colorWrite = options.colorWrite,
        .stencil = stencil,
        .renderOrder = options.renderOrder,
        .clipPlanes = options.clipPlanes,
        .clipMode = options.clipMode,
        .toneMapped = options.toneMapped,
        .fog = options.fog,
        .shader = shader,
    };
    if (state->contour.isValid()) {
        state->contour.setOptions(line);
    } else {
        state->contour = create(line);
    }

    const bool opaque = options.alphaMode == AlphaMode::Opaque;
    const bool fades = options.fadeStart != options.fadeEnd;
    const math::Color color = options.contourColor.getLinear();
    const std::array<std::array<float, 4>, 2> rows = options.baseColorTransform.getRows();
    state->contour.set("contour_shape", std::array<float, 4>{options.contourWidth, options.contourUnit == ContourUnit::Points ? 1.0F : 0.0F, opaque ? 1.0F : 0.0F, 0.0F});
    state->contour.set("contour_color", std::array<float, 4>{color.r, color.g, color.b, 1.0F});
    state->contour.set("contour_cut", std::array<float, 4>{options.baseColor.a, options.fadeStart, fades ? 1.0F / (options.fadeEnd - options.fadeStart) : 0.0F, 0.0F});
    state->contour.set("contour_transform", std::array<float, 8>{rows[0][0], rows[0][1], rows[0][2], rows[0][3], rows[1][0], rows[1][1], rows[1][2], rows[1][3]});
    state->contour.setTexture("contour_texture", opaque ? graphics::Texture{} : options.baseColorTexture);
    state->contourVersion = state->version;
}

const Material3D& Material3D::getContour() const noexcept {
    return state->contour;
}

bool Material3D::hasWireframe() const noexcept {
    return state->options.wireframeWidth > 0.0F;
}

bool Material3D::drawsSurface() const noexcept {
    return !(state->options.wireframeOnly && hasWireframe());
}

const Material3D& Material3D::getWireframe() const noexcept {
    return state->wireframe;
}

// The lines lie on the triangles of the surface, so a surface that hides what lies at its own depth lets them draw there, one step of the depth nearer. They blend in the order of the surface where its stencil lets it draw, and leave the depth and the stencil to it.
void Material3D::followWireframe() const {
    const Options& options = state->options;
    if (options.wireframeWidth == 0.0F) {
        return;
    }

    std::optional<Stencil> stencil = options.stencil;
    if (stencil) {
        stencil->writeMask = 0;
    }

    DepthTest test = options.depthTest;
    if (test == DepthTest::Nearer) {
        test = DepthTest::NearerOrEqual;
    } else if (test == DepthTest::Farther) {
        test = DepthTest::FartherOrEqual;
    }

    const float step = test == DepthTest::NearerOrEqual ? 1.0F : 0.0F;
    const Options lines{
        .model = Model::Unlit,
        .alphaMode = AlphaMode::Blend,
        .depthWrite = DepthWrite::Never,
        .depthTest = test,
        .depthBias = options.depthBias + step,
        .depthBiasSlope = options.depthBiasSlope + step,
        .colorWrite = options.colorWrite,
        .stencil = stencil,
        .renderOrder = options.renderOrder,
        .reactive = false,
        .doubleSided = options.doubleSided || options.wireframeOnly,
        .singlePass = true,
        .clipPlanes = options.clipPlanes,
        .clipMode = options.clipMode,
        .overlay = options.overlay,
        .toneMapped = options.toneMapped,
        .fog = options.fog,
        .shader = state->wireframe.isValid() ? state->wireframe.getOptions().shader : graphics::Shader{},
    };
    if (state->wireframe.isValid()) {
        state->wireframe.setOptions(lines);
    } else {
        state->wireframe = create(lines);
    }
}

void Material3D::prepareWireframe(const graphics::Shader& shader) const {
    Material3D& lines = state->wireframe;
    if (state->wireframeVersion == state->version && lines.getOptions().shader == shader) {
        return;
    }

    if (lines.getOptions().shader != shader) {
        Options shaded = lines.getOptions();
        shaded.shader = shader;
        lines.setOptions(shaded);
    }

    const Options& options = state->options;
    const math::Color color = options.wireframeColor.getLinear();
    const bool fades = options.fadeStart != options.fadeEnd;
    lines.set("wire_shape", std::array<float, 4>{options.wireframeWidth, 0.0F, 0.0F, 0.0F});
    lines.set("wire_color", std::array<float, 4>{color.r, color.g, color.b, color.a});
    lines.set("wire_fade", std::array<float, 4>{options.fadeStart, fades ? 1.0F / (options.fadeEnd - options.fadeStart) : 0.0F, 0.0F, 0.0F});
    state->wireframeVersion = state->version;
}

bool Material3D::declares(const graphics::Shader& shader, std::string_view feature) {
    const std::vector<std::string_view> features = shader.getFeatures();
    return std::ranges::find(features, feature) != features.end();
}

const graphics::Shader& Material3D::getValuedShader() const {
    const graphics::Shader& shader = state->options.shader;
    if (!shader.isValid()) {
        throw std::logic_error("The material has no surface shader, so it has no uniforms or textures of its own. Give it a shader with the option \"shader\".");
    }

    return shader;
}

void Material3D::set(std::string_view name, float value) {
    const std::array<float, 1> values{value};
    set(name, values);
}

void Material3D::set(std::string_view name, math::Vec2 value) {
    const std::array<float, 2> values{value.x, value.y};
    set(name, values);
}

void Material3D::set(std::string_view name, math::Vec3 value) {
    const std::array<float, 3> values{value.x, value.y, value.z};
    set(name, values);
}

void Material3D::set(std::string_view name, math::Color value) {
    Parameters3D::checkMaterialUniform(getValuedShader(), name);
    if (state->values.set(getValuedShader(), name, value)) {
        noteChange();
    }
}

void Material3D::set(std::string_view name, const math::Mat4& value) {
    set(name, std::span<const float>(value.values));
}

void Material3D::set(std::string_view name, std::span<const float> values) {
    Parameters3D::checkMaterialUniform(getValuedShader(), name);
    if (state->values.set(getValuedShader(), name, values)) {
        noteChange();
    }
}

void Material3D::setTexture(std::string_view name, graphics::Texture texture) {
    if (state->values.setTexture(getValuedShader(), name, std::move(texture))) {
        noteChange();
    }
}

std::vector<float> Material3D::get(std::string_view name) const {
    Parameters3D::checkMaterialUniform(getValuedShader(), name);
    return state->values.get(getValuedShader(), name);
}

graphics::Texture Material3D::getTexture(std::string_view name) const {
    return state->values.getTexture(getValuedShader(), name);
}

std::span<const std::byte> Material3D::getUniformBytes() const {
    if (!state->options.shader.isValid()) {
        return {};
    }

    if (state->packedVersion != state->version || state->packedShader != state->options.shader.getVersion()) {
        state->pack();
    }

    return state->bytes;
}

graphics::Texture Material3D::getTextureAt(int slot) const {
    const graphics::Shader& shader = state->options.shader;
    return shader.isValid() ? state->values.getTextureAt(shader, slot) : graphics::Texture{};
}

void Material3D::check(const Options& options) {
    math::ColorCheck::check(options.baseColor, "baseColor", "a material");
    math::ColorCheck::check(options.emissiveColor, "emissiveColor", "a material");

    if (!(std::isfinite(options.alphaCutoff) && options.alphaCutoff >= 0.0F)) {
        throw std::invalid_argument("The alpha cutoff of a material must be a finite number of 0 or more.");
    }

    if (!(options.metallic >= 0.0F && options.metallic <= 1.0F)) {
        throw std::invalid_argument("The metallic share of a material must lie from 0 to 1.");
    }

    if (!(options.roughness >= 0.0F && options.roughness <= 1.0F)) {
        throw std::invalid_argument("The roughness of a material must lie from 0 to 1.");
    }

    if (!(options.occlusionStrength >= 0.0F && options.occlusionStrength <= 1.0F)) {
        throw std::invalid_argument("The occlusion strength of a material must lie from 0 to 1.");
    }

    if (!std::isfinite(options.normalScale)) {
        throw std::invalid_argument("The normal scale of a material must be a finite number.");
    }

    if (!(std::isfinite(options.emissiveStrength) && options.emissiveStrength >= 0.0F)) {
        throw std::invalid_argument("The emissive strength of a material must be a finite number of 0 or more.");
    }

    if (!(options.transmission >= 0.0F && options.transmission <= 1.0F)) {
        throw std::invalid_argument("The transmission of a material must lie from 0 to 1.");
    }

    if (!(std::isfinite(options.ior) && options.ior >= 1.0F)) {
        throw std::invalid_argument("The index of refraction of a material must be a finite number of 1 or more.");
    }

    if (!(std::isfinite(options.thickness) && options.thickness >= 0.0F)) {
        throw std::invalid_argument("The thickness of a material must be a finite number of 0 or more.");
    }

    math::ColorCheck::check(options.attenuationColor, "attenuationColor", "a material");

    if (!(options.attenuationDistance > 0.0F)) {
        throw std::invalid_argument("The attenuation distance of a material must be above 0, or infinite for light that keeps its color.");
    }

    checkModel(options);

    if (options.transmission > 0.0F && !options.toneMapped) {
        throw std::invalid_argument("A material without tone mapping draws after the light of its view, so no light passes through it. Turn on its tone mapping, or set its transmission to 0.");
    }

    if (!(std::isfinite(options.fadeStart) && options.fadeStart >= 0.0F && std::isfinite(options.fadeEnd) && options.fadeEnd >= 0.0F)) {
        throw std::invalid_argument("The fade distances of a material must be finite numbers of meters of 0 or more.");
    }

    if (options.fadeStart != options.fadeEnd && options.shader.isValid()) {
        throw std::invalid_argument("Only the standard surface fades with the distance, so a material with a shader of its own reads the distance in its shader. Set its fade distances equal, or leave out its shader.");
    }

    if (options.fadeStart != options.fadeEnd && options.alphaMode != AlphaMode::Hashed && options.alphaMode != AlphaMode::Blend) {
        throw std::invalid_argument("A material that fades with the distance takes the alpha mode \"hashed\" or \"blend\", which draw the alpha that the fade lowers.");
    }

    if (!(std::isfinite(options.depthBias) && std::isfinite(options.depthBiasSlope))) {
        throw std::invalid_argument("The depth bias and the depth bias slope of a material must be finite numbers.");
    }

    if (options.renderOrder < kMinRenderOrder || options.renderOrder > kMaxRenderOrder) {
        throw std::invalid_argument("The render order of a material must be a whole number from -128 to 127.");
    }

    if (options.blend != Blend::Normal && options.alphaMode != AlphaMode::Blend) {
        throw std::invalid_argument("Only a blended surface lays its light over what lies behind it, so a material with a blend other than \"normal\" takes the alpha mode \"blend\".");
    }

    checkBlendEquation(options.blendEquation);

    for (const std::string& tag : options.tags) {
        if (tag.empty()) {
            throw std::invalid_argument("A tag of a material must hold a name, such as \"water\".");
        }
    }

    if (!(std::isfinite(options.softDistance) && options.softDistance >= 0.0F)) {
        throw std::invalid_argument("The soft distance of a material must be a finite number of meters of 0 or more.");
    }

    if (options.softDistance > 0.0F && (!options.shader.isValid() || options.transmission > 0.0F)) {
        throw std::invalid_argument("Only a material with a surface shader and without transmission fades softly, so give it a shader, such as the particles of \"graphics3d.surfaceShader\", or set its soft distance to 0.");
    }

    if (options.shader.isValid()) {
        checkShader(options.shader);
    }

    if (isRawShader(options.shader)) {
        checkRaw(options);
    }

    if (options.shells < 1 || options.shells > kMaxShells) {
        throw std::invalid_argument(std::format("The shells of a material must be a whole number from 1 to {}.", kMaxShells));
    }

    if (options.shells > 1 && !(options.shader.isValid() && declares(options.shader, kShellsFeature))) {
        throw std::invalid_argument("Only a material whose surface shader draws in shells, such as the fur of \"graphics3d.surfaceShader\", takes more than one shell. Give it such a shader, or set its shells to 1.");
    }

    ClipPlanes3D::check(options.clipPlanes);
    if (options.clipCap && options.clipCap->closes) {
        checkClipCap(options.clipCap->material ? options.clipCap->material->getOptions() : options);
    }

    checkContour(options);
    checkWireframe(options);
    checkTexture(options.baseColorTexture, "base color");
    checkTexture(options.metallicRoughnessTexture, "metallic and roughness");
    checkTexture(options.normalTexture, "normal");
    checkTexture(options.occlusionTexture, "occlusion");
    checkTexture(options.emissiveTexture, "emissive");
    checkTexture(options.matcapTexture, "matcap");
    checkData(options.metallicRoughnessTexture, "metallic and roughness");
    checkData(options.normalTexture, "normal");
    checkData(options.occlusionTexture, "occlusion");
    checkExtensions(options);
}

// A material that another one closes takes no cap that has another material itself, so no two materials keep each other alive.
void Material3D::checkClipCap(const Options& options) {
    const bool solid = options.alphaMode == AlphaMode::Opaque && !isTransmissive(options) && options.depthWrite != DepthWrite::Never && options.toneMapped && !options.overlay;
    if (!solid) {
        throw std::invalid_argument("A cap closes a cut with a solid face, so its material needs the alpha mode \"opaque\", tone mapping and its depth, and no transmission and no overlay. Give the cap such a material with \"clipCap\", or set \"clipCap\" to false.");
    }

    if (options.stencil || options.shells > 1 || options.displacementMap.layer >= 0) {
        throw std::invalid_argument("A cap is one flat face that the renderer finds with the stencil, so its material takes no stencil, no shells and no displacement map. Give the cap another material with \"clipCap\", or set \"clipCap\" to false.");
    }

    if (options.clipCap && options.clipCap->material) {
        throw std::invalid_argument("The material of a cap closes its own cuts with another material. Set \"clipCap\" of the material of the cap to true or false.");
    }
}

// The contour draws the mesh again without the shader and the maps of its surface, so a surface that they move or cut takes none.
void Material3D::checkContour(const Options& options) {
    if (!(std::isfinite(options.contourWidth) && options.contourWidth >= 0.0F)) {
        throw std::invalid_argument("The contour width of a material must be a finite number of 0 or more.");
    }

    math::ColorCheck::check(options.contourColor, "contourColor", "a material");

    if (options.contourWidth == 0.0F) {
        return;
    }

    if (options.alphaMode == AlphaMode::Blend || options.transmission > 0.0F || options.overlay) {
        throw std::invalid_argument("The contour of a material shows its back faces behind the surface that hides them, so only a solid material takes one. Give it the alpha mode \"opaque\", \"mask\" or \"hashed\", no transmission and no overlay, or set its contour width to 0.");
    }

    if (options.shader.isValid()) {
        throw std::invalid_argument("Only the standard surface draws a contour, since a shader of its own may move the vertices or cut the surface away from the line. Set the contour width of the material to 0, or leave out its shader.");
    }

    if (options.displacementMap.layer >= 0) {
        throw std::invalid_argument("A displacement map moves the surface away from its contour, so a material with a contour takes none. Raise the mesh itself with \"displace\" of its data, or set the contour width to 0.");
    }

    const bool cuts = options.alphaMode == AlphaMode::Mask || options.alphaMode == AlphaMode::Hashed;
    if (cuts && (options.alphaMap.layer >= 0 || options.heightMap.layer >= 0 || options.projection != Projection::Uv || options.stochasticTiling || options.imageLayout != ImageLayout3D::Mono)) {
        throw std::invalid_argument("The contour of a masked or a hashed material is cut by the alpha of its base color texture along the texture coordinates, so the material takes no alpha map, height map, projection, stochastic tiling or stereo image. Leave them out, or set its contour width to 0.");
    }
}

// The lines draw the mesh again without the shader and the displacement of its surface, so a surface that they move takes none.
void Material3D::checkWireframe(const Options& options) {
    if (!(std::isfinite(options.wireframeWidth) && options.wireframeWidth >= 0.0F)) {
        throw std::invalid_argument("The wireframe width of a material must be a finite number of 0 or more.");
    }

    math::ColorCheck::check(options.wireframeColor, "wireframeColor", "a material");

    if (options.wireframeOnly && options.contourWidth > 0.0F) {
        throw std::invalid_argument("A material that draws its wireframe alone has no surface for a contour to surround. Set its contour width to 0, or draw the wireframe over the surface.");
    }

    if (options.wireframeWidth == 0.0F) {
        return;
    }

    if (options.shader.isValid()) {
        throw std::invalid_argument("Only the standard surface draws a wireframe, since a shader of its own may move the vertices away from the lines. Set the wireframe width of the material to 0, or draw the lines in its shader, which reads the coordinates of the triangles with the feature \"barycentric\".");
    }

    if (options.displacementMap.layer >= 0) {
        throw std::invalid_argument("A displacement map moves the surface away from its wireframe, so a material with a wireframe takes none. Raise the mesh itself with \"displace\" of its data, or set the wireframe width to 0.");
    }
}

// Each model takes the options that it shows, and an option that it would leave out in silence stops the material.
void Material3D::checkModel(const Options& options) {
    const Model model = options.model;
    const std::string_view name = core::EnumNames<Model>::name(model);
    if (options.transmission > 0.0F && !isTransmissive(options)) {
        throw std::invalid_argument(std::format("A material of the model \"{}\" lets no light through, so its transmission must be 0. Give it the model \"lit\", \"toon\" or \"hair\", or set its transmission to 0.", name));
    }

    const bool maps = options.environmentMapping != EnvironmentMapping::None;
    if (maps && model != Model::Unlit && !isSimple(model)) {
        throw std::invalid_argument(std::format("Only a material of the model \"unlit\", \"lambert\" or \"blinnPhong\" takes an environment mapping, since the model \"{}\" reflects the environment by itself or shows no color of its own. Give it one of those models, or set its environment mapping to \"none\".", name));
    }

    const bool reflects = model == Model::Lit || model == Model::Toon || model == Model::Hair;
    if (options.reflectionEnvironment && !reflects && !maps) {
        throw std::invalid_argument(std::format("A material of the model \"{}\" reflects no sky, so it takes no reflection environment. Give it an environment mapping, make it lit, or leave out its reflection environment.", name));
    }

    if (options.shader.isValid() && ((model != Model::Lit && model != Model::Unlit) || maps)) {
        throw std::invalid_argument("Only the standard surface draws the models besides \"lit\" and \"unlit\" and an environment mapping, so a material with a shader of its own shades in its shader. Set its model to \"lit\" or \"unlit\" and its environment mapping to \"none\", or leave out its shader.");
    }

    if (model == Model::ShadowOnly && options.alphaMode != AlphaMode::Blend) {
        throw std::invalid_argument("A material of the model \"shadowOnly\" shows what lies behind it wherever no shadow falls, so it takes the alpha mode \"blend\".");
    }

    if (model == Model::Matcap && !options.matcapTexture.isValid()) {
        throw std::invalid_argument("A material of the model \"matcap\" shows the picture of a lit ball, so it needs its matcap texture. Set the texture before the model, or both at once.");
    }

    if (!(std::isfinite(options.toonBands) && options.toonBands >= 1.0F)) {
        throw std::invalid_argument("The toon bands of a material must be a finite number of 1 or more.");
    }

    if (!(options.hairShift >= -1.0F && options.hairShift <= 1.0F)) {
        throw std::invalid_argument("The hair shift of a material must lie from -1 to 1.");
    }

    if (!(std::isfinite(options.rangeStart) && options.rangeStart >= 0.0F && std::isfinite(options.rangeEnd) && options.rangeEnd >= 0.0F && options.rangeStart != options.rangeEnd)) {
        throw std::invalid_argument("The start and the end of the range of a material must be two different finite numbers of meters of 0 or more.");
    }

    checkShare(options.toonSoftness, "toon softness");
    checkShare(options.environmentStrength, "environment strength");
}

// The layers follow the ranges of their extensions of glTF, and their maps the layers of one texture array.
void Material3D::checkExtensions(const Options& options) {
    if (!(std::isfinite(options.dispersion) && options.dispersion >= 0.0F)) {
        throw std::invalid_argument("The dispersion of a material must be a finite number of 0 or more.");
    }

    checkShare(options.specular, "specular strength");
    checkShare(options.clearcoat, "clear coat");
    checkShare(options.clearcoatRoughness, "clear coat roughness");
    checkShare(options.sheenRoughness, "sheen roughness");
    checkShare(options.iridescence, "thin film");
    checkShare(options.anisotropy, "anisotropy");
    checkShare(options.diffuseTransmission, "diffuse transmission");
    checkShare(options.transmissionScatter, "transmission scatter");
    checkShare(options.flakes, "share of flakes");
    checkShare(options.flakeTilt, "flake tilt");
    checkShare(options.flakeRoughness, "flake roughness");
    checkShare(options.subsurface, "subsurface");
    checkShare(options.retroreflection, "retroreflection");
    const std::array<std::pair<const math::Color&, std::string_view>, 7> colors{{
        {options.specularColor, "specularColor"},
        {options.sheenColor, "sheenColor"},
        {options.diffuseTransmissionColor, "diffuseTransmissionColor"},
        {options.transmissionScatterColor, "transmissionScatterColor"},
        {options.flakeColor, "flakeColor"},
        {options.subsurfaceColor, "subsurfaceColor"},
        {options.subsurfaceRadiusScale, "subsurfaceRadiusScale"},
    }};
    for (const auto& [color, property] : colors) {
        math::ColorCheck::check(color, property, "a material");
    }

    if (!std::isfinite(options.clearcoatNormalScale) || !std::isfinite(options.anisotropyRotation)) {
        throw std::invalid_argument("The clear coat normal scale and the anisotropy rotation of a material must be finite numbers.");
    }

    if (!(std::isfinite(options.iridescenceIor) && options.iridescenceIor >= 1.0F)) {
        throw std::invalid_argument("The index of refraction of the thin film of a material must be a finite number of 1 or more.");
    }

    const bool thicknesses = std::isfinite(options.iridescenceThicknessMinimum) && std::isfinite(options.iridescenceThicknessMaximum);
    if (!(thicknesses && options.iridescenceThicknessMinimum >= 0.0F && options.iridescenceThicknessMaximum >= 0.0F)) {
        throw std::invalid_argument("The thicknesses of the thin film of a material must be finite numbers of nanometers of 0 or more.");
    }

    if (!(std::isfinite(options.flakeDensity) && options.flakeDensity > 0.0F)) {
        throw std::invalid_argument("The flake density of a material must be a finite number of cells above 0 for each unit of its texture coordinates.");
    }

    if (!(std::isfinite(options.projectionScale) && options.projectionScale > 0.0F)) {
        throw std::invalid_argument("The projection scale of a material must be a finite number of repeats above 0 for each meter.");
    }

    if (!(std::isfinite(options.projectionSharpness) && options.projectionSharpness >= 1.0F)) {
        throw std::invalid_argument("The projection sharpness of a material must be a finite number of 1 or more.");
    }

    if (!(std::isfinite(options.heightScale) && options.heightScale >= 0.0F)) {
        throw std::invalid_argument("The height scale of a material must be a finite number of 0 or more, in units of its texture coordinates.");
    }

    if (!std::isfinite(options.detailNormalScale)) {
        throw std::invalid_argument("The detail normal scale of a material must be a finite number.");
    }

    if (!(std::isfinite(options.bumpScale) && std::isfinite(options.displacementScale) && std::isfinite(options.displacementBias))) {
        throw std::invalid_argument("The bump scale, the displacement scale and the displacement bias of a material must be finite numbers of meters.");
    }

    if (options.normalSpace == NormalSpace::Object && options.projection != Projection::Uv) {
        throw std::invalid_argument("A normal texture of the space \"object\" holds the normals of one mesh along its texture coordinates, which no projection reads. Set the projection of the material to \"uv\", or its normal space to \"tangent\".");
    }

    if (!(std::isfinite(options.lightMapRange) && options.lightMapRange > 0.0F)) {
        throw std::invalid_argument("The light map range of a material must be a finite number above 0.");
    }

    if (!(std::isfinite(options.lightMapMaxLod) && options.lightMapMaxLod >= 0.0F)) {
        throw std::invalid_argument("The highest level of detail of the light map of a material must be a finite number of 0 or more.");
    }

    if (options.lightMap.layer < 0 && (options.lightMapDirection.layer >= 0 || options.shadowMask.layer >= 0)) {
        throw std::invalid_argument("The light map direction and the shadow mask of a material go with its light map. Give the material a light map, or leave them out.");
    }

    const bool reads = options.projection != Projection::Uv || options.stochasticTiling;
    if (reads && options.shader.isValid()) {
        throw std::invalid_argument("Only the standard surface projects its textures and tiles them at random, so a material with a shader of its own reads its textures in its shader. Set its projection to \"uv\" and turn off its stochastic tiling, or leave out its shader.");
    }

    if (!(std::isfinite(options.subsurfaceRadius) && options.subsurfaceRadius > 0.0F)) {
        throw std::invalid_argument("The subsurface radius of a material must be a finite number of meters above 0.");
    }

    if (!(options.subsurfaceAnisotropy > -1.0F && options.subsurfaceAnisotropy < 1.0F)) {
        throw std::invalid_argument("The subsurface anisotropy of a material must lie between -1 and 1, without either end.");
    }

    if (!(options.transmissionScatterAnisotropy > -1.0F && options.transmissionScatterAnisotropy < 1.0F)) {
        throw std::invalid_argument("The transmission scatter anisotropy of a material must lie between -1 and 1, without either end.");
    }

    for (const TextureTransform* transform : getTransforms(options)) {
        checkTransform(*transform);
    }

    const graphics::Texture& texture = options.mapTexture;
    if (texture.isValid() && (texture.getType() != gpu::Device::TextureType::Array || texture.getColorSpace() != graphics::Texture::ColorSpace::Linear)) {
        throw std::invalid_argument("The map texture of a material must be a texture array of the color space \"linear\", which holds every map of the material as values, such as one made with \"graphics3d.newMapTexture\".");
    }

    if (texture.isValid()) {
        texture.getResource()->requireFilterable("The map texture of a material");
    }

    const int layers = texture.isValid() ? texture.getLayers() : 0;
    for (const Map* map : getMaps(options)) {
        if (map->layer < -1 || map->layer >= layers) {
            throw std::invalid_argument(std::format("A map of a material names a layer that its map texture of {} layers lacks. Give the material a map texture with that layer, or leave the map out.", layers));
        }

        checkTransform(map->transform);
        if (map->wrapU == graphics::Texture::Wrap::Border || map->wrapV == graphics::Texture::Wrap::Border) {
            throw std::invalid_argument("A map of a material wraps with \"clamp\", \"repeat\" or \"mirror\", not with \"border\".");
        }
    }
}

void Material3D::checkTransform(const TextureTransform& transform) {
    if (transform.texCoord != 0 && transform.texCoord != 1) {
        throw std::invalid_argument("A texture or a map of a material reads the texture coordinates 0 or 1.");
    }

    const bool finite = std::isfinite(transform.offset.x) && std::isfinite(transform.offset.y) && std::isfinite(transform.rotation) && std::isfinite(transform.scale.x) && std::isfinite(transform.scale.y);
    if (!finite) {
        throw std::invalid_argument("The offset, rotation and scale of a texture or a map of a material must be finite numbers.");
    }
}

void Material3D::checkShare(float value, std::string_view name) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument(std::format("The {} of a material must lie from 0 to 1.", name));
    }
}

void Material3D::checkBlendEquation(const BlendEquation& equation) {
    using Factor = gpu::Device::BlendFactor;
    const std::array factors{equation.sourceColor, equation.destinationColor, equation.sourceAlpha, equation.destinationAlpha};
    const bool readsBlendColor = std::ranges::any_of(factors, [](Factor factor) { return factor == Factor::BlendColor || factor == Factor::OneMinusBlendColor; });
    if (readsBlendColor) {
        throw std::invalid_argument("A material holds no blend color, so its blend equation takes no factor \"blendColor\" or \"oneMinusBlendColor\".");
    }
}

// A shader of a material holds the program of the surface contract or the program of a raw shader, and binds only flat, layered, cube and volume textures that a material sets.
void Material3D::checkShader(const graphics::Shader& shader) {
    const std::vector<std::string> programs = shader.getSourcePrograms();
    if (programs.size() != 1 || (programs.front() != kSurfaceProgram && programs.front() != kRawProgram)) {
        throw std::invalid_argument(std::format("The shader \"{}\" is neither a surface shader nor a raw shader of 3D. Compile it from a source that includes \"haylen/3d/surface3d.glsl\" and declares no program of its own, or that includes \"haylen/3d/raw3d.glsl\" and declares the program \"raw3d\".", shader.getName()));
    }

    for (const graphics::Shader::TextureSlot& texture : shader.getTextures()) {
        if (texture.multisampled) {
            throw std::invalid_argument(std::format("The surface shader \"{}\" declares the multisampled texture \"{}\", which no material binds. Declare it as a \"texture2D\" to sample a texture of the material.", shader.getName(), texture.name));
        }
    }

    if (!shader.getStorageBuffers().empty()) {
        throw std::invalid_argument(std::format("The surface shader \"{}\" reads the storage buffer \"{}\", which no material binds. A material reads only the storage buffers of the shader library, while a renderer of a plugin draws a shader with storage buffers of its own and binds them through the graphics device.", shader.getName(), shader.getStorageBuffers().front()));
    }
}

// A raw shader draws its color unlit and reads no depth of its view, which a soft surface fades into.
void Material3D::checkRaw(const Options& options) {
    if (options.model == Model::Lit) {
        throw std::invalid_argument(std::format("The raw shader \"{}\" draws its color as it is, without the lights of its world. Set the \"model\" of its material to \"unlit\".", options.shader.getName()));
    }

    if (options.softDistance > 0.0F) {
        throw std::invalid_argument(std::format("The raw shader \"{}\" reads no depth of its view, so it does not fade softly. Set the \"softDistance\" of its material to 0.", options.shader.getName()));
    }

    if (options.flatShading || options.dither) {
        throw std::invalid_argument(std::format("The raw shader \"{}\" writes its color as it is, so it shades no faces flat and dithers nothing. Set the \"flatShading\" and \"dither\" of its material to false.", options.shader.getName()));
    }
}

bool Material3D::isRawShader(const graphics::Shader& shader) {
    return shader.isValid() && shader.getSourcePrograms().front() == kRawProgram;
}

// The metallic share, the roughness, the normal and the occlusion are values that a surface reads as they are, so a texture of colors would bend them by the curve of sRGB.
void Material3D::checkData(const graphics::Texture& texture, std::string_view role) {
    if (texture.isValid() && texture.getColorSpace() != graphics::Texture::ColorSpace::Linear) {
        throw std::invalid_argument(std::format("The {} texture of a material holds values, not colors, so it takes a texture of the color space \"linear\", such as one loaded with the option colorSpace = \"linear\", not one of \"{}\".", role, core::EnumNames<graphics::Texture::ColorSpace>::name(texture.getColorSpace())));
    }
}

void Material3D::checkTexture(const graphics::Texture& texture, std::string_view role) {
    if (texture.isValid() && texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The {} texture of a material must be a flat texture, not one of the kind \"{}\".", role, graphics::Texture::typeName(texture.getType())));
    }

    if (texture.isValid() && gpu::ImageInfo::isDepth(texture.getFormat())) {
        throw std::invalid_argument(std::format("The {} texture of a material must hold colors, not the depth of a render target.", role));
    }

    if (texture.isValid() && !texture.getResource()->isFilterable()) {
        texture.getResource()->requireFilterable(std::format("The {} texture of a material", role));
    }
}

} // namespace haylen::graphics3d
