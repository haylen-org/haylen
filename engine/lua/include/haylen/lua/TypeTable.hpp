#pragma once

#include <lua.hpp>

#include <cstddef>

#include "haylen/lua/Type.hpp"

namespace haylen::lua {

// The metatables of the bound types of a Lua state, each at the number of its type, so a value tells its type by the address of its metatable, without looking the name of the type up for every argument of every call. The table belongs to the registry of the state, which every thread of the state shares.
class TypeTable final {
  public:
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

    // The table of the state, or null while it binds no type.
    [[nodiscard]] static TypeTable* find(lua_State* L) noexcept;
    [[nodiscard]] static TypeTable& take(lua_State* L);
    void grow(lua_State* L, std::size_t size);

    // The number of a bound type, which every state of the process shares.
    template <Bound T> static inline const std::size_t kNumber = takeNumber();

    static constexpr char kKey = 0;

    // The entries live in memory of the state, so the table lasts until the last finalizer of the state ran.
    Entry* entries = nullptr;
    std::size_t count = 0;
};

} // namespace haylen::lua
