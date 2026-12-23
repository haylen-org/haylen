#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Material3D> {
    static constexpr const char* kName = "haylen.Material3D";
    using Storage = haylen::graphics3d::Material3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Material3D` class of `haylen.graphics3d`, whose properties are its options, and every handle of one material sees what another one sets.
class Material3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a material with `newMaterial([options])`, whose options are the properties of a material, the `preset` of a ready material that they start from and the `values` of its surface shader by name.
    static int create(lua_State* L);

    // Pushes a material as the `Material3D` that every handle of it shares, such as the asset of a `.material3d` file.
    static void push(lua_State* L, const haylen::graphics3d::Material3D& material);

    // Makes the map texture of a material with `newMapTexture(images)` from a list of images, one for each layer in order.
    static int createMapTexture(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 147> kFields{"preset", "values", "shader", "softDistance", "model", "baseColor", "baseColorTexture", "metallic", "roughness", "metallicRoughnessTexture", "normalTexture", "normalScale", "occlusionTexture", "occlusionStrength", "emissiveColor", "emissiveTexture", "emissiveStrength", "baseColorTransform", "metallicRoughnessTransform", "normalTransform", "occlusionTransform", "emissiveTransform", "projection", "projectionScale", "projectionSharpness", "stochasticTiling", "imageLayout", "alphaMode", "alphaCutoff", "depthWrite", "fadeStart", "fadeEnd", "transmission", "ior", "refraction", "thickness", "attenuationColor", "attenuationDistance", "dispersion", "caustics", "specular", "specularColor", "clearcoat", "clearcoatRoughness", "clearcoatNormalScale", "sheenColor", "sheenRoughness", "iridescence", "iridescenceIor", "iridescenceThicknessMinimum", "iridescenceThicknessMaximum", "anisotropy", "anisotropyRotation", "diffuseTransmission", "diffuseTransmissionColor", "transmissionScatter", "transmissionScatterColor", "transmissionScatterAnisotropy", "flakes", "flakeDensity", "flakeTilt", "flakeRoughness", "flakeColor", "retroreflection", "subsurface", "subsurfaceColor", "subsurfaceRadius", "subsurfaceRadiusScale", "subsurfaceAnisotropy", "heightScale", "detailNormalScale", "lightMapRange", "lightMapMaxLod", "lightMapBicubic", "mapTexture", "clearcoatMap", "clearcoatRoughnessMap", "clearcoatNormalMap", "sheenColorMap", "sheenRoughnessMap", "specularMap", "specularColorMap", "iridescenceMap", "iridescenceThicknessMap", "anisotropyMap", "diffuseTransmissionMap", "diffuseTransmissionColorMap", "subsurfaceMap", "subsurfaceColorMap", "alphaMap", "heightMap", "detailColorMap", "detailNormalMap", "lightMap", "lightMapDirection", "shadowMask", "transmissionMap", "thicknessMap", "retroreflectionMap", "transmissionScatterMap", "transmissionScatterColorMap", "reflectionEnvironment", "doubleSided", "singlePass", "shadowFaces", "clipPlanes", "clipMode", "clipShadows", "clipCap", "overlay", "toneMapped", "fog", "blend", "blendEquation", "depthTest", "depthBias", "depthBiasSlope", "colorWrite", "stencil", "renderOrder", "shells", "contourWidth", "contourUnit", "contourColor", "wireframeWidth", "wireframeColor", "wireframeOnly", "tags", "flatShading", "dither", "reactive", "normalSpace", "bumpScale", "displacementScale", "displacementBias", "bumpMap", "displacementMap", "toonBands", "toonSoftness", "toonRampMap", "hairShift", "matcapTexture", "rangeStart", "rangeEnd", "environmentMapping", "environmentBlend", "environmentStrength"};

    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);
    // The texture properties, which read `nil` for a material without the texture and take it away when set to `nil`.
    template <auto Field> static int getTexture(lua_State* L);

    // Sets a uniform or texture of the surface shader with `material:set(name, value)`: a number, a `Vec2`, a `Vec3`, a `Color` or color string, a `Mat4`, a `Texture` or `nil` for a texture, or a list of numbers, and reads it with `material:get(name)`.
    static int set(lua_State* L);
    static void setValue(lua_State* L, int index, haylen::graphics3d::Material3D& material, std::string_view name);
    static void checkPreset(lua_State* L, haylen::graphics3d::MaterialPresets3D::Preset preset, const lua::Options& fields);
    static void readValues(lua_State* L, int index, haylen::graphics3d::Material3D& material);
    static int get(lua_State* L);
    static int getShader(lua_State* L);
    static int setShader(lua_State* L);
    template <auto Field> static int setTexture(lua_State* L);
};

} // namespace haylen::lua::graphics3d
