#pragma once

#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/lua/Type.hpp"
#include "nodes/PointerBinding.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Pointer3D> {
    static constexpr const char* kName = "haylen.Pointer3D";
    using Storage = haylen::graphics3d::Pointer3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Pointer3D` class of `haylen.graphics3d`, which hears the pointers over the nodes with a `pointer3d` component.
class Pointer3DBinding final : public lua::nodes::PointerBinding<Pointer3DBinding, haylen::graphics3d::Pointer3D> {
  public:
    static void install(lua_State* L);

  private:
    friend class lua::nodes::PointerBinding<Pointer3DBinding, haylen::graphics3d::Pointer3D>;

    // Sets the ray of an event and the fields of its hit, which stand beside its own.
    static void setSpace(lua_State* L, const haylen::graphics3d::Pointer3D::Event& event);
};

} // namespace haylen::lua::graphics3d
