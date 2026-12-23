#include "xr/LayerBinding.hpp"

#include <lua.hpp>

#include <cstddef>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::xr {

haylen::xr::Layer::Shape LayerBinding::readShape(const lua::Options& fields, haylen::xr::SessionClient::Space space) {
    haylen::xr::Layer::Kind kind = haylen::xr::Layer::Kind::Quad;
    fields.read("kind", kind);
    haylen::xr::Layer::Shape shape = haylen::xr::Layer::getDefaultShape(kind, space);
    fields.read("layout", shape.layout);
    fields.read("space", shape.space);
    fields.read("position", shape.pose.position);
    fields.read("orientation", shape.pose.orientation);
    fields.read("width", shape.width);
    fields.read("height", shape.height);
    fields.read("radius", shape.radius);
    fields.read("centralAngle", shape.centralAngle);
    fields.read("aspectRatio", shape.aspectRatio);
    fields.read("centralHorizontalAngle", shape.centralHorizontalAngle);
    fields.read("upperVerticalAngle", shape.upperVerticalAngle);
    fields.read("lowerVerticalAngle", shape.lowerVerticalAngle);
    fields.read("pixelWidth", shape.pixelWidth);
    fields.read("pixelHeight", shape.pixelHeight);
    return shape;
}

template <float haylen::xr::Layer::Shape::* Field> int LayerBinding::getSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Layer>(L, 1).getShape().*Field);
    return 1;
}

template <float haylen::xr::Layer::Shape::* Field> int LayerBinding::setSize(lua_State* L) {
    haylen::xr::Layer& layer = lua::Userdata::check<haylen::xr::Layer>(L, 1);
    haylen::xr::Layer::Shape shape = layer.getShape();
    shape.*Field = lua::Stack::read<float>(L, 3);
    layer.setShape(shape);
    return 0;
}

int LayerBinding::kind(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Layer::Kind>::name(lua::Userdata::check<haylen::xr::Layer>(L, 1).getShape().kind));
    return 1;
}

int LayerBinding::layout(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Layer::Layout>::name(lua::Userdata::check<haylen::xr::Layer>(L, 1).getShape().layout));
    return 1;
}

int LayerBinding::space(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::SessionClient::Space>::name(lua::Userdata::check<haylen::xr::Layer>(L, 1).getShape().space));
    return 1;
}

int LayerBinding::composed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Layer>(L, 1).isComposed());
    return 1;
}

int LayerBinding::removed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Layer>(L, 1).isRemoved());
    return 1;
}

// A layer without an image in this frame, such as a composed layer in a frame that nobody sees, answers nil.
void LayerBinding::pushTarget(lua_State* L, const haylen::graphics::RenderTarget& target) {
    if (!target.isValid()) {
        lua_pushnil(L);
        return;
    }

    lua::Stack::push(L, target);
}

int LayerBinding::target(lua_State* L) {
    pushTarget(L, lua::Userdata::check<haylen::xr::Layer>(L, 1).getTarget());
    return 1;
}

int LayerBinding::faceTarget(lua_State* L) {
    const haylen::xr::Layer& layer = lua::Userdata::check<haylen::xr::Layer>(L, 1);
    const lua_Integer face = luaL_checkinteger(L, 2);
    luaL_argcheck(L, face >= 1 && face <= static_cast<lua_Integer>(haylen::xr::Layer::kFaces), 2, "face from 1 to 6");
    pushTarget(L, layer.getFaceTarget(static_cast<std::size_t>(face - 1)));
    return 1;
}

int LayerBinding::position(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Layer>(L, 1).getShape().pose.position);
    return 1;
}

int LayerBinding::setPosition(lua_State* L) {
    haylen::xr::Layer& layer = lua::Userdata::check<haylen::xr::Layer>(L, 1);
    haylen::xr::Layer::Shape shape = layer.getShape();
    shape.pose.position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    layer.setShape(shape);
    return 0;
}

int LayerBinding::orientation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Layer>(L, 1).getShape().pose.orientation);
    return 1;
}

int LayerBinding::setOrientation(lua_State* L) {
    haylen::xr::Layer& layer = lua::Userdata::check<haylen::xr::Layer>(L, 1);
    haylen::xr::Layer::Shape shape = layer.getShape();
    shape.pose.orientation = lua::Stack::read<haylen::math::Quat>(L, 3);
    layer.setShape(shape);
    return 0;
}

int LayerBinding::remove(lua_State* L) {
    lua::Userdata::check<haylen::xr::Layer>(L, 1).remove();
    return 0;
}

void LayerBinding::install(lua_State* L) {
    using Shape = haylen::xr::Layer::Shape;
    lua::ClassBuilder<haylen::xr::Layer> builder(L);
    builder.property("kind", &lua::Binding::native<&kind>).property("layout", &lua::Binding::native<&layout>).property("space", &lua::Binding::native<&space>).property("composed", &lua::Binding::native<&composed>).property("removed", &lua::Binding::native<&removed>).property("target", &lua::Binding::native<&target>);
    builder.property("position", &lua::Binding::native<&position>, &lua::Binding::native<&setPosition>).property("orientation", &lua::Binding::native<&orientation>, &lua::Binding::native<&setOrientation>);
    builder.property("width", &lua::Binding::native<&getSize<&Shape::width>>, &lua::Binding::native<&setSize<&Shape::width>>).property("height", &lua::Binding::native<&getSize<&Shape::height>>, &lua::Binding::native<&setSize<&Shape::height>>);
    builder.property("radius", &lua::Binding::native<&getSize<&Shape::radius>>, &lua::Binding::native<&setSize<&Shape::radius>>).property("centralAngle", &lua::Binding::native<&getSize<&Shape::centralAngle>>, &lua::Binding::native<&setSize<&Shape::centralAngle>>).property("aspectRatio", &lua::Binding::native<&getSize<&Shape::aspectRatio>>, &lua::Binding::native<&setSize<&Shape::aspectRatio>>);
    builder.property("centralHorizontalAngle", &lua::Binding::native<&getSize<&Shape::centralHorizontalAngle>>, &lua::Binding::native<&setSize<&Shape::centralHorizontalAngle>>).property("upperVerticalAngle", &lua::Binding::native<&getSize<&Shape::upperVerticalAngle>>, &lua::Binding::native<&setSize<&Shape::upperVerticalAngle>>).property("lowerVerticalAngle", &lua::Binding::native<&getSize<&Shape::lowerVerticalAngle>>, &lua::Binding::native<&setSize<&Shape::lowerVerticalAngle>>);
    builder.function("faceTarget", &lua::Binding::native<&faceTarget>).function("remove", &lua::Binding::native<&remove>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::xr::Layer>>).install();
}

} // namespace haylen::lua::xr
