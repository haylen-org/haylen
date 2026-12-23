#include "graphics/ComputeProgramBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics {

haylen::graphics::Device& ComputeProgramBinding::getDevice(lua_State* L) {
    return lua::Runtime::getEngine(L).getGraphics();
}

// Takes a compute program of a shader with `newComputeProgram(shader, program)`.
int ComputeProgramBinding::newComputeProgram(lua_State* L) {
    haylen::graphics::Shader shader = lua::Stack::read<haylen::graphics::Shader>(L, 1);
    const auto program = lua::Stack::read<std::string_view>(L, 2);
    lua::Stack::push(L, haylen::graphics::ComputeProgram(getDevice(L), std::move(shader), program));
    return 1;
}

// Runs a compute program in the frame with `dispatch(program, {groups, indirect, indirectOffset, bindings})`, with one workgroup along each axis by default.
int ComputeProgramBinding::dispatch(lua_State* L) {
    const haylen::graphics::ComputeProgram& program = lua::Userdata::check<haylen::graphics::ComputeProgram>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kDispatchFields});
    haylen::graphics::ComputeProgram::Dispatch dispatch;
    lua_getfield(L, 2, "groups");
    const bool groups = !lua_isnil(L, -1);
    if (groups) {
        readGroups(L, -1, dispatch.groups);
    }

    lua_pop(L, 1);
    fields.read("indirect", dispatch.indirect);
    if (groups && dispatch.indirect.isValid()) {
        throw std::invalid_argument("A dispatch of \"graphics.dispatch\" takes its workgroups from \"groups\" or from \"indirect\", not from both.");
    }

    lua_Integer offset = 0;
    fields.read("indirectOffset", offset);
    if (offset < 0) {
        throw std::invalid_argument("The \"indirectOffset\" of \"graphics.dispatch\" must not be negative.");
    }

    dispatch.indirectOffset = static_cast<std::size_t>(offset);
    lua_getfield(L, 2, "bindings");
    if (!lua_isnil(L, -1)) {
        readBindings(L, -1, program, dispatch);
    }

    lua_pop(L, 1);
    lua::Runtime::getEngine(L).getFrameComposer().dispatch(program, dispatch);
    return 0;
}

void ComputeProgramBinding::readGroups(lua_State* L, int index, std::array<int, 3>& groups) {
    const int list = lua_absindex(L, index);
    const bool valid = lua_istable(L, list) && lua_rawlen(L, list) >= 1 && lua_rawlen(L, list) <= groups.size();
    if (!valid) {
        throw std::invalid_argument("The \"groups\" of \"graphics.dispatch\" must be a list of 1 to 3 counts of workgroups, such as {8, 8}.");
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer axis = 1; axis <= count; ++axis) {
        lua_rawgeti(L, list, axis);
        groups[static_cast<std::size_t>(axis - 1)] = lua::Stack::read<int>(L, -1);
        lua_pop(L, 1);
    }
}

void ComputeProgramBinding::readBindings(lua_State* L, int index, const haylen::graphics::ComputeProgram& program, haylen::graphics::ComputeProgram::Dispatch& dispatch) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    haylen::graphics::Device& device = getDevice(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::invalid_argument("The \"bindings\" of \"graphics.dispatch\" name each binding of the compute program by its name.");
        }

        const auto name = lua::Stack::read<std::string_view>(L, -2);
        const std::optional<std::size_t> found = program.findBinding(device, name);
        if (!found) {
            throw std::invalid_argument(std::format("The compute program \"{}/{}\" has no binding \"{}\". Its \"bindings\" list the names it takes.", program.getShader().getName(), program.getName(), name));
        }

        readResource(L, -1, dispatch.resources[*found]);
        lua_pop(L, 1);
    }
}

// A binding takes a buffer or a texture, or a table that adds the offset of a uniform buffer or the mip level of a storage texture.
void ComputeProgramBinding::readResource(lua_State* L, int index, haylen::graphics::ComputeProgram::Resource& resource) {
    const int value = lua_absindex(L, index);
    if (const haylen::graphics::Buffer* buffer = lua::Userdata::test<haylen::graphics::Buffer>(L, value)) {
        resource.buffer = *buffer;
        return;
    }

    if (const haylen::graphics::Texture* texture = lua::Userdata::test<haylen::graphics::Texture>(L, value)) {
        resource.texture = *texture;
        return;
    }

    if (!lua_istable(L, value)) {
        throw std::invalid_argument("A binding of \"graphics.dispatch\" takes a buffer, a texture, {buffer = buffer, offset = bytes} or {texture = texture, mipLevel = level}.");
    }

    const lua::Options fields(L, value, {kResourceFields});
    lua_Integer offset = 0;
    fields.read("buffer", resource.buffer);
    fields.read("offset", offset);
    fields.read("texture", resource.texture);
    fields.read("mipLevel", resource.mipLevel);
    if (offset < 0) {
        throw std::invalid_argument("The \"offset\" of a binding of \"graphics.dispatch\" must not be negative.");
    }

    resource.offset = static_cast<std::size_t>(offset);
}

int ComputeProgramBinding::programName(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ComputeProgram>(L, 1).getName());
    return 1;
}

int ComputeProgramBinding::programShader(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ComputeProgram>(L, 1).getShader());
    return 1;
}

int ComputeProgramBinding::programWorkgroupSize(lua_State* L) {
    const std::array<int, 3> size = lua::Userdata::check<haylen::graphics::ComputeProgram>(L, 1).getWorkgroupSize(getDevice(L));
    lua_createtable(L, static_cast<int>(size.size()), 0);
    for (std::size_t axis = 0; axis < size.size(); ++axis) {
        lua::Stack::push(L, size[axis]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(axis + 1));
    }

    return 1;
}

// The first read starts the compile in the background, and the frames go on until it ended.
int ComputeProgramBinding::programReady(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ComputeProgram>(L, 1).isReady(getDevice(L)));
    return 1;
}

// Each binding is a table of its name and kind, with the bytes of a buffer, whether it writes and reads, and the kind and format of a texture.
int ComputeProgramBinding::programBindings(lua_State* L) {
    using Kind = haylen::graphics::ComputeProgram::Kind;
    const std::vector<haylen::graphics::ComputeProgram::Binding>& bindings = lua::Userdata::check<haylen::graphics::ComputeProgram>(L, 1).getBindings(getDevice(L));
    lua_createtable(L, static_cast<int>(bindings.size()), 0);
    for (std::size_t index = 0; index < bindings.size(); ++index) {
        const haylen::graphics::ComputeProgram::Binding& binding = bindings[index];
        lua_createtable(L, 0, 7);
        lua::Stack::push(L, binding.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, binding.kind);
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, binding.writable);
        lua_setfield(L, -2, "writable");
        lua::Stack::push(L, binding.readable);
        lua_setfield(L, -2, "readable");
        if (binding.kind == Kind::UniformBuffer || binding.kind == Kind::StorageBuffer) {
            lua::Stack::push(L, static_cast<lua_Integer>(binding.size));
            lua_setfield(L, -2, "size");
            lua::Stack::push(L, static_cast<lua_Integer>(binding.stride));
            lua_setfield(L, -2, "stride");
        } else {
            lua::Stack::push(L, binding.type);
            lua_setfield(L, -2, "textureKind");
        }

        if (binding.format) {
            lua::Stack::push(L, *binding.format);
            lua_setfield(L, -2, "format");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void ComputeProgramBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::graphics::ComputeProgram>(L)
        .property("name", &lua::Binding::native<&programName>)
        .property("shader", &lua::Binding::native<&programShader>)
        .property("workgroupSize", &lua::Binding::native<&programWorkgroupSize>)
        .property("bindings", &lua::Binding::native<&programBindings>)
        .property("ready", &lua::Binding::native<&programReady>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::ComputeProgram>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics
