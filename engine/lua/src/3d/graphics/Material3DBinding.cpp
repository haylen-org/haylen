#include "3d/graphics/Material3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/BlendEquationConverter.hpp"
#include "3d/graphics/ClipCapConverter.hpp"
#include "3d/graphics/ColorWriteConverter.hpp"
#include "3d/graphics/MapConverter.hpp"
#include "3d/graphics/StencilConverter.hpp"
#include "3d/graphics/TextureTransformConverter.hpp"
#include "3d/lighting/Environment3DBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "graphics/ShaderValueBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::MaterialPresets3D;

int Material3DBinding::create(lua_State* L) {
    Material3D::Options options;
    std::optional<MaterialPresets3D::Preset> preset;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("preset", preset);
        if (preset) {
            options = MaterialPresets3D::getOptions(*preset);
            checkPreset(L, *preset, fields);
        }

        fields.read("shader", options.shader);
        if (preset && options.shader.isValid()) {
            throw std::invalid_argument("A material takes a \"preset\" or a \"shader\", not both, since a preset brings the surface shader that it needs.");
        }

        fields.read("softDistance", options.softDistance);
        fields.read("model", options.model);
        fields.read("baseColor", options.baseColor);
        fields.read("baseColorTexture", options.baseColorTexture);
        fields.read("metallic", options.metallic);
        fields.read("roughness", options.roughness);
        fields.read("metallicRoughnessTexture", options.metallicRoughnessTexture);
        fields.read("normalTexture", options.normalTexture);
        fields.read("normalScale", options.normalScale);
        fields.read("occlusionTexture", options.occlusionTexture);
        fields.read("occlusionStrength", options.occlusionStrength);
        fields.read("emissiveColor", options.emissiveColor);
        fields.read("emissiveTexture", options.emissiveTexture);
        fields.read("emissiveStrength", options.emissiveStrength);
        fields.read("baseColorTransform", options.baseColorTransform);
        fields.read("metallicRoughnessTransform", options.metallicRoughnessTransform);
        fields.read("normalTransform", options.normalTransform);
        fields.read("occlusionTransform", options.occlusionTransform);
        fields.read("emissiveTransform", options.emissiveTransform);
        fields.read("projection", options.projection);
        fields.read("projectionScale", options.projectionScale);
        fields.read("projectionSharpness", options.projectionSharpness);
        fields.read("stochasticTiling", options.stochasticTiling);
        fields.read("imageLayout", options.imageLayout);
        fields.read("toonBands", options.toonBands);
        fields.read("toonSoftness", options.toonSoftness);
        fields.read("hairShift", options.hairShift);
        fields.read("matcapTexture", options.matcapTexture);
        fields.read("rangeStart", options.rangeStart);
        fields.read("rangeEnd", options.rangeEnd);
        fields.read("environmentMapping", options.environmentMapping);
        fields.read("environmentBlend", options.environmentBlend);
        fields.read("environmentStrength", options.environmentStrength);
        fields.read("alphaMode", options.alphaMode);
        fields.read("alphaCutoff", options.alphaCutoff);
        fields.read("depthWrite", options.depthWrite);
        fields.read("fadeStart", options.fadeStart);
        fields.read("fadeEnd", options.fadeEnd);
        fields.read("transmission", options.transmission);
        fields.read("ior", options.ior);
        fields.read("refraction", options.refraction);
        fields.read("thickness", options.thickness);
        fields.read("attenuationColor", options.attenuationColor);
        fields.read("attenuationDistance", options.attenuationDistance);
        fields.read("dispersion", options.dispersion);
        fields.read("caustics", options.caustics);
        fields.read("specular", options.specular);
        fields.read("specularColor", options.specularColor);
        fields.read("clearcoat", options.clearcoat);
        fields.read("clearcoatRoughness", options.clearcoatRoughness);
        fields.read("clearcoatNormalScale", options.clearcoatNormalScale);
        fields.read("sheenColor", options.sheenColor);
        fields.read("sheenRoughness", options.sheenRoughness);
        fields.read("iridescence", options.iridescence);
        fields.read("iridescenceIor", options.iridescenceIor);
        fields.read("iridescenceThicknessMinimum", options.iridescenceThicknessMinimum);
        fields.read("iridescenceThicknessMaximum", options.iridescenceThicknessMaximum);
        fields.read("anisotropy", options.anisotropy);
        fields.read("anisotropyRotation", options.anisotropyRotation);
        fields.read("diffuseTransmission", options.diffuseTransmission);
        fields.read("diffuseTransmissionColor", options.diffuseTransmissionColor);
        fields.read("transmissionScatter", options.transmissionScatter);
        fields.read("transmissionScatterColor", options.transmissionScatterColor);
        fields.read("transmissionScatterAnisotropy", options.transmissionScatterAnisotropy);
        fields.read("flakes", options.flakes);
        fields.read("flakeDensity", options.flakeDensity);
        fields.read("flakeTilt", options.flakeTilt);
        fields.read("flakeRoughness", options.flakeRoughness);
        fields.read("flakeColor", options.flakeColor);
        fields.read("retroreflection", options.retroreflection);
        fields.read("subsurface", options.subsurface);
        fields.read("subsurfaceColor", options.subsurfaceColor);
        fields.read("subsurfaceRadius", options.subsurfaceRadius);
        fields.read("subsurfaceRadiusScale", options.subsurfaceRadiusScale);
        fields.read("subsurfaceAnisotropy", options.subsurfaceAnisotropy);
        fields.read("heightScale", options.heightScale);
        fields.read("detailNormalScale", options.detailNormalScale);
        fields.read("normalSpace", options.normalSpace);
        fields.read("bumpScale", options.bumpScale);
        fields.read("displacementScale", options.displacementScale);
        fields.read("displacementBias", options.displacementBias);
        fields.read("lightMapRange", options.lightMapRange);
        fields.read("lightMapMaxLod", options.lightMapMaxLod);
        fields.read("lightMapBicubic", options.lightMapBicubic);
        fields.read("mapTexture", options.mapTexture);
        fields.read("clearcoatMap", options.clearcoatMap);
        fields.read("clearcoatRoughnessMap", options.clearcoatRoughnessMap);
        fields.read("clearcoatNormalMap", options.clearcoatNormalMap);
        fields.read("sheenColorMap", options.sheenColorMap);
        fields.read("sheenRoughnessMap", options.sheenRoughnessMap);
        fields.read("specularMap", options.specularMap);
        fields.read("specularColorMap", options.specularColorMap);
        fields.read("iridescenceMap", options.iridescenceMap);
        fields.read("iridescenceThicknessMap", options.iridescenceThicknessMap);
        fields.read("anisotropyMap", options.anisotropyMap);
        fields.read("diffuseTransmissionMap", options.diffuseTransmissionMap);
        fields.read("diffuseTransmissionColorMap", options.diffuseTransmissionColorMap);
        fields.read("subsurfaceMap", options.subsurfaceMap);
        fields.read("subsurfaceColorMap", options.subsurfaceColorMap);
        fields.read("alphaMap", options.alphaMap);
        fields.read("heightMap", options.heightMap);
        fields.read("detailColorMap", options.detailColorMap);
        fields.read("detailNormalMap", options.detailNormalMap);
        fields.read("bumpMap", options.bumpMap);
        fields.read("displacementMap", options.displacementMap);
        fields.read("toonRampMap", options.toonRampMap);
        fields.read("lightMap", options.lightMap);
        fields.read("lightMapDirection", options.lightMapDirection);
        fields.read("shadowMask", options.shadowMask);
        fields.read("transmissionMap", options.transmissionMap);
        fields.read("thicknessMap", options.thicknessMap);
        fields.read("retroreflectionMap", options.retroreflectionMap);
        fields.read("transmissionScatterMap", options.transmissionScatterMap);
        fields.read("transmissionScatterColorMap", options.transmissionScatterColorMap);
        fields.read("reflectionEnvironment", options.reflectionEnvironment);
        fields.read("doubleSided", options.doubleSided);
        fields.read("singlePass", options.singlePass);
        fields.read("shadowFaces", options.shadowFaces);
        fields.read("clipPlanes", options.clipPlanes);
        fields.read("clipMode", options.clipMode);
        fields.read("clipShadows", options.clipShadows);
        fields.read("clipCap", options.clipCap);
        fields.read("overlay", options.overlay);
        fields.read("toneMapped", options.toneMapped);
        fields.read("fog", options.fog);
        fields.read("blend", options.blend);
        fields.read("blendEquation", options.blendEquation);
        fields.read("depthTest", options.depthTest);
        fields.read("depthBias", options.depthBias);
        fields.read("depthBiasSlope", options.depthBiasSlope);
        fields.read("colorWrite", options.colorWrite);
        fields.read("stencil", options.stencil);
        fields.read("renderOrder", options.renderOrder);
        fields.read("shells", options.shells);
        fields.read("contourWidth", options.contourWidth);
        fields.read("contourUnit", options.contourUnit);
        fields.read("contourColor", options.contourColor);
        fields.read("wireframeWidth", options.wireframeWidth);
        fields.read("wireframeColor", options.wireframeColor);
        fields.read("wireframeOnly", options.wireframeOnly);
        fields.read("tags", options.tags);
        fields.read("flatShading", options.flatShading);
        fields.read("dither", options.dither);
        fields.read("reactive", options.reactive);
    }

    if (const std::string_view surface = preset ? MaterialPresets3D::getSurface(*preset) : std::string_view(); !surface.empty()) {
        options.shader = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface(surface);
    }

    Material3D material = Material3D::create(options);
    if (preset) {
        MaterialPresets3D::writeValues(*preset, material);
    }

    if (lua_istable(L, 1)) {
        readValues(L, 1, material);
    }

    lua::Userdata::emplace<Material3D>(L, material);
    return 1;
}

void Material3DBinding::checkPreset(lua_State* L, MaterialPresets3D::Preset preset, const lua::Options& fields) {
    for (const MaterialPresets3D::UnreadOption& option : MaterialPresets3D::kUnreadOptions) {
        if (fields.push(option.name.data())) {
            lua_pop(L, 1);
            MaterialPresets3D::checkOption(preset, option.name);
        }
    }
}

// The values of the options go to the uniforms and textures of the shader of the material by their names, as `material:set` sends one.
void Material3DBinding::readValues(lua_State* L, int index, Material3D& material) {
    const lua::Options fields(L, index, {kFields});
    if (!fields.push("values")) {
        return;
    }

    lua::Table::requireType(L, "values", LUA_TTABLE);
    const int table = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("Option tables only accept string keys.");
        }

        setValue(L, lua_gettop(L), material, lua_tostring(L, -2));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

void Material3DBinding::setValue(lua_State* L, int index, Material3D& material, std::string_view name) {
    const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::read(L, index, material.getValuedShader(), name);
    if (value.texture) {
        material.setTexture(name, value.image);
    } else {
        material.set(name, value.numbers);
    }
}

void Material3DBinding::push(lua_State* L, const Material3D& material) {
    lua::Userdata::emplace<Material3D>(L, material);
}

// The images of the list become the layers in order, so the first image is the layer 1 of the maps.
int Material3DBinding::createMapTexture(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, 1));
    std::vector<const haylen::graphics::Image*> images;
    images.reserve(count);
    for (std::size_t index = 1; index <= count; ++index) {
        lua_rawgeti(L, 1, static_cast<lua_Integer>(index));
        const haylen::graphics::Image* image = lua::Userdata::test<haylen::graphics::Image>(L, -1);
        lua_pop(L, 1);
        if (image == nullptr) {
            throw std::runtime_error(std::format("Item {} of the images of a map texture is not an image. Make images with \"graphics.decodeImage\" or \"graphics.newImage\".", index));
        }

        images.push_back(image);
    }

    lua::Stack::push(L, haylen::graphics3d::MapTexture3D::create(lua::Runtime::getEngine(L).getGraphics(), images));
    return 1;
}

template <auto Field> int Material3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Material3D>(L, 1).getOption<Field>());
    return 1;
}

// The other options keep their values, and the new one takes the check of the options.
template <auto Field> int Material3DBinding::setOption(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    material.setOption<Field>(lua::Stack::read<Material3D::OptionValue<Field>>(L, 3));
    return 0;
}

template <auto Field> int Material3DBinding::getTexture(lua_State* L) {
    const haylen::graphics::Texture& texture = lua::Userdata::check<Material3D>(L, 1).getOption<Field>();
    if (!texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, texture);
    return 1;
}

// Setting `nil` takes the texture away, so the factor of the texture alone gives the surface its value, such as the base color and the vertex colors its color.
template <auto Field> int Material3DBinding::setTexture(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    material.setOption<Field>(lua_isnil(L, 3) ? haylen::graphics::Texture() : lua::Stack::read<haylen::graphics::Texture>(L, 3));
    return 0;
}

int Material3DBinding::set(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    setValue(L, 3, material, lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int Material3DBinding::get(lua_State* L) {
    const Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::graphics::Shader& shader = material.getValuedShader();
    const bool texture = shader.findTexture(name) != nullptr;
    const std::vector<float> numbers = texture ? std::vector<float>() : material.get(name);
    lua::graphics::ShaderValueBinding::push(L, shader, name, texture ? material.getTexture(name) : haylen::graphics::Texture{}, numbers);
    return 1;
}

int Material3DBinding::getShader(lua_State* L) {
    const haylen::graphics::Shader& shader = lua::Userdata::check<Material3D>(L, 1).getOptions().shader;
    if (!shader.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, shader);
    return 1;
}

// Setting `nil` draws the material with the standard surface again.
int Material3DBinding::setShader(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    Material3D::Options options = material.getOptions();
    options.shader = lua_isnil(L, 3) ? haylen::graphics::Shader() : lua::Stack::read<haylen::graphics::Shader>(L, 3);
    material.setOptions(options);
    return 0;
}

void Material3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Material3D>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).property("shader", &lua::Binding::native<&getShader>, &lua::Binding::native<&setShader>).property("softDistance", &lua::Binding::native<&getOption<&Material3D::Options::softDistance>>, &lua::Binding::native<&setOption<&Material3D::Options::softDistance>>).property("shells", &lua::Binding::native<&getOption<&Material3D::Options::shells>>, &lua::Binding::native<&setOption<&Material3D::Options::shells>>).property("contourWidth", &lua::Binding::native<&getOption<&Material3D::Options::contourWidth>>, &lua::Binding::native<&setOption<&Material3D::Options::contourWidth>>).property("contourUnit", &lua::Binding::native<&getOption<&Material3D::Options::contourUnit>>, &lua::Binding::native<&setOption<&Material3D::Options::contourUnit>>).property("contourColor", &lua::Binding::native<&getOption<&Material3D::Options::contourColor>>, &lua::Binding::native<&setOption<&Material3D::Options::contourColor>>).property("wireframeWidth", &lua::Binding::native<&getOption<&Material3D::Options::wireframeWidth>>, &lua::Binding::native<&setOption<&Material3D::Options::wireframeWidth>>).property("wireframeColor", &lua::Binding::native<&getOption<&Material3D::Options::wireframeColor>>, &lua::Binding::native<&setOption<&Material3D::Options::wireframeColor>>).property("wireframeOnly", &lua::Binding::native<&getOption<&Material3D::Options::wireframeOnly>>, &lua::Binding::native<&setOption<&Material3D::Options::wireframeOnly>>).property("model", &lua::Binding::native<&getOption<&Material3D::Options::model>>, &lua::Binding::native<&setOption<&Material3D::Options::model>>).property("metallic", &lua::Binding::native<&getOption<&Material3D::Options::metallic>>, &lua::Binding::native<&setOption<&Material3D::Options::metallic>>).property("roughness", &lua::Binding::native<&getOption<&Material3D::Options::roughness>>, &lua::Binding::native<&setOption<&Material3D::Options::roughness>>).property("baseColor", &lua::Binding::native<&getOption<&Material3D::Options::baseColor>>, &lua::Binding::native<&setOption<&Material3D::Options::baseColor>>).property("baseColorTexture", &lua::Binding::native<&getTexture<&Material3D::Options::baseColorTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::baseColorTexture>>).property("metallicRoughnessTexture", &lua::Binding::native<&getTexture<&Material3D::Options::metallicRoughnessTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::metallicRoughnessTexture>>).property("normalTexture", &lua::Binding::native<&getTexture<&Material3D::Options::normalTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::normalTexture>>).property("normalScale", &lua::Binding::native<&getOption<&Material3D::Options::normalScale>>, &lua::Binding::native<&setOption<&Material3D::Options::normalScale>>).property("occlusionTexture", &lua::Binding::native<&getTexture<&Material3D::Options::occlusionTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::occlusionTexture>>).property("occlusionStrength", &lua::Binding::native<&getOption<&Material3D::Options::occlusionStrength>>, &lua::Binding::native<&setOption<&Material3D::Options::occlusionStrength>>).property("emissiveColor", &lua::Binding::native<&getOption<&Material3D::Options::emissiveColor>>, &lua::Binding::native<&setOption<&Material3D::Options::emissiveColor>>).property("emissiveTexture", &lua::Binding::native<&getTexture<&Material3D::Options::emissiveTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::emissiveTexture>>).property("emissiveStrength", &lua::Binding::native<&getOption<&Material3D::Options::emissiveStrength>>, &lua::Binding::native<&setOption<&Material3D::Options::emissiveStrength>>).property("baseColorTransform", &lua::Binding::native<&getOption<&Material3D::Options::baseColorTransform>>, &lua::Binding::native<&setOption<&Material3D::Options::baseColorTransform>>).property("metallicRoughnessTransform", &lua::Binding::native<&getOption<&Material3D::Options::metallicRoughnessTransform>>, &lua::Binding::native<&setOption<&Material3D::Options::metallicRoughnessTransform>>).property("normalTransform", &lua::Binding::native<&getOption<&Material3D::Options::normalTransform>>, &lua::Binding::native<&setOption<&Material3D::Options::normalTransform>>).property("occlusionTransform", &lua::Binding::native<&getOption<&Material3D::Options::occlusionTransform>>, &lua::Binding::native<&setOption<&Material3D::Options::occlusionTransform>>).property("emissiveTransform", &lua::Binding::native<&getOption<&Material3D::Options::emissiveTransform>>, &lua::Binding::native<&setOption<&Material3D::Options::emissiveTransform>>).property("projection", &lua::Binding::native<&getOption<&Material3D::Options::projection>>, &lua::Binding::native<&setOption<&Material3D::Options::projection>>).property("projectionScale", &lua::Binding::native<&getOption<&Material3D::Options::projectionScale>>, &lua::Binding::native<&setOption<&Material3D::Options::projectionScale>>).property("projectionSharpness", &lua::Binding::native<&getOption<&Material3D::Options::projectionSharpness>>, &lua::Binding::native<&setOption<&Material3D::Options::projectionSharpness>>).property("stochasticTiling", &lua::Binding::native<&getOption<&Material3D::Options::stochasticTiling>>, &lua::Binding::native<&setOption<&Material3D::Options::stochasticTiling>>).property("imageLayout", &lua::Binding::native<&getOption<&Material3D::Options::imageLayout>>, &lua::Binding::native<&setOption<&Material3D::Options::imageLayout>>).property("alphaMode", &lua::Binding::native<&getOption<&Material3D::Options::alphaMode>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaMode>>).property("alphaCutoff", &lua::Binding::native<&getOption<&Material3D::Options::alphaCutoff>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaCutoff>>).property("depthWrite", &lua::Binding::native<&getOption<&Material3D::Options::depthWrite>>, &lua::Binding::native<&setOption<&Material3D::Options::depthWrite>>).property("fadeStart", &lua::Binding::native<&getOption<&Material3D::Options::fadeStart>>, &lua::Binding::native<&setOption<&Material3D::Options::fadeStart>>).property("fadeEnd", &lua::Binding::native<&getOption<&Material3D::Options::fadeEnd>>, &lua::Binding::native<&setOption<&Material3D::Options::fadeEnd>>).property("transmission", &lua::Binding::native<&getOption<&Material3D::Options::transmission>>, &lua::Binding::native<&setOption<&Material3D::Options::transmission>>).property("ior", &lua::Binding::native<&getOption<&Material3D::Options::ior>>, &lua::Binding::native<&setOption<&Material3D::Options::ior>>).property("refraction", &lua::Binding::native<&getOption<&Material3D::Options::refraction>>, &lua::Binding::native<&setOption<&Material3D::Options::refraction>>).property("thickness", &lua::Binding::native<&getOption<&Material3D::Options::thickness>>, &lua::Binding::native<&setOption<&Material3D::Options::thickness>>).property("attenuationColor", &lua::Binding::native<&getOption<&Material3D::Options::attenuationColor>>, &lua::Binding::native<&setOption<&Material3D::Options::attenuationColor>>).property("attenuationDistance", &lua::Binding::native<&getOption<&Material3D::Options::attenuationDistance>>, &lua::Binding::native<&setOption<&Material3D::Options::attenuationDistance>>).property("dispersion", &lua::Binding::native<&getOption<&Material3D::Options::dispersion>>, &lua::Binding::native<&setOption<&Material3D::Options::dispersion>>).property("caustics", &lua::Binding::native<&getOption<&Material3D::Options::caustics>>, &lua::Binding::native<&setOption<&Material3D::Options::caustics>>).property("specular", &lua::Binding::native<&getOption<&Material3D::Options::specular>>, &lua::Binding::native<&setOption<&Material3D::Options::specular>>).property("specularColor", &lua::Binding::native<&getOption<&Material3D::Options::specularColor>>, &lua::Binding::native<&setOption<&Material3D::Options::specularColor>>).property("clearcoat", &lua::Binding::native<&getOption<&Material3D::Options::clearcoat>>, &lua::Binding::native<&setOption<&Material3D::Options::clearcoat>>).property("clearcoatRoughness", &lua::Binding::native<&getOption<&Material3D::Options::clearcoatRoughness>>, &lua::Binding::native<&setOption<&Material3D::Options::clearcoatRoughness>>).property("clearcoatNormalScale", &lua::Binding::native<&getOption<&Material3D::Options::clearcoatNormalScale>>, &lua::Binding::native<&setOption<&Material3D::Options::clearcoatNormalScale>>).property("sheenColor", &lua::Binding::native<&getOption<&Material3D::Options::sheenColor>>, &lua::Binding::native<&setOption<&Material3D::Options::sheenColor>>).property("sheenRoughness", &lua::Binding::native<&getOption<&Material3D::Options::sheenRoughness>>, &lua::Binding::native<&setOption<&Material3D::Options::sheenRoughness>>).property("iridescence", &lua::Binding::native<&getOption<&Material3D::Options::iridescence>>, &lua::Binding::native<&setOption<&Material3D::Options::iridescence>>).property("iridescenceIor", &lua::Binding::native<&getOption<&Material3D::Options::iridescenceIor>>, &lua::Binding::native<&setOption<&Material3D::Options::iridescenceIor>>).property("iridescenceThicknessMinimum", &lua::Binding::native<&getOption<&Material3D::Options::iridescenceThicknessMinimum>>, &lua::Binding::native<&setOption<&Material3D::Options::iridescenceThicknessMinimum>>).property("iridescenceThicknessMaximum", &lua::Binding::native<&getOption<&Material3D::Options::iridescenceThicknessMaximum>>, &lua::Binding::native<&setOption<&Material3D::Options::iridescenceThicknessMaximum>>).property("anisotropy", &lua::Binding::native<&getOption<&Material3D::Options::anisotropy>>, &lua::Binding::native<&setOption<&Material3D::Options::anisotropy>>).property("anisotropyRotation", &lua::Binding::native<&getOption<&Material3D::Options::anisotropyRotation>>, &lua::Binding::native<&setOption<&Material3D::Options::anisotropyRotation>>).property("diffuseTransmission", &lua::Binding::native<&getOption<&Material3D::Options::diffuseTransmission>>, &lua::Binding::native<&setOption<&Material3D::Options::diffuseTransmission>>).property("diffuseTransmissionColor", &lua::Binding::native<&getOption<&Material3D::Options::diffuseTransmissionColor>>, &lua::Binding::native<&setOption<&Material3D::Options::diffuseTransmissionColor>>).property("transmissionScatter", &lua::Binding::native<&getOption<&Material3D::Options::transmissionScatter>>, &lua::Binding::native<&setOption<&Material3D::Options::transmissionScatter>>).property("transmissionScatterColor", &lua::Binding::native<&getOption<&Material3D::Options::transmissionScatterColor>>, &lua::Binding::native<&setOption<&Material3D::Options::transmissionScatterColor>>).property("transmissionScatterAnisotropy", &lua::Binding::native<&getOption<&Material3D::Options::transmissionScatterAnisotropy>>, &lua::Binding::native<&setOption<&Material3D::Options::transmissionScatterAnisotropy>>).property("flakes", &lua::Binding::native<&getOption<&Material3D::Options::flakes>>, &lua::Binding::native<&setOption<&Material3D::Options::flakes>>).property("flakeDensity", &lua::Binding::native<&getOption<&Material3D::Options::flakeDensity>>, &lua::Binding::native<&setOption<&Material3D::Options::flakeDensity>>).property("flakeTilt", &lua::Binding::native<&getOption<&Material3D::Options::flakeTilt>>, &lua::Binding::native<&setOption<&Material3D::Options::flakeTilt>>).property("flakeRoughness", &lua::Binding::native<&getOption<&Material3D::Options::flakeRoughness>>, &lua::Binding::native<&setOption<&Material3D::Options::flakeRoughness>>).property("flakeColor", &lua::Binding::native<&getOption<&Material3D::Options::flakeColor>>, &lua::Binding::native<&setOption<&Material3D::Options::flakeColor>>).property("retroreflection", &lua::Binding::native<&getOption<&Material3D::Options::retroreflection>>, &lua::Binding::native<&setOption<&Material3D::Options::retroreflection>>).property("subsurface", &lua::Binding::native<&getOption<&Material3D::Options::subsurface>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurface>>).property("subsurfaceColor", &lua::Binding::native<&getOption<&Material3D::Options::subsurfaceColor>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurfaceColor>>).property("subsurfaceRadius", &lua::Binding::native<&getOption<&Material3D::Options::subsurfaceRadius>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurfaceRadius>>).property("subsurfaceRadiusScale", &lua::Binding::native<&getOption<&Material3D::Options::subsurfaceRadiusScale>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurfaceRadiusScale>>).property("subsurfaceAnisotropy", &lua::Binding::native<&getOption<&Material3D::Options::subsurfaceAnisotropy>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurfaceAnisotropy>>).property("heightScale", &lua::Binding::native<&getOption<&Material3D::Options::heightScale>>, &lua::Binding::native<&setOption<&Material3D::Options::heightScale>>).property("detailNormalScale", &lua::Binding::native<&getOption<&Material3D::Options::detailNormalScale>>, &lua::Binding::native<&setOption<&Material3D::Options::detailNormalScale>>).property("normalSpace", &lua::Binding::native<&getOption<&Material3D::Options::normalSpace>>, &lua::Binding::native<&setOption<&Material3D::Options::normalSpace>>).property("bumpScale", &lua::Binding::native<&getOption<&Material3D::Options::bumpScale>>, &lua::Binding::native<&setOption<&Material3D::Options::bumpScale>>).property("displacementScale", &lua::Binding::native<&getOption<&Material3D::Options::displacementScale>>, &lua::Binding::native<&setOption<&Material3D::Options::displacementScale>>).property("displacementBias", &lua::Binding::native<&getOption<&Material3D::Options::displacementBias>>, &lua::Binding::native<&setOption<&Material3D::Options::displacementBias>>).property("lightMapRange", &lua::Binding::native<&getOption<&Material3D::Options::lightMapRange>>, &lua::Binding::native<&setOption<&Material3D::Options::lightMapRange>>).property("lightMapMaxLod", &lua::Binding::native<&getOption<&Material3D::Options::lightMapMaxLod>>, &lua::Binding::native<&setOption<&Material3D::Options::lightMapMaxLod>>).property("lightMapBicubic", &lua::Binding::native<&getOption<&Material3D::Options::lightMapBicubic>>, &lua::Binding::native<&setOption<&Material3D::Options::lightMapBicubic>>).property("clearcoatMap", &lua::Binding::native<&getOption<&Material3D::Options::clearcoatMap>>, &lua::Binding::native<&setOption<&Material3D::Options::clearcoatMap>>).property("clearcoatRoughnessMap", &lua::Binding::native<&getOption<&Material3D::Options::clearcoatRoughnessMap>>, &lua::Binding::native<&setOption<&Material3D::Options::clearcoatRoughnessMap>>).property("clearcoatNormalMap", &lua::Binding::native<&getOption<&Material3D::Options::clearcoatNormalMap>>, &lua::Binding::native<&setOption<&Material3D::Options::clearcoatNormalMap>>).property("sheenColorMap", &lua::Binding::native<&getOption<&Material3D::Options::sheenColorMap>>, &lua::Binding::native<&setOption<&Material3D::Options::sheenColorMap>>).property("sheenRoughnessMap", &lua::Binding::native<&getOption<&Material3D::Options::sheenRoughnessMap>>, &lua::Binding::native<&setOption<&Material3D::Options::sheenRoughnessMap>>).property("specularMap", &lua::Binding::native<&getOption<&Material3D::Options::specularMap>>, &lua::Binding::native<&setOption<&Material3D::Options::specularMap>>).property("specularColorMap", &lua::Binding::native<&getOption<&Material3D::Options::specularColorMap>>, &lua::Binding::native<&setOption<&Material3D::Options::specularColorMap>>).property("iridescenceMap", &lua::Binding::native<&getOption<&Material3D::Options::iridescenceMap>>, &lua::Binding::native<&setOption<&Material3D::Options::iridescenceMap>>).property("iridescenceThicknessMap", &lua::Binding::native<&getOption<&Material3D::Options::iridescenceThicknessMap>>, &lua::Binding::native<&setOption<&Material3D::Options::iridescenceThicknessMap>>).property("anisotropyMap", &lua::Binding::native<&getOption<&Material3D::Options::anisotropyMap>>, &lua::Binding::native<&setOption<&Material3D::Options::anisotropyMap>>).property("diffuseTransmissionMap", &lua::Binding::native<&getOption<&Material3D::Options::diffuseTransmissionMap>>, &lua::Binding::native<&setOption<&Material3D::Options::diffuseTransmissionMap>>).property("diffuseTransmissionColorMap", &lua::Binding::native<&getOption<&Material3D::Options::diffuseTransmissionColorMap>>, &lua::Binding::native<&setOption<&Material3D::Options::diffuseTransmissionColorMap>>).property("subsurfaceMap", &lua::Binding::native<&getOption<&Material3D::Options::subsurfaceMap>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurfaceMap>>).property("subsurfaceColorMap", &lua::Binding::native<&getOption<&Material3D::Options::subsurfaceColorMap>>, &lua::Binding::native<&setOption<&Material3D::Options::subsurfaceColorMap>>).property("alphaMap", &lua::Binding::native<&getOption<&Material3D::Options::alphaMap>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaMap>>).property("heightMap", &lua::Binding::native<&getOption<&Material3D::Options::heightMap>>, &lua::Binding::native<&setOption<&Material3D::Options::heightMap>>).property("detailColorMap", &lua::Binding::native<&getOption<&Material3D::Options::detailColorMap>>, &lua::Binding::native<&setOption<&Material3D::Options::detailColorMap>>).property("detailNormalMap", &lua::Binding::native<&getOption<&Material3D::Options::detailNormalMap>>, &lua::Binding::native<&setOption<&Material3D::Options::detailNormalMap>>).property("bumpMap", &lua::Binding::native<&getOption<&Material3D::Options::bumpMap>>, &lua::Binding::native<&setOption<&Material3D::Options::bumpMap>>).property("displacementMap", &lua::Binding::native<&getOption<&Material3D::Options::displacementMap>>, &lua::Binding::native<&setOption<&Material3D::Options::displacementMap>>).property("toonBands", &lua::Binding::native<&getOption<&Material3D::Options::toonBands>>, &lua::Binding::native<&setOption<&Material3D::Options::toonBands>>).property("toonSoftness", &lua::Binding::native<&getOption<&Material3D::Options::toonSoftness>>, &lua::Binding::native<&setOption<&Material3D::Options::toonSoftness>>).property("hairShift", &lua::Binding::native<&getOption<&Material3D::Options::hairShift>>, &lua::Binding::native<&setOption<&Material3D::Options::hairShift>>).property("matcapTexture", &lua::Binding::native<&getTexture<&Material3D::Options::matcapTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::matcapTexture>>).property("rangeStart", &lua::Binding::native<&getOption<&Material3D::Options::rangeStart>>, &lua::Binding::native<&setOption<&Material3D::Options::rangeStart>>).property("rangeEnd", &lua::Binding::native<&getOption<&Material3D::Options::rangeEnd>>, &lua::Binding::native<&setOption<&Material3D::Options::rangeEnd>>).property("environmentMapping", &lua::Binding::native<&getOption<&Material3D::Options::environmentMapping>>, &lua::Binding::native<&setOption<&Material3D::Options::environmentMapping>>).property("environmentBlend", &lua::Binding::native<&getOption<&Material3D::Options::environmentBlend>>, &lua::Binding::native<&setOption<&Material3D::Options::environmentBlend>>).property("environmentStrength", &lua::Binding::native<&getOption<&Material3D::Options::environmentStrength>>, &lua::Binding::native<&setOption<&Material3D::Options::environmentStrength>>).property("toonRampMap", &lua::Binding::native<&getOption<&Material3D::Options::toonRampMap>>, &lua::Binding::native<&setOption<&Material3D::Options::toonRampMap>>).property("lightMap", &lua::Binding::native<&getOption<&Material3D::Options::lightMap>>, &lua::Binding::native<&setOption<&Material3D::Options::lightMap>>).property("lightMapDirection", &lua::Binding::native<&getOption<&Material3D::Options::lightMapDirection>>, &lua::Binding::native<&setOption<&Material3D::Options::lightMapDirection>>).property("shadowMask", &lua::Binding::native<&getOption<&Material3D::Options::shadowMask>>, &lua::Binding::native<&setOption<&Material3D::Options::shadowMask>>).property("transmissionMap", &lua::Binding::native<&getOption<&Material3D::Options::transmissionMap>>, &lua::Binding::native<&setOption<&Material3D::Options::transmissionMap>>).property("thicknessMap", &lua::Binding::native<&getOption<&Material3D::Options::thicknessMap>>, &lua::Binding::native<&setOption<&Material3D::Options::thicknessMap>>).property("retroreflectionMap", &lua::Binding::native<&getOption<&Material3D::Options::retroreflectionMap>>, &lua::Binding::native<&setOption<&Material3D::Options::retroreflectionMap>>).property("transmissionScatterMap", &lua::Binding::native<&getOption<&Material3D::Options::transmissionScatterMap>>, &lua::Binding::native<&setOption<&Material3D::Options::transmissionScatterMap>>).property("transmissionScatterColorMap", &lua::Binding::native<&getOption<&Material3D::Options::transmissionScatterColorMap>>, &lua::Binding::native<&setOption<&Material3D::Options::transmissionScatterColorMap>>).property("reflectionEnvironment", &lua::Binding::native<&getOption<&Material3D::Options::reflectionEnvironment>>, &lua::Binding::native<&setOption<&Material3D::Options::reflectionEnvironment>>).property("mapTexture", &lua::Binding::native<&getTexture<&Material3D::Options::mapTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::mapTexture>>).property("doubleSided", &lua::Binding::native<&getOption<&Material3D::Options::doubleSided>>, &lua::Binding::native<&setOption<&Material3D::Options::doubleSided>>).property("singlePass", &lua::Binding::native<&getOption<&Material3D::Options::singlePass>>, &lua::Binding::native<&setOption<&Material3D::Options::singlePass>>).property("shadowFaces", &lua::Binding::native<&getOption<&Material3D::Options::shadowFaces>>, &lua::Binding::native<&setOption<&Material3D::Options::shadowFaces>>).property("clipPlanes", &lua::Binding::native<&getOption<&Material3D::Options::clipPlanes>>, &lua::Binding::native<&setOption<&Material3D::Options::clipPlanes>>).property("clipMode", &lua::Binding::native<&getOption<&Material3D::Options::clipMode>>, &lua::Binding::native<&setOption<&Material3D::Options::clipMode>>).property("clipShadows", &lua::Binding::native<&getOption<&Material3D::Options::clipShadows>>, &lua::Binding::native<&setOption<&Material3D::Options::clipShadows>>).property("clipCap", &lua::Binding::native<&getOption<&Material3D::Options::clipCap>>, &lua::Binding::native<&setOption<&Material3D::Options::clipCap>>).property("overlay", &lua::Binding::native<&getOption<&Material3D::Options::overlay>>, &lua::Binding::native<&setOption<&Material3D::Options::overlay>>).property("toneMapped", &lua::Binding::native<&getOption<&Material3D::Options::toneMapped>>, &lua::Binding::native<&setOption<&Material3D::Options::toneMapped>>).property("fog", &lua::Binding::native<&getOption<&Material3D::Options::fog>>, &lua::Binding::native<&setOption<&Material3D::Options::fog>>).property("blend", &lua::Binding::native<&getOption<&Material3D::Options::blend>>, &lua::Binding::native<&setOption<&Material3D::Options::blend>>).property("blendEquation", &lua::Binding::native<&getOption<&Material3D::Options::blendEquation>>, &lua::Binding::native<&setOption<&Material3D::Options::blendEquation>>).property("depthTest", &lua::Binding::native<&getOption<&Material3D::Options::depthTest>>, &lua::Binding::native<&setOption<&Material3D::Options::depthTest>>).property("depthBias", &lua::Binding::native<&getOption<&Material3D::Options::depthBias>>, &lua::Binding::native<&setOption<&Material3D::Options::depthBias>>).property("depthBiasSlope", &lua::Binding::native<&getOption<&Material3D::Options::depthBiasSlope>>, &lua::Binding::native<&setOption<&Material3D::Options::depthBiasSlope>>).property("colorWrite", &lua::Binding::native<&getOption<&Material3D::Options::colorWrite>>, &lua::Binding::native<&setOption<&Material3D::Options::colorWrite>>).property("stencil", &lua::Binding::native<&getOption<&Material3D::Options::stencil>>, &lua::Binding::native<&setOption<&Material3D::Options::stencil>>).property("renderOrder", &lua::Binding::native<&getOption<&Material3D::Options::renderOrder>>, &lua::Binding::native<&setOption<&Material3D::Options::renderOrder>>).property("tags", &lua::Binding::native<&getOption<&Material3D::Options::tags>>, &lua::Binding::native<&setOption<&Material3D::Options::tags>>).property("flatShading", &lua::Binding::native<&getOption<&Material3D::Options::flatShading>>, &lua::Binding::native<&setOption<&Material3D::Options::flatShading>>).property("dither", &lua::Binding::native<&getOption<&Material3D::Options::dither>>, &lua::Binding::native<&setOption<&Material3D::Options::dither>>).property("reactive", &lua::Binding::native<&getOption<&Material3D::Options::reactive>>, &lua::Binding::native<&setOption<&Material3D::Options::reactive>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Material3D>>).install();
    lua::RegisteredObjects::add<Material3D>(L);
}

} // namespace haylen::lua::graphics3d
