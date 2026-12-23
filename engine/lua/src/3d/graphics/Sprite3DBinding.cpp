#include "3d/graphics/Sprite3DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Sprite3D;

int Sprite3DBinding::addSprite(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields, Billboard3DBinding::kFields});

    Sprite3D::Options options;
    fields.read("texture", options.texture);
    if (fields.push("frame")) {
        options.frame = readFrame(L, -1);
        lua_pop(L, 1);
    }

    fields.read("size", options.size);
    fields.read("pivot", options.pivot);
    fields.read("rotation", options.rotation);
    fields.read("flipHorizontal", options.flipHorizontal);
    fields.read("flipVertical", options.flipVertical);
    fields.read("color", options.color);
    fields.read("alphaMode", options.alphaMode);
    fields.read("alphaCutoff", options.alphaCutoff);
    fields.read("transform", options.transform);
    Billboard3DBinding::read(fields, options.billboard);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createSprite(std::move(options)));
}

Sprite3D::Frame Sprite3DBinding::readFrame(lua_State* L, int index) {
    const int value = lua_absindex(L, index);
    if (const haylen::math::Rect2D* source = lua::Userdata::test<haylen::math::Rect2D>(L, value)) {
        return {.source = *source};
    }

    if (!lua_istable(L, value)) {
        throw std::invalid_argument("The \"frame\" of a sprite of 3D is a rectangle of its texture or a table with \"source\", such as a frame of \"animation:frameData\".");
    }

    const lua::Options fields(L, value, {kFrameFields});
    Sprite3D::Frame frame;
    fields.read("source", frame.source);
    fields.read("offset", frame.offset);
    fields.read("originalSize", frame.originalSize);
    if (fields.push("pivot")) {
        frame.pivot = lua::Stack::read<haylen::math::Vec2>(L, -1);
        lua_pop(L, 1);
    }

    return frame;
}

int Sprite3DBinding::getFrame(lua_State* L) {
    const Sprite3D::Frame& frame = lua::Userdata::check<Sprite3D>(L, 1).getOptions().frame;
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, frame.source);
    lua_setfield(L, -2, "source");
    lua::Stack::push(L, frame.offset);
    lua_setfield(L, -2, "offset");
    lua::Stack::push(L, frame.originalSize);
    lua_setfield(L, -2, "originalSize");
    if (frame.pivot) {
        lua::Stack::push(L, *frame.pivot);
        lua_setfield(L, -2, "pivot");
    }

    return 1;
}

int Sprite3DBinding::setFrame(lua_State* L) {
    lua::Userdata::check<Sprite3D>(L, 1).setFrame(readFrame(L, 3));
    return 0;
}

int Sprite3DBinding::setTexture(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setTexture(component, lua::Stack::read<haylen::graphics::Texture>(L, 2));
    return 0;
}

void Sprite3DBinding::install(lua_State* L) {
    using Options = Sprite3D::Options;
    lua::ClassBuilder<Sprite3D> builder(L);
    builder.property("frame", &lua::Binding::native<&getFrame>, &lua::Binding::native<&setFrame>);
    Billboard3DBinding::addOption<Sprite3D, &Options::texture>(builder, "texture");
    Billboard3DBinding::addOption<Sprite3D, &Options::size>(builder, "size");
    Billboard3DBinding::addOption<Sprite3D, &Options::pivot>(builder, "pivot");
    Billboard3DBinding::addOption<Sprite3D, &Options::rotation>(builder, "rotation");
    Billboard3DBinding::addOption<Sprite3D, &Options::flipHorizontal>(builder, "flipHorizontal");
    Billboard3DBinding::addOption<Sprite3D, &Options::flipVertical>(builder, "flipVertical");
    Billboard3DBinding::addOption<Sprite3D, &Options::alphaMode>(builder, "alphaMode");
    Billboard3DBinding::addOption<Sprite3D, &Options::alphaCutoff>(builder, "alphaCutoff");
    Billboard3DBinding::addProperties(builder);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Sprite3D>>).install();
    lua::RenderParts3D::add<Sprite3D>(L);
}

} // namespace haylen::lua::graphics3d
