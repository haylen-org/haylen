#pragma once

#include <string_view>

#include "haylen/3d/nodes/BehaviorValue3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Moves the values of behavior graphs between C++ and Lua: a boolean, a number, a whole number, a `Vec2`, a `Vec3`, a `Vec4`, a `Mat3`, a `Mat4`, a list of the four numbers of a `float2x2` by columns, and the pointer of the object of a reference, such as `/nodes/3`, or nil for a reference to nothing.
class BehaviorValue3DConverter final {
  public:
    static void push(lua_State* L, const haylen::nodes3d::BehaviorValue3D& value);

    // Reads a value of the type at the index, where `what` names what takes it in the sentence of a wrong one, such as `The variable "speed"`. A vector of four numbers also takes a `Quat` and a `Color`, and a reference takes nil or an empty text for nothing. Throws `std::invalid_argument`.
    [[nodiscard]] static haylen::nodes3d::BehaviorValue3D read(lua_State* L, int index, haylen::nodes3d::BehaviorValue3D::Type type, std::string_view what);

  private:
    [[nodiscard]] static std::string_view describe(haylen::nodes3d::BehaviorValue3D::Type type) noexcept;
    [[noreturn]] static void refuse(haylen::nodes3d::BehaviorValue3D::Type type, std::string_view what);
    [[nodiscard]] static haylen::nodes3d::BehaviorValue3D readVec4(lua_State* L, int index, std::string_view what);
    [[nodiscard]] static haylen::nodes3d::BehaviorValue3D readMatrix2(lua_State* L, int index, std::string_view what);
    [[nodiscard]] static haylen::nodes3d::BehaviorValue3D readReference(lua_State* L, int index, std::string_view what);
};

} // namespace haylen::lua::graphics3d
