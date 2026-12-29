#pragma once

#include <lua.hpp>

#include <cstddef>

#include "haylen/lua/Type.hpp"

namespace haylen::lua {

// The metatables of the bound types of a Lua state, each at the number of its type, so a value tells its type by the address of its metatable, without looking the name of the type up for every argument of every call. The table belongs to the state, whose every thread reaches it through a pointer in the memory that Lua keeps for the program beside each thread, so no check looks anything up.
class TypeTable final {
  public:
    // Gives a new state its table, before the state makes its first coroutine and binds its first type, since Lua hands the pointer to each coroutine as it makes it. A state without a table holds no bound type and no value of one.
    static void open(lua_State* L);

    // Records the metatable at the index as the one of the type.
    template <Bound T> static void add(lua_State* L, int metatable) {
        add(L, metatable, kNumber<T>);
    }

    // Whether the value at the index is a userdata with the metatable of the type.
    template <Bound T> [[nodiscard]] static bool matches(lua_State* L, int index) noexcept {
        return matches(L, index, kNumber<T>);
    }

    // Gives the userdata on the top of the stack the metatable of the type, or none while the state does not bind the type.
    template <Bound T> static void apply(lua_State* L) {
        apply(L, kNumber<T>);
    }

  private:
    struct Entry {
        const void* metatable = nullptr;
        int reference = LUA_NOREF;
    };

    [[nodiscard]] static std::size_t takeNumber() noexcept;
    [[nodiscard]] static std::size_t& getCount() noexcept;

    static void add(lua_State* L, int metatable, std::size_t number);
    [[nodiscard]] static bool matches(lua_State* L, int index, std::size_t number) noexcept;
    static void apply(lua_State* L, std::size_t number);

    [[nodiscard]] static TypeTable*& at(lua_State* L) noexcept;
    void grow(lua_State* L, std::size_t size);

    // The number of a bound type, which every state of the process shares.
    template <Bound T> static inline const std::size_t kNumber = takeNumber();

    // The table and its entries live in memory of the state under this key of its registry, so they last until the last finalizer of the state ran.
    static constexpr char kKey = 0;

    Entry* entries = nullptr;
    std::size_t count = 0;
};

} // namespace haylen::lua
