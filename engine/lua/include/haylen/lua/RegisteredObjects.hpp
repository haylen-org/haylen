#pragma once

#include <lua.hpp>

#include <memory>
#include <optional>

#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/UserdataFunctions.hpp"

namespace haylen::lua {

// Finds the C++ object of a registered type behind a userdata, so C++ reads and writes the object of a script by the names of its properties without a call into Lua, such as a node whose place a match shares. A binding adds its type when it installs, and the objects of `TypeObjects`, whose types plugins register, need no entry.
class RegisteredObjects final {
  public:
    // The object with its type, which the pointer keeps usable for as long as a script could keep it.
    struct Object {
        const haylen::core::TypeDescriptor* type = nullptr;
        std::shared_ptr<void> pointer;
    };

    using Finder = Object (*)(lua_State* L, int index);

    // Adds a type of userdata whose C++ type the engine registers.
    template <Bound T> static void add(lua_State* L) {
        add<T>(L, &makeObject<T>);
    }

    // Adds a type of userdata that holds its object in a form of its own, such as a body with its world.
    template <Bound T> static void add(lua_State* L, Finder finder) {
        kFinders.add(L, Type<T>::kName, finder);
    }

    // Returns the object of the userdata at the index, or nothing for a value without a registered type.
    [[nodiscard]] static std::optional<Object> find(lua_State* L, int index);

  private:
    static constexpr UserdataFunctions<Finder> kFinders{"haylen.registeredObjects"};

    template <Bound T> static Object makeObject(lua_State* L, int index) {
        const haylen::core::TypeDescriptor& type = Runtime::getEngine(L).getTypes().get<T>();
        if constexpr (SharedBound<T>) {
            return {.type = &type, .pointer = Userdata::checkShared<T>(L, index)};
        } else {
            return {.type = &type, .pointer = std::make_shared<T>(Userdata::check<T>(L, index))};
        }
    }
};

} // namespace haylen::lua
