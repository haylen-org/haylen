#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/2d/procedural/Placement2D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::lua::procedural2d {

// Adds `place` and `placeAsync` to `haylen.procedural2d`, which place counts of entities of several kinds by the shapes they occupy, with the kinds counted from 1.
class Placement2DBinding final {
  public:
    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kFields{"area", "kinds", "forbidden", "order", "attempts", "seed", "random"};
    static constexpr std::array<std::string_view, 5> kKindFields{"count", "shape", "spacing", "margin", "rotate"};
    static constexpr std::array<std::string_view, 7> kShapeFields{"kind", "center", "radius", "width", "height", "points", "rotation"};

    [[nodiscard]] static haylen::procedural2d::Placement2D::Options readOptions(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural2d::Placement2D::Shape readShape(lua_State* L, int index);

    // Pushes `{entities = {{kind, x, y, rotation}, ...}, missing = {count of each kind}}`.
    static void pushResult(lua_State* L, const haylen::procedural2d::Placement2D::Result& result);

    static int place(lua_State* L);
    static int placeAsync(lua_State* L);
};

} // namespace haylen::lua::procedural2d
