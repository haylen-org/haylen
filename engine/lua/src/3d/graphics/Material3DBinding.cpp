#include "3d/graphics/Material3DBinding.hpp"

#include <lua.hpp>

#include <string_view>
#include <type_traits>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Material3D;

int Material3DBinding::create(lua_State* L) {
    Material3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "shader", options.shader);
        lua::Table::readField(L, 1, "softDistance", options.softDistance);
        lua::Table::readField(L, 1, "model", options.model);
        lua::Table::readField(L, 1, "baseColor", options.baseColor);
        lua::Table::readField(L, 1, "baseColorTexture", options.baseColorTexture);
        lua::Table::readField(L, 1, "metallic", options.metallic);
        lua::Table::readField(L, 1, "roughness", options.roughness);
        lua::Table::readField(L, 1, "metallicRoughnessTexture", options.metallicRoughnessTexture);
        lua::Table::readField(L, 1, "normalTexture", options.normalTexture);
        lua::Table::readField(L, 1, "normalScale", options.normalScale);
        lua::Table::readField(L, 1, "occlusionTexture", options.occlusionTexture);
        lua::Table::readField(L, 1, "occlusionStrength", options.occlusionStrength);
        lua::Table::readField(L, 1, "emissiveColor", options.emissiveColor);
        lua::Table::readField(L, 1, "emissiveTexture", options.emissiveTexture);
        lua::Table::readField(L, 1, "emissiveStrength", options.emissiveStrength);
        lua::Table::readField(L, 1, "alphaMode", options.alphaMode);
        lua::Table::readField(L, 1, "alphaCutoff", options.alphaCutoff);
        lua::Table::readField(L, 1, "depthWrite", options.depthWrite);
        lua::Table::readField(L, 1, "transmission", options.transmission);
        lua::Table::readField(L, 1, "ior", options.ior);
        lua::Table::readField(L, 1, "refraction", options.refraction);
        lua::Table::readField(L, 1, "thickness", options.thickness);
        lua::Table::readField(L, 1, "attenuationColor", options.attenuationColor);
        lua::Table::readField(L, 1, "attenuationDistance", options.attenuationDistance);
        lua::Table::readField(L, 1, "doubleSided", options.doubleSided);
        lua::Table::readField(L, 1, "overlay", options.overlay);
    }

    lua::Userdata::emplace<Material3D>(L, Material3D::create(options));
    return 1;
}

template <auto Field> int Material3DBinding::getOption(lua_State* L) {
    const Material3D::Options& options = lua::Userdata::check<Material3D>(L, 1).getOptions();
    lua::Stack::push(L, options.*Field);
    return 1;
}

// The other options keep their values, and the new one takes the check of the options.
template <auto Field> int Material3DBinding::setOption(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    Material3D::Options options = material.getOptions();
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    material.setOptions(options);
    return 0;
}

template <auto Field> int Material3DBinding::getTexture(lua_State* L) {
    const graphics::Texture& texture = lua::Userdata::check<Material3D>(L, 1).getOptions().*Field;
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
    Material3D::Options options = material.getOptions();
    options.*Field = lua_isnil(L, 3) ? graphics::Texture() : lua::Stack::read<graphics::Texture>(L, 3);
    material.setOptions(options);
    return 0;
}

int Material3DBinding::set(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const graphics::Shader& shader = material.getOptions().shader;
    if (shader.isValid() && shader.findTexture(name) != nullptr) {
        material.setTexture(name, lua_isnil(L, 3) ? graphics::Texture{} : lua::Stack::read<graphics::Texture>(L, 3));
        return 0;
    }

    if (lua_type(L, 3) == LUA_TNUMBER) {
        material.set(name, lua::Stack::read<float>(L, 3));
    } else if (const haylen::math::Mat4* matrix = lua::Userdata::test<haylen::math::Mat4>(L, 3)) {
        material.set(name, *matrix);
    } else if (lua::Userdata::test<haylen::math::Vec3>(L, 3) != nullptr) {
        material.set(name, lua::Stack::read<haylen::math::Vec3>(L, 3));
    } else if (lua::Userdata::test<haylen::math::Vec2>(L, 3) != nullptr) {
        material.set(name, lua::Stack::read<haylen::math::Vec2>(L, 3));
    } else if (lua_type(L, 3) == LUA_TTABLE) {
        lua::Stack::readInto(L, 3, valueScratch);
        material.set(name, valueScratch);
    } else {
        material.set(name, lua::Stack::read<haylen::math::Color>(L, 3));
    }

    return 0;
}

// Returns a texture, or a number, `Vec2`, `Vec3` or `Color` for single `float`, `int`, `vec2`, `vec3` and `vec4` uniforms, and a list of numbers for the others.
int Material3DBinding::get(lua_State* L) {
    using Type = graphics::Shader::UniformType;
    const Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const graphics::Shader& shader = material.getOptions().shader;
    if (shader.isValid() && shader.findTexture(name) != nullptr) {
        const graphics::Texture texture = material.getTexture(name);
        if (!texture.isValid()) {
            lua_pushnil(L);
            return 1;
        }

        lua::Stack::push(L, texture);
        return 1;
    }

    const std::vector<float> values = material.get(name);
    const graphics::Shader::Uniform& uniform = *shader.findUniform(name);
    if (uniform.count > 1) {
        lua::Stack::push(L, values);
        return 1;
    }

    switch (uniform.type) {
    case Type::Float:
        lua::Stack::push(L, values[0]);
        return 1;
    case Type::Int:
        lua::Stack::push(L, static_cast<lua_Integer>(values[0]));
        return 1;
    case Type::Vec2:
        lua::Stack::push(L, haylen::math::Vec2{values[0], values[1]});
        return 1;
    case Type::Vec3:
        lua::Stack::push(L, haylen::math::Vec3{values[0], values[1], values[2]});
        return 1;
    case Type::Vec4:
        lua::Stack::push(L, haylen::math::Color{values[0], values[1], values[2], values[3]});
        return 1;
    case Type::IVec2:
    case Type::IVec3:
    case Type::IVec4:
    case Type::Mat4:
        break;
    }

    lua::Stack::push(L, values);
    return 1;
}

int Material3DBinding::getShader(lua_State* L) {
    const graphics::Shader& shader = lua::Userdata::check<Material3D>(L, 1).getOptions().shader;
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
    options.shader = lua_isnil(L, 3) ? graphics::Shader() : lua::Stack::read<graphics::Shader>(L, 3);
    material.setOptions(options);
    return 0;
}

void Material3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Material3D>(L).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).property("shader", &lua::Binding::native<&getShader>, &lua::Binding::native<&setShader>).property("softDistance", &lua::Binding::native<&getOption<&Material3D::Options::softDistance>>, &lua::Binding::native<&setOption<&Material3D::Options::softDistance>>).property("model", &lua::Binding::native<&getOption<&Material3D::Options::model>>, &lua::Binding::native<&setOption<&Material3D::Options::model>>).property("metallic", &lua::Binding::native<&getOption<&Material3D::Options::metallic>>, &lua::Binding::native<&setOption<&Material3D::Options::metallic>>).property("roughness", &lua::Binding::native<&getOption<&Material3D::Options::roughness>>, &lua::Binding::native<&setOption<&Material3D::Options::roughness>>).property("baseColor", &lua::Binding::native<&getOption<&Material3D::Options::baseColor>>, &lua::Binding::native<&setOption<&Material3D::Options::baseColor>>).property("baseColorTexture", &lua::Binding::native<&getTexture<&Material3D::Options::baseColorTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::baseColorTexture>>).property("metallicRoughnessTexture", &lua::Binding::native<&getTexture<&Material3D::Options::metallicRoughnessTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::metallicRoughnessTexture>>).property("normalTexture", &lua::Binding::native<&getTexture<&Material3D::Options::normalTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::normalTexture>>).property("normalScale", &lua::Binding::native<&getOption<&Material3D::Options::normalScale>>, &lua::Binding::native<&setOption<&Material3D::Options::normalScale>>).property("occlusionTexture", &lua::Binding::native<&getTexture<&Material3D::Options::occlusionTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::occlusionTexture>>).property("occlusionStrength", &lua::Binding::native<&getOption<&Material3D::Options::occlusionStrength>>, &lua::Binding::native<&setOption<&Material3D::Options::occlusionStrength>>).property("emissiveColor", &lua::Binding::native<&getOption<&Material3D::Options::emissiveColor>>, &lua::Binding::native<&setOption<&Material3D::Options::emissiveColor>>).property("emissiveTexture", &lua::Binding::native<&getTexture<&Material3D::Options::emissiveTexture>>, &lua::Binding::native<&setTexture<&Material3D::Options::emissiveTexture>>).property("emissiveStrength", &lua::Binding::native<&getOption<&Material3D::Options::emissiveStrength>>, &lua::Binding::native<&setOption<&Material3D::Options::emissiveStrength>>).property("alphaMode", &lua::Binding::native<&getOption<&Material3D::Options::alphaMode>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaMode>>).property("alphaCutoff", &lua::Binding::native<&getOption<&Material3D::Options::alphaCutoff>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaCutoff>>).property("depthWrite", &lua::Binding::native<&getOption<&Material3D::Options::depthWrite>>, &lua::Binding::native<&setOption<&Material3D::Options::depthWrite>>).property("transmission", &lua::Binding::native<&getOption<&Material3D::Options::transmission>>, &lua::Binding::native<&setOption<&Material3D::Options::transmission>>).property("ior", &lua::Binding::native<&getOption<&Material3D::Options::ior>>, &lua::Binding::native<&setOption<&Material3D::Options::ior>>).property("refraction", &lua::Binding::native<&getOption<&Material3D::Options::refraction>>, &lua::Binding::native<&setOption<&Material3D::Options::refraction>>).property("thickness", &lua::Binding::native<&getOption<&Material3D::Options::thickness>>, &lua::Binding::native<&setOption<&Material3D::Options::thickness>>).property("attenuationColor", &lua::Binding::native<&getOption<&Material3D::Options::attenuationColor>>, &lua::Binding::native<&setOption<&Material3D::Options::attenuationColor>>).property("attenuationDistance", &lua::Binding::native<&getOption<&Material3D::Options::attenuationDistance>>, &lua::Binding::native<&setOption<&Material3D::Options::attenuationDistance>>).property("doubleSided", &lua::Binding::native<&getOption<&Material3D::Options::doubleSided>>, &lua::Binding::native<&setOption<&Material3D::Options::doubleSided>>).property("overlay", &lua::Binding::native<&getOption<&Material3D::Options::overlay>>, &lua::Binding::native<&setOption<&Material3D::Options::overlay>>).meta("__eq", &lua::Userdata::equal<Material3D>).install();
}

} // namespace haylen::lua::graphics3d
