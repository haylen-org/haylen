#include "2d/lighting/LightBinding.hpp"

#include <vector>

#include "2d/lighting/OccluderBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::lighting2d {

haylen::lighting2d::Light LightBinding::read(lua_State* L, int index) {
    if (const haylen::lighting2d::Light* light = lua::Userdata::test<haylen::lighting2d::Light>(L, index)) {
        return *light;
    }

    haylen::lighting2d::Light light;
    if (lua_isnoneornil(L, index)) {
        return light;
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    const lua::Options fields(L, table, {kFields});
    fields.read("type", light.type);
    fields.read("position", light.position);
    fields.read("x", light.position.x);
    fields.read("y", light.position.y);
    fields.read("radius", light.radius);
    fields.read("color", light.color);
    fields.read("intensity", light.intensity);
    fields.read("rotation", light.rotation);
    fields.read("scaleX", light.scale.x);
    fields.read("scaleY", light.scale.y);
    fields.read("texture", light.texture);
    fields.read("innerConeAngle", light.innerConeAngle);
    fields.read("outerConeAngle", light.outerConeAngle);
    fields.read("height", light.height);
    fields.read("visible", light.visible);
    fields.read("blend", light.blend);
    fields.read("itemMask", light.itemMask);
    fields.read("layerMin", light.layerMin);
    fields.read("layerMax", light.layerMax);
    fields.read("castsShadows", light.castsShadows);
    fields.read("shadowFilter", light.shadowFilter);
    fields.read("shadowColor", light.shadowColor);
    fields.read("shadowSmoothness", light.shadowSmoothness);
    fields.read("shadowMask", light.shadowMask);
    return light;
}

int LightBinding::newLight(lua_State* L) {
    lua::Userdata::emplace<haylen::lighting2d::Light>(L, read(L, 1));
    return 1;
}

int LightBinding::illuminate(lua_State* L) {
    const haylen::math::Color ambient = lua::Stack::read<haylen::math::Color>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<haylen::lighting2d::Light> lights(static_cast<std::size_t>(lua_rawlen(L, 2)));
    for (std::size_t index = 0; index < lights.size(); ++index) {
        lua_rawgeti(L, 2, static_cast<lua_Integer>(index + 1));
        lights[index] = read(L, -1);
        lights[index].validate();
        lua_pop(L, 1);
    }

    std::uint8_t lightMask = 1;
    int layer = 0;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kIlluminateFields});
        fields.read("lightMask", lightMask);
        fields.read("layer", layer);
    }

    lua::Stack::push(L, haylen::lighting2d::Light::illuminate(ambient, lights, {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}, lightMask, layer));
    return 1;
}

int LightBinding::falloff(lua_State* L) {
    lua::Stack::push(L, haylen::lighting2d::Light::falloff(lua::Stack::read<float>(L, 1)));
    return 1;
}

int LightBinding::getTexture(lua_State* L) {
    const haylen::lighting2d::Light& light = lua::Userdata::check<haylen::lighting2d::Light>(L, 1);
    if (!light.texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, light.texture);
    return 1;
}

int LightBinding::setTexture(lua_State* L) {
    lua::Userdata::check<haylen::lighting2d::Light>(L, 1).texture = lua_isnil(L, 3) ? haylen::graphics::Texture{} : lua::Stack::read<haylen::graphics::Texture>(L, 3);
    return 0;
}

int LightBinding::affects(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::lighting2d::Light>(L, 1).affects(lua::Stack::read<std::uint8_t>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

// The queries check the light first, as drawing it does, so a light that could never draw answers no number.
int LightBinding::strengthAt(lua_State* L) {
    const haylen::lighting2d::Light& light = lua::Userdata::check<haylen::lighting2d::Light>(L, 1);
    light.validate();
    lua::Stack::push(L, light.getStrengthAt({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}));
    return 1;
}

// Returns the light map value after the light draws over a color with `light:apply(color, x, y)`.
int LightBinding::apply(lua_State* L) {
    const haylen::lighting2d::Light& light = lua::Userdata::check<haylen::lighting2d::Light>(L, 1);
    light.validate();
    lua::Stack::push(L, light.apply(lua::Stack::read<haylen::math::Color>(L, 2), {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}));
    return 1;
}

// Tells whether occluders shadow a point with `light:shadowedAt(x, y, occluders)`, where `occluders` is a list of `Occluder` objects or tables.
int LightBinding::shadowedAt(lua_State* L) {
    const haylen::lighting2d::Light& light = lua::Userdata::check<haylen::lighting2d::Light>(L, 1);
    light.validate();
    luaL_checktype(L, 4, LUA_TTABLE);
    std::vector<haylen::lighting2d::Occluder> occluders(static_cast<std::size_t>(lua_rawlen(L, 4)));
    for (std::size_t index = 0; index < occluders.size(); ++index) {
        lua_rawgeti(L, 4, static_cast<lua_Integer>(index + 1));
        OccluderBinding::read(L, -1, occluders[index]);
        lua_pop(L, 1);
    }

    lua::Stack::push(L, light.isShadowedAt({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}, occluders));
    return 1;
}

void LightBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::lighting2d::Light>(L).field<&haylen::lighting2d::Light::type>("type").nestedField<&haylen::lighting2d::Light::position, &haylen::math::Vec2::x>("x").nestedField<&haylen::lighting2d::Light::position, &haylen::math::Vec2::y>("y").field<&haylen::lighting2d::Light::position>("position").field<&haylen::lighting2d::Light::radius>("radius").field<&haylen::lighting2d::Light::color>("color").field<&haylen::lighting2d::Light::intensity>("intensity").field<&haylen::lighting2d::Light::rotation>("rotation").nestedField<&haylen::lighting2d::Light::scale, &haylen::math::Vec2::x>("scaleX").nestedField<&haylen::lighting2d::Light::scale, &haylen::math::Vec2::y>("scaleY").property("texture", &lua::Binding::native<&getTexture>, &lua::Binding::native<&setTexture>).field<&haylen::lighting2d::Light::innerConeAngle>("innerConeAngle").field<&haylen::lighting2d::Light::outerConeAngle>("outerConeAngle").field<&haylen::lighting2d::Light::height>("height").field<&haylen::lighting2d::Light::visible>("visible").field<&haylen::lighting2d::Light::blend>("blend").field<&haylen::lighting2d::Light::itemMask>("itemMask").field<&haylen::lighting2d::Light::layerMin>("layerMin").field<&haylen::lighting2d::Light::layerMax>("layerMax").field<&haylen::lighting2d::Light::castsShadows>("castsShadows").field<&haylen::lighting2d::Light::shadowFilter>("shadowFilter").field<&haylen::lighting2d::Light::shadowColor>("shadowColor").field<&haylen::lighting2d::Light::shadowSmoothness>("shadowSmoothness").field<&haylen::lighting2d::Light::shadowMask>("shadowMask").function("affects", &lua::Binding::native<&affects>).function("strengthAt", &lua::Binding::native<&strengthAt>).function("apply", &lua::Binding::native<&apply>).function("shadowedAt", &lua::Binding::native<&shadowedAt>).install();
}

} // namespace haylen::lua::lighting2d
