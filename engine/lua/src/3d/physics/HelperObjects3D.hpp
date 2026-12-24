#pragma once

#include <lua.hpp>

#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/SharedHelper3D.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

// Joins the vehicles, the characters and the ragdolls of the worlds to their registered types, so plugins reach those of scripts and scripts receive those of plugins, of C++ and of nodes as the same objects.
template <typename Helper> class HelperObjects3D final {
  public:
    static void add(lua_State* L) {
        lua::RegisteredObjects::add<SharedHelper3D<Helper>, Helper>(L, kAccess);
    }

  private:
    static lua::RegisteredObjects::Object find(lua_State* L, int index) {
        return {.type = &getType(L), .pointer = lua::Userdata::check<SharedHelper3D<Helper>>(L, index).helper};
    }

    static HaylenInstance read(lua_State* L, int index) {
        return {.type = getType(L).getId(), .pointer = lua::Userdata::check<SharedHelper3D<Helper>>(L, index).helper.get()};
    }

    // Pushes the helper with the object of its world, or nil once it is gone or while Lua holds no object of its world.
    static void push(lua_State* L, const void* object) {
        std::shared_ptr<Helper> helper = static_cast<Helper*>(const_cast<void*>(object))->weak_from_this().lock();
        if (helper == nullptr) {
            throw std::logic_error("A script cannot receive a vehicle, a character or a ragdoll of 3D physics that C++ code holds by value. Make it with a shared pointer instead.");
        }

        if (!helper->isValid()) {
            lua_pushnil(L);
            return;
        }

        if (!Vehicle3DBinding::pushWorldObject(L, &helper->getWorld())) {
            return;
        }

        const std::shared_ptr<haylen::physics3d::World> world = lua::Userdata::checkShared<haylen::physics3d::World>(L, -1);
        lua::Userdata::emplace<SharedHelper3D<Helper>>(L, world, std::move(helper));
        lua_pushvalue(L, -2);
        lua_setiuservalue(L, -2, 1);
        lua_remove(L, -2);
    }

    [[nodiscard]] static const haylen::core::TypeDescriptor& getType(lua_State* L) {
        return lua::Runtime::getEngine(L).getTypes().get<Helper>();
    }

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &find, .read = &read, .push = &push};
};

} // namespace haylen::lua::physics3d
