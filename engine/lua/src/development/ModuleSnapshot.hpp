#pragma once

#include <lua.hpp>

#include <string_view>

namespace haylen::lua::development {

// What a module produced when it last loaded, which the next reload compares with the live state to tell the values the app changed from the literals the developer edited: its value, the variables its functions capture by name and the globals it wrote. Mergeable tables are copied, within a bound on their depth and on the entries of other modules, and every other value is kept as it is.
class ModuleSnapshot final {
  public:
    // Tells whether a reload merges the fields of the table at index into the live table: a table without a metatable, a table that Varn marked as a JSON array or object, such as a decoded array, or a prototype whose `__index` is the table itself, such as a class of `haylen.class`. Any other table, such as an instance of a class, is an object whose identity a reload keeps.
    [[nodiscard]] static bool isMergeable(lua_State* L, int index);

    // Tells whether the value at index is a prototype, a table whose `__index` is the table itself, such as a class of `haylen.class`, whose methods belong to its instances.
    [[nodiscard]] static bool isPrototype(lua_State* L, int index);

    // Pushes the snapshot `{value, upvalues, globals, metatables}` of the module value and the tables of captured values by name and of written globals at the indices, where `metatables` maps each copied table to the copy of its metatable. The module value is copied whatever metatable it has, such as a table that a module lets others call, since a reload merges its fields. Every table it copies that no module claimed yet becomes a table of the module at `path` in the weak table at `creators`, so a later reload tells the tables of the module from the tables of other modules. When `keys` is not 0, the copies use the table that the table at that index maps a table key to in place of the key, such as the live table that a staging table of a reload merged into.
    static void push(lua_State* L, int value, int upvalues, int globals, int creators, std::string_view path, int keys);

    // Tells whether the live value still equals the value that a snapshot holds, comparing copied tables by their contents.
    [[nodiscard]] static bool equals(lua_State* L, int live, int base);

  private:
    static constexpr int kMaxDepth = 32;
    static constexpr int kMaxEntries = 20000;

    // Tells whether the metatable at index is one of the marks of the `json` module of Varn.
    [[nodiscard]] static bool isJsonMarker(lua_State* L, int metatable);

    // What a snapshot reads as it copies: the stack indices of the copies made so far, of the copies of the metatables, of the creators of the tables and of the live keys, or 0 without them, the module and the entries of tables of other modules that it still copies.
    struct Copying {
        int copies;
        int metatables;
        int creators;
        int keys;
        std::string_view path;
        int budget = kMaxEntries;
    };

    // Pushes a copy of the value at index, reusing the copies made so far for shared and cyclic tables. A table at depth 0 is copied also when it is not mergeable.
    static void copy(lua_State* L, int value, int depth, Copying& copying);
    static void copyMetatable(lua_State* L, int value, int result, int depth, Copying& copying);

    // Tells whether another module made the table at index.
    [[nodiscard]] static bool isForeign(lua_State* L, int index, const Copying& copying);
    static void claim(lua_State* L, int copies, int creators, std::string_view path);
    [[nodiscard]] static bool compare(lua_State* L, int live, int base, int visited, int depth, int& budget);
};

} // namespace haylen::lua::development
