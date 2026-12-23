#pragma once

#include <array>
#include <string_view>

#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics::ComputeProgram> {
    static constexpr const char* kName = "haylen.ComputeProgram";
    using Storage = haylen::graphics::ComputeProgram;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Binds the compute programs of `haylen.graphics`: `newComputeProgram`, `dispatch` and the `ComputeProgram` class.
class ComputeProgramBinding final {
  public:
    static void install(lua_State* L);
    static int newComputeProgram(lua_State* L);
    static int dispatch(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kDispatchFields{"groups", "indirect", "indirectOffset", "bindings"};
    static constexpr std::array<std::string_view, 4> kResourceFields{"buffer", "offset", "texture", "mipLevel"};

    // Reads the resources of the dispatch by the names of the bindings of the program from the table at the index.
    static void readBindings(lua_State* L, int index, const haylen::graphics::ComputeProgram& program, haylen::graphics::ComputeProgram::Dispatch& dispatch);
    static void readResource(lua_State* L, int index, haylen::graphics::ComputeProgram::Resource& resource);
    static void readGroups(lua_State* L, int index, std::array<int, 3>& groups);
    [[nodiscard]] static haylen::graphics::Device& getDevice(lua_State* L);

    static int programName(lua_State* L);
    static int programShader(lua_State* L);
    static int programWorkgroupSize(lua_State* L);
    static int programBindings(lua_State* L);
    static int programReady(lua_State* L);
};

} // namespace haylen::lua::graphics
