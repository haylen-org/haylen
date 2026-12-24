#pragma once

#include <lua.hpp>

#include <memory>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua::physics {

// Joins the helpers of the physics worlds of a dimension, such as its vehicles and characters, to their registered types, so plugins reach those of scripts and scripts receive those of plugins, of C++ and of nodes as the same objects. The binding `Worlds` pushes the object of a world with `pushWorldObject`.
template <typename World, typename Helper, typename Worlds> class HelperObjects final {
  public:
    static void add(lua_State* L) {
        lua::RegisteredObjects::add<SharedHelper<World, Helper>, Helper>(L, kAccess);
    }

  private:
    static lua::RegisteredObjects::Object find(lua_State* L, int index) {
        return {.type = &getType(L), .pointer = lua::Userdata::check<SharedHelper<World, Helper>>(L, index).helper};
    }

    static HaylenInstance read(lua_State* L, int index) {
        return {.type = getType(L).getId(), .pointer = lua::Userdata::check<SharedHelper<World, Helper>>(L, index).helper.get()};
    }

    // Pushes the helper with the object of its world, or nil once it is gone or while Lua holds no object of its world.
    static void push(lua_State* L, const void* object) {
        std::shared_ptr<Helper> helper = static_cast<Helper*>(const_cast<void*>(object))->weak_from_this().lock();
        if (helper == nullptr) {
            throw std::logic_error("A script cannot receive a vehicle, a character or a ragdoll that C++ code holds by value. Make it with a shared pointer instead.");
        }

        if (!helper->isValid()) {
            lua_pushnil(L);
            return;
        }

        if (!Worlds::pushWorldObject(L, &helper->getWorld())) {
            return;
        }

        const std::shared_ptr<World> world = lua::Userdata::checkShared<World>(L, -1);
        lua::Userdata::emplace<SharedHelper<World, Helper>>(L, world, std::move(helper));
        lua_pushvalue(L, -2);
        lua_setiuservalue(L, -2, 1);
        lua_remove(L, -2);
    }

    [[nodiscard]] static const haylen::core::TypeDescriptor& getType(lua_State* L) {
        return lua::Runtime::getEngine(L).getTypes().get<Helper>();
    }

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &find, .read = &read, .push = &push};
};

} // namespace haylen::lua::physics
