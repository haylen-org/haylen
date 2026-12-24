#include "2d/graphics/BufferDraw2DBinding.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>

#include "2d/graphics/Mesh2DBinding.hpp"
#include "2d/lighting/Light2DBinding.hpp"
#include "haylen/2d/graphics/LightBuffer2D.hpp"
#include "haylen/2d/graphics/MeshBuffer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBuffer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics2d {

int BufferDraw2DBinding::drawSpriteBuffer(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);
    const lua::Options fields(L, 2, {kSpriteFields});
    haylen::graphics2d::SpriteBuffer2D sprites{.offset = readOffset(L, 2, "graphics2d.drawSpriteBuffer")};
    fields.read("instances", sprites.instances);
    fields.read("arguments", sprites.arguments);
    fields.read("standingY", sprites.standingY);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawSpriteBuffer(texture, sprites, lua::TypeConverter2D::readDrawOrder(L, 3));
    return 0;
}

int BufferDraw2DBinding::drawMeshBuffer(lua_State* L) {
    const haylen::graphics::Texture texture = lua_isnil(L, 1) ? haylen::graphics::Texture{} : lua::Stack::read<haylen::graphics::Texture>(L, 1);
    const lua::Options fields(L, 2, {kMeshFields});
    haylen::graphics2d::MeshBuffer2D mesh{.offset = readOffset(L, 2, "graphics2d.drawMeshBuffer")};
    fields.read("vertices", mesh.vertices);
    fields.read("indices", mesh.indices);
    fields.read("arguments", mesh.arguments);
    fields.read("standingY", mesh.standingY);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawMeshBuffer(texture, mesh, lua::TypeConverter2D::readDrawOrder(L, 3));
    return 0;
}

int BufferDraw2DBinding::drawLightBuffer(lua_State* L) {
    const lua::Options fields(L, 1, {kLightFields});
    haylen::graphics2d::LightBuffer2D lights{.offset = readOffset(L, 1, "graphics2d.drawLightBuffer")};
    if (lua_getfield(L, 1, "light") != LUA_TNIL) {
        lights.light = lua::lighting2d::Light2DBinding::read(L, -1);
    }

    lua_pop(L, 1);
    fields.read("lights", lights.lights);
    fields.read("arguments", lights.arguments);
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawLightBuffer(lights);
    return 0;
}

int BufferDraw2DBinding::packSprite(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);
    lua::ContractValues::pushBytes(L, haylen::graphics2d::SpriteBuffer2D::pack(texture, lua::TypeConverter2D::readSpriteInstance(L, 2, texture)));
    return 1;
}

int BufferDraw2DBinding::packMeshVertex(lua_State* L) {
    haylen::graphics2d::MeshVertex2D vertex;
    Mesh2DBinding::readVertex(L, 1, vertex);
    lua::ContractValues::pushBytes(L, haylen::graphics2d::MeshBuffer2D::pack(vertex));
    return 1;
}

int BufferDraw2DBinding::packLight(lua_State* L) {
    lua::ContractValues::pushBytes(L, haylen::graphics2d::LightBuffer2D::pack(lua::lighting2d::Light2DBinding::read(L, 1)));
    return 1;
}

int BufferDraw2DBinding::pixelSize(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().getPixelSize());
    return 1;
}

std::size_t BufferDraw2DBinding::readOffset(lua_State* L, int index, std::string_view function) {
    lua_Integer offset = 0;
    lua::Options::unchecked(L, index).read("offset", offset);
    if (offset < 0) {
        throw std::invalid_argument(std::format("The \"offset\" of \"{}\" must not be negative.", function));
    }

    return static_cast<std::size_t>(offset);
}

} // namespace haylen::lua::graphics2d
