#pragma once

#include <lua.hpp>

#include <concepts>
#include <memory>
#include <optional>
#include <typeinfo>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/UserdataFunctions.hpp"

namespace haylen::lua {

// Joins the objects of registered types to the userdata that scripts hold them in, both ways: C++ and plugins reach the object behind a userdata without a call into Lua, such as a node whose place a match shares, and scripts receive an object that C++ or a plugin hands out as the same kind of userdata that the rest of its module takes. A binding adds its type when it installs, and the objects of `TypeObjects`, whose types have no binding of their own, need no entry.
class RegisteredObjects final {
  public:
    // The object with its type, which the pointer keeps usable for as long as a script could keep it.
    struct Object {
        const haylen::core::TypeDescriptor* type = nullptr;
        std::shared_ptr<void> pointer;
    };

    using Finder = Object (*)(lua_State* L, int index);
    using Reader = HaylenInstance (*)(lua_State* L, int index);
    using Pusher = void (*)(lua_State* L, const void* object);

    // How a binding keeps the object of a userdata, reads it where the userdata holds it and pushes an object that lives only during the call as a userdata of its own.
    struct Access {
        Finder find = nullptr;
        Reader read = nullptr;
        Pusher push = nullptr;
    };

    // A shared type that gives the owner of an object back from its address, without which a script could not keep an object that a call hands out.
    template <typename T>
    static constexpr bool kSelfOwned = SharedBound<T> && requires(T& object) {
        { object.shared_from_this() } -> std::convertible_to<std::shared_ptr<T>>;
    };

    // Adds a type of userdata whose C++ type the engine registers and which holds the object by value, such as a handle, or shares it.
    template <Bound T> static void add(lua_State* L) {
        static_assert(ValueBound<T> || kSelfOwned<T>, "A shared type gives the owner of its objects back through std::enable_shared_from_this.");
        static constexpr Access kAccess{.find = &findObject<T>, .read = &readObject<T>, .push = &pushObject<T>};
        add<T, T>(L, kAccess);
    }

    // Adds a type that the userdata holds by value and that needs more than the value in Lua, which the function pushes, such as a node with its tree.
    template <ValueBound T, Pusher Push> static void add(lua_State* L) {
        static constexpr Access kAccess{.find = &findObject<T>, .read = &readObject<T>, .push = Push};
        add<T, T>(L, kAccess);
    }

    // Adds a type of userdata that holds an object of the registered type in a form of its own, such as a body with its world. The access lives as long as the program.
    template <Bound T, typename Registered> static void add(lua_State* L, const Access& access) {
        kUserdata.add(L, Type<T>::kName, &access);
        addType(L, typeid(Registered), access);
    }

    // Returns the object of the userdata at the index, or nothing for a value without a registered type.
    [[nodiscard]] static std::optional<Object> find(lua_State* L, int index);

    // Returns the object of the userdata at the index for a call of the plugin contract, or nothing for a value without a registered type. The object lives in the userdata or belongs to it, so the pointer stays valid exactly as long as the value stays on the Lua stack, as the arguments of a function do until it returns.
    [[nodiscard]] static std::optional<HaylenInstance> read(lua_State* L, int index);

    // Pushes an object that a call of the plugin contract handed out for its duration: as the userdata of the binding of its type, which keeps the object or its handle from then on, as an object of `TypeObjects` for a type without a binding, or as nil without an object.
    static void push(lua_State* L, HaylenInstance instance);

    // Whether scripts can hold the objects of the type: a binding added it, or it tells when its objects stop being usable.
    [[nodiscard]] static bool canPush(lua_State* L, const haylen::core::TypeDescriptor& type);

  private:
    static constexpr UserdataFunctions<const Access*> kUserdata{"haylen.registeredObjects"};
    static constexpr const char* kTypes = "haylen.registeredTypes";

    static void addType(lua_State* L, const std::type_info& type, const Access& access);
    [[nodiscard]] static const Access* findType(lua_State* L, const haylen::core::TypeDescriptor& type);

    template <Bound T> static Object findObject(lua_State* L, int index) {
        const haylen::core::TypeDescriptor& type = Runtime::getEngine(L).getTypes().get<T>();
        if constexpr (SharedBound<T>) {
            return {.type = &type, .pointer = Userdata::checkShared<T>(L, index)};
        } else {
            return {.type = &type, .pointer = std::make_shared<T>(Userdata::check<T>(L, index))};
        }
    }

    template <Bound T> static HaylenInstance readObject(lua_State* L, int index) {
        return {.type = Runtime::getEngine(L).getTypes().get<T>().getId(), .pointer = &Userdata::check<T>(L, index)};
    }

    template <Bound T> static void pushObject(lua_State* L, const void* object) {
        if constexpr (SharedBound<T>) {
            Userdata::emplace<T>(L, static_cast<T*>(const_cast<void*>(object))->shared_from_this());
        } else {
            Userdata::emplace<T>(L, *static_cast<const T*>(object));
        }
    }
};

} // namespace haylen::lua
