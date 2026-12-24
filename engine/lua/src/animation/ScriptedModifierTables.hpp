#pragma once

#include <lua.hpp>

#include <memory>
#include <string>

#include "haylen/core/JsonReader.hpp"
#include "haylen/lua/Reference.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::animation {

// The tables of the skeleton modifiers of one kind that a script added, in 2D or in 3D, which the function of the kind makes from their descriptions. It keeps each table by its number until its modifier goes, and calls the functions `apply`, `reset` and `moving` of the tables.
class ScriptedModifierTables final {
  public:
    ScriptedModifierTables(lua_State* L, std::string kindName, std::shared_ptr<lua::Owners::Function> factory);

    // Calls the function of the kind with the description as a table and keeps the table it returns, which needs the function `apply` and may hold the functions `reset` and `moving`, and returns its number. Throws `std::invalid_argument` for a result of another shape, and `core::AppError` as the function fails.
    [[nodiscard]] lua_Integer make(const haylen::core::JsonReader& description);

    // Calls `apply` of the table of the modifier with the pose, a value that the kind lends the function.
    void apply(lua_Integer modifier, const lua::Reference& pose) const;

    // Calls `moving` of the table of the modifier, or answers `false` without one.
    [[nodiscard]] bool isMoving(lua_Integer modifier) const;

    // Calls `reset` of the table of the modifier when it has one.
    void reset(lua_Integer modifier) const;

    // Lets the table of a modifier that went go.
    void forget(lua_Integer modifier) const noexcept;

  private:
    // Pushes the function of the field of the table of the modifier and returns `true`, or pushes nothing and returns `false` without one.
    [[nodiscard]] bool pushFunction(lua_Integer modifier, const char* field) const;

    // Checks that the field of the table at index holds a function, or nothing when it is optional.
    void checkFunction(int table, const char* field, bool required) const;

    std::string name;
    lua_State* main;
    std::shared_ptr<lua::Owners::Function> function;
    lua::Reference tables;
    lua_Integer count = 0;
};

} // namespace haylen::lua::animation
