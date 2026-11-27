#pragma once

#include <lua.hpp>

#include <optional>
#include <string_view>

#include "haylen/3d/physics/CharacterGround3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::CharacterGround3D::State> {
    static std::optional<haylen::physics3d::CharacterGround3D::State> fromName(std::string_view name) {
        return haylen::physics3d::CharacterGround3D::stateFromName(name);
    }
    static std::string_view name(haylen::physics3d::CharacterGround3D::State value) {
        return haylen::physics3d::CharacterGround3D::stateName(value);
    }
};

} // namespace haylen::core

namespace haylen::lua::physics3d {

// The ground tables of the virtual and the rigid characters of `haylen.physics3d`, which read alike.
class CharacterGround3DBinding final {
  public:
    // Pushes `{state, position, normal, velocity, body}`, where `body` is `nil` without a body under the character, with the bodies of the world object at the index.
    static void push(lua_State* L, int worldIndex, const haylen::physics3d::CharacterGround3D& ground);
};

} // namespace haylen::lua::physics3d
