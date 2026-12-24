#pragma once

#include <lua.hpp>

#include <memory>

#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/ScriptedHandle2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics2d {

// Joins the handles of the 2D worlds that Lua holds, such as bodies, joints and ragdolls, to their registered types, so plugins reach those of scripts and scripts receive those of plugins, of C++ and of nodes, and compares two of them.
template <typename Handle> class HandleObjects2D final {
  public:
    static void add(lua_State* L) {
        lua::RegisteredObjects::add<ScriptedHandle2D<Handle>, Handle>(L, kAccess);
    }

    // Two objects are equal when they name the same thing of the same world.
    static int equal(lua_State* L) {
        const auto* first = lua::Userdata::test<ScriptedHandle2D<Handle>>(L, 1);
        const auto* second = lua::Userdata::test<ScriptedHandle2D<Handle>>(L, 2);
        lua::Stack::push(L, first != nullptr && second != nullptr && first->handle == second->handle);
        return 1;
    }

  private:
    // The object that C++ reaches by its properties is the handle, which keeps its world with it.
    static lua::RegisteredObjects::Object find(lua_State* L, int index) {
        const auto scripted = std::make_shared<ScriptedHandle2D<Handle>>(lua::Userdata::check<ScriptedHandle2D<Handle>>(L, index));
        return {.type = &getType(L), .pointer = std::shared_ptr<void>(scripted, &scripted->handle)};
    }

    static HaylenInstance read(lua_State* L, int index) {
        return {.type = getType(L).getId(), .pointer = &lua::Userdata::check<ScriptedHandle2D<Handle>>(L, index).handle};
    }

    static void push(lua_State* L, const void* object) {
        BodyComponent2DBinding::pushHandle(L, *static_cast<const Handle*>(object));
    }

    [[nodiscard]] static const haylen::core::TypeDescriptor& getType(lua_State* L) {
        return lua::Runtime::getEngine(L).getTypes().get<Handle>();
    }

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &find, .read = &read, .push = &push};
};

} // namespace haylen::lua::physics2d
