#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class Shaders3D;

// A `.material3d` file as its decoder reads it on a worker: the options of the material under their Lua names, without the textures and the shader that load as assets of their own, the files of those with the options of each load, and the values and textures of the uniforms of its shader by name. Every mistake names the file and the key, and `create` makes the material on the frame thread once the files it names loaded.
class MaterialFile3D final {
  public:
    // A texture that the file names: the option of the material or the uniform of the shader that takes it, its path in the package and the options of its load.
    struct TextureFile {
        std::string target;
        std::string path{};
        core::Json options;
    };

    // A value of a uniform of the shader: its numbers, or a color in sRGB.
    struct Value {
        std::string name;
        std::vector<float> numbers{};
        std::optional<math::Color> color{};
    };

    // The keys of a file: every option of `graphics3d.newMaterial` but the reflection environment, which a script gives the material it loads, and the values and textures of its shader.
    static constexpr std::array<std::string_view, 147> kKeys{"preset", "shader", "values", "textures", "softDistance", "model", "baseColor", "baseColorTexture", "metallic", "roughness", "metallicRoughnessTexture", "normalTexture", "normalScale", "occlusionTexture", "occlusionStrength", "emissiveColor", "emissiveTexture", "emissiveStrength", "baseColorTransform", "metallicRoughnessTransform", "normalTransform", "occlusionTransform", "emissiveTransform", "projection", "projectionScale", "projectionSharpness", "stochasticTiling", "imageLayout", "alphaMode", "alphaCutoff", "depthWrite", "fadeStart", "fadeEnd", "transmission", "ior", "refraction", "thickness", "attenuationColor", "attenuationDistance", "dispersion", "caustics", "specular", "specularColor", "clearcoat", "clearcoatRoughness", "clearcoatNormalScale", "sheenColor", "sheenRoughness", "iridescence", "iridescenceIor", "iridescenceThicknessMinimum", "iridescenceThicknessMaximum", "anisotropy", "anisotropyRotation", "diffuseTransmission", "diffuseTransmissionColor", "transmissionScatter", "transmissionScatterColor", "transmissionScatterAnisotropy", "flakes", "flakeDensity", "flakeTilt", "flakeRoughness", "flakeColor", "retroreflection", "subsurface", "subsurfaceColor", "subsurfaceRadius", "subsurfaceRadiusScale", "subsurfaceAnisotropy", "heightScale", "detailNormalScale", "lightMapRange", "lightMapMaxLod", "lightMapBicubic", "mapTexture", "clearcoatMap", "clearcoatRoughnessMap", "clearcoatNormalMap", "sheenColorMap", "sheenRoughnessMap", "specularMap", "specularColorMap", "iridescenceMap", "iridescenceThicknessMap", "anisotropyMap", "diffuseTransmissionMap", "diffuseTransmissionColorMap", "subsurfaceMap", "subsurfaceColorMap", "alphaMap", "heightMap", "detailColorMap", "detailNormalMap", "lightMap", "lightMapDirection", "shadowMask", "transmissionMap", "thicknessMap", "retroreflectionMap", "transmissionScatterMap", "transmissionScatterColorMap", "doubleSided", "singlePass", "shadowFaces", "clipPlanes", "clipMode", "clipShadows", "clipCap", "overlay", "toneMapped", "fog", "blend", "blendEquation", "depthTest", "depthBias", "depthBiasSlope", "colorWrite", "stencil", "renderOrder", "shells", "contourWidth", "contourUnit", "contourColor", "wireframeWidth", "wireframeColor", "wireframeOnly", "tags", "flatShading", "dither", "reactive", "normalSpace", "bumpScale", "displacementScale", "displacementBias", "bumpMap", "displacementMap", "toonBands", "toonSoftness", "toonRampMap", "hairShift", "matcapTexture", "rangeStart", "rangeEnd", "environmentMapping", "environmentBlend", "environmentStrength"};

    Material3D::Options options{};
    std::optional<MaterialPresets3D::Preset> preset{};
    std::optional<std::string> shader{};
    std::vector<TextureFile> textures{};
    std::vector<TextureFile> shaderTextures{};
    std::vector<std::string> mapImages{};
    std::vector<Value> values{};

    // Throws `std::invalid_argument` with the sentence that names the file and the key of a mistake.
    [[nodiscard]] static MaterialFile3D read(std::span<const std::uint8_t> bytes, std::string_view path);

    // The textures, the images of the map texture and the shader that the file names, which load before the material is made.
    [[nodiscard]] std::vector<assets::Manager::Dependency> getDependencies() const;

    // Makes the material with the files it names, which `assets` finds loaded, and throws `std::invalid_argument` with the sentence that names the file for options or values that no material takes.
    [[nodiscard]] Material3D create(assets::Manager& assets, graphics::Device& device, const Shaders3D& shaders, std::string_view path) const;

  private:
    using TextureMember = graphics::Texture Material3D::Options::*;

    // The textures of the options, and whether each holds values instead of colors, which loads it in the color space `linear` unless the file names another.
    struct TextureOption {
        std::string_view key;
        TextureMember member;
        bool data;
    };

    static constexpr std::array<TextureOption, 6> kTextures{{{"baseColorTexture", &Material3D::Options::baseColorTexture, false}, {"metallicRoughnessTexture", &Material3D::Options::metallicRoughnessTexture, true}, {"normalTexture", &Material3D::Options::normalTexture, true}, {"occlusionTexture", &Material3D::Options::occlusionTexture, true}, {"emissiveTexture", &Material3D::Options::emissiveTexture, false}, {"matcapTexture", &Material3D::Options::matcapTexture, false}}};

    static constexpr std::array<std::string_view, 4> kTransformKeys{"texCoord", "offset", "rotation", "scale"};
    static constexpr std::array<std::string_view, 7> kMapKeys{"layer", "texCoord", "offset", "rotation", "scale", "wrapU", "wrapV"};
    static constexpr std::array<std::string_view, 6> kBlendKeys{"colorOperation", "sourceColor", "destinationColor", "alphaOperation", "sourceAlpha", "destinationAlpha"};
    static constexpr std::array<std::string_view, 4> kWriteKeys{"red", "green", "blue", "alpha"};
    static constexpr std::array<std::string_view, 2> kPlaneKeys{"normal", "distance"};
    static constexpr std::array<std::string_view, 8> kStencilKeys{"compare", "fail", "depthFail", "pass", "reference", "readMask", "writeMask", "backFaces"};
    static constexpr std::array<std::string_view, 4> kStencilFaceKeys{"compare", "fail", "depthFail", "pass"};

    [[nodiscard]] static std::string describeFailure(std::string_view path, const std::invalid_argument& error);
    void readPreset(const core::JsonReader& file, std::string_view path);
    void readOptions(const core::JsonReader& file);
    void readFiles(const core::JsonReader& file);
    void readShaderValues(const core::JsonReader& file);
    [[nodiscard]] static TextureFile readTexture(const core::JsonReader& reader, std::string target, bool data);
    static void readTransform(const core::JsonReader& file, std::string_view key, Material3D::TextureTransform& transform);
    static void readTransformFields(const core::JsonReader& reader, Material3D::TextureTransform& transform);
    static void readMap(const core::JsonReader& file, std::string_view key, Material3D::Map& map);
    [[nodiscard]] static Material3D::BlendEquation readBlendEquation(const core::JsonReader& reader);
    [[nodiscard]] static Material3D::ColorWrite readColorWrite(const core::JsonReader& reader);
    [[nodiscard]] static Material3D::Stencil readStencil(const core::JsonReader& reader);
    [[nodiscard]] static gpu::Device::StencilFace readStencilFace(const core::JsonReader& reader);
    [[nodiscard]] static std::vector<std::string> readTags(const core::JsonReader& reader);
    [[nodiscard]] static std::vector<math::Plane3D> readPlanes(const core::JsonReader& reader);
};

} // namespace haylen::graphics3d
