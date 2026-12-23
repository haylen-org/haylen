#pragma once

#include <lua.hpp>

#include <memory>
#include <typeinfo>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// The Lua classes of the parts of render worlds, such as sprites, lines and emitters of particles, which `world:add`, `world:remove` and `world:contains` take and which the hits of rays name in `part`. Every built-in part adds its class in the install of its binding, and a plugin adds the class of its own part the same way in the install of its module, so an app adds it to a world as it adds a built-in one.
class RenderParts3D final {
  public:
    // Adds the Lua class of the part `Part`, whose `lua::Type` keeps it in a `std::shared_ptr`.
    template <SharedBound Part> static void add(lua_State* L) {
        add(L, typeid(Part), {.test = &testPart<Part>, .push = &pushPart<Part>});
    }

    // The part of any added class at the index, or null for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part> test(lua_State* L, int index);

    // Pushes the userdata of a part whose class a binding added and returns `true`, or leaves the stack unchanged and returns `false`.
    static bool push(lua_State* L, const std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part>& part);

  private:
    struct Functions {
        std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part> (*test)(lua_State* L, int index);
        void (*push)(lua_State* L, const std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part>& part);
    };

    // The registry holds a table under this key with the functions of each class in its array part and by the name of the C++ type of the part.
    static constexpr const char* kRegistryKey = "haylen.renderParts3D";

    template <typename Part> static std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part> testPart(lua_State* L, int index) {
        if (Userdata::test<Part>(L, index) == nullptr) {
            return nullptr;
        }

        return Userdata::checkShared<Part>(L, index);
    }

    // The registry finds the functions by the type of the part, so the part is of the class that added them.
    template <typename Part> static void pushPart(lua_State* L, const std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part>& part) {
        Userdata::emplace<Part>(L, std::static_pointer_cast<Part>(part));
    }

    static void add(lua_State* L, const std::type_info& part, Functions functions);
    static void pushRegistry(lua_State* L);
};

} // namespace haylen::lua
