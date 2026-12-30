#include "2d/lighting/Light2DBinding.hpp"

#include <vector>

#include "2d/lighting/Occluder2DBinding.hpp"
#include "2d/nodes/Nodes2DBinding.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::lighting2d {

haylen::lighting2d::Light2D Light2DBinding::read(lua_State* L, int index) {
    if (const haylen::lighting2d::Light2D* light = lua::Userdata::test<haylen::lighting2d::Light2D>(L, index)) {
        return *light;
    }

    haylen::lighting2d::Light2D light;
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

int Light2DBinding::newLight(lua_State* L) {
    lua::Userdata::emplace<haylen::lighting2d::Light2D>(L, read(L, 1));
    return 1;
}

int Light2DBinding::illuminate(lua_State* L) {
    const haylen::math::Color ambient = lua::Stack::read<haylen::math::Color>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<haylen::lighting2d::Light2D> lights(static_cast<std::size_t>(lua_rawlen(L, 2)));
    for (std::size_t index = 0; index < lights.size(); ++index) {
        lua_rawgeti(L, 2, static_cast<lua_Integer>(index + 1));
        lights[index] = read(L, -1);
        lights[index].validate();
        lua_pop(L, 1);
    }

    std::uint8_t lightMask = 1;
    int layer = 0;
    std::vector<haylen::lighting2d::Occluder2D> occluders;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kIlluminateFields});
        fields.read("lightMask", lightMask);
        fields.read("layer", layer);
        if (lua_getfield(L, 5, "occluders") != LUA_TNIL) {
            occluders = Occluder2DBinding::readList(L, -1);
        }

        lua_pop(L, 1);
    }

    lua::Stack::push(L, haylen::lighting2d::Light2D::illuminate(ambient, lights, {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}, {.occluders = occluders, .lightMask = lightMask, .layer = layer}));
    return 1;
}

int Light2DBinding::illuminateNodes(lua_State* L) {
    const haylen::math::Color ambient = lua::Stack::read<haylen::math::Color>(L, 1);
    haylen::nodes2d::NodeTree2D& tree = nodes2d::Nodes2DBinding::checkTree(L, 2);
    const haylen::math::Vec2 point{lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)};
    haylen::graphics2d::Graphics2DPlugin::LightQuery query;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kIlluminateNodesFields});
        fields.read("lightMask", query.lightMask);
        fields.read("layer", query.layer);
        fields.read("shadows", query.shadows);
    }

    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().illuminate(tree, ambient, point, query));
    return 1;
}

int Light2DBinding::falloff(lua_State* L) {
    lua::Stack::push(L, haylen::lighting2d::Light2D::falloff(lua::Stack::read<float>(L, 1)));
    return 1;
}

int Light2DBinding::getTexture(lua_State* L) {
    const haylen::lighting2d::Light2D& light = lua::Userdata::check<haylen::lighting2d::Light2D>(L, 1);
    if (!light.texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, light.texture);
    return 1;
}

int Light2DBinding::setTexture(lua_State* L) {
    lua::Userdata::check<haylen::lighting2d::Light2D>(L, 1).texture = lua_isnil(L, 3) ? haylen::graphics::Texture{} : lua::Stack::read<haylen::graphics::Texture>(L, 3);
    return 0;
}

int Light2DBinding::affects(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::lighting2d::Light2D>(L, 1).affects(lua::Stack::read<std::uint8_t>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

// The queries check the light first, as drawing it does, so a light that could never draw answers no number.
int Light2DBinding::strengthAt(lua_State* L) {
    const haylen::lighting2d::Light2D& light = lua::Userdata::check<haylen::lighting2d::Light2D>(L, 1);
    light.validate();
    lua::Stack::push(L, light.getStrengthAt({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}));
    return 1;
}

// Returns the light map value after the light draws over a color with `light:apply(color, x, y[, {shadowed = false}])`.
int Light2DBinding::apply(lua_State* L) {
    const haylen::lighting2d::Light2D& light = lua::Userdata::check<haylen::lighting2d::Light2D>(L, 1);
    light.validate();
    haylen::lighting2d::Light2D::ApplyOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 5, {kApplyFields})) {
        fields->read("shadowed", options.shadowed);
    }

    lua::Stack::push(L, light.apply(lua::Stack::read<haylen::math::Color>(L, 2), {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}, options));
    return 1;
}

// Tells whether occluders shadow a point with `light:shadowedAt(x, y, occluders)`, where `occluders` is a list of `Occluder2D` objects or tables.
int Light2DBinding::shadowedAt(lua_State* L) {
    const haylen::lighting2d::Light2D& light = lua::Userdata::check<haylen::lighting2d::Light2D>(L, 1);
    light.validate();
    lua::Stack::push(L, light.isShadowedAt({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}, Occluder2DBinding::readList(L, 4)));
    return 1;
}

void Light2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::lighting2d::Light2D>(L).field<&haylen::lighting2d::Light2D::type>("type").nestedField<&haylen::lighting2d::Light2D::position, &haylen::math::Vec2::x>("x").nestedField<&haylen::lighting2d::Light2D::position, &haylen::math::Vec2::y>("y").field<&haylen::lighting2d::Light2D::position>("position").field<&haylen::lighting2d::Light2D::radius>("radius").field<&haylen::lighting2d::Light2D::color>("color").field<&haylen::lighting2d::Light2D::intensity>("intensity").field<&haylen::lighting2d::Light2D::rotation>("rotation").nestedField<&haylen::lighting2d::Light2D::scale, &haylen::math::Vec2::x>("scaleX").nestedField<&haylen::lighting2d::Light2D::scale, &haylen::math::Vec2::y>("scaleY").property("texture", &lua::Binding::native<&getTexture>, &lua::Binding::native<&setTexture>).field<&haylen::lighting2d::Light2D::innerConeAngle>("innerConeAngle").field<&haylen::lighting2d::Light2D::outerConeAngle>("outerConeAngle").field<&haylen::lighting2d::Light2D::height>("height").field<&haylen::lighting2d::Light2D::visible>("visible").field<&haylen::lighting2d::Light2D::blend>("blend").field<&haylen::lighting2d::Light2D::itemMask>("itemMask").field<&haylen::lighting2d::Light2D::layerMin>("layerMin").field<&haylen::lighting2d::Light2D::layerMax>("layerMax").field<&haylen::lighting2d::Light2D::castsShadows>("castsShadows").field<&haylen::lighting2d::Light2D::shadowFilter>("shadowFilter").field<&haylen::lighting2d::Light2D::shadowColor>("shadowColor").field<&haylen::lighting2d::Light2D::shadowSmoothness>("shadowSmoothness").field<&haylen::lighting2d::Light2D::shadowMask>("shadowMask").function("affects", &lua::Binding::native<&affects>).function("strengthAt", &lua::Binding::native<&strengthAt>).function("apply", &lua::Binding::native<&apply>).function("shadowedAt", &lua::Binding::native<&shadowedAt>).install();
}

} // namespace haylen::lua::lighting2d
