#pragma once

#include "haylen/2d/graphics/Pointer2D.hpp"
#include "haylen/lua/Type.hpp"
#include "nodes/PointerBinding.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::Pointer2D> {
    static constexpr const char* kName = "haylen.Pointer2D";
    using Storage = haylen::graphics2d::Pointer2D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `Pointer2D` class of `haylen.graphics2d`, which hears the pointers over the nodes with a `pointer2d` component.
class Pointer2DBinding final : public lua::nodes::PointerBinding<Pointer2DBinding, haylen::graphics2d::Pointer2D> {
  public:
    static void install(lua_State* L);

  private:
    friend class lua::nodes::PointerBinding<Pointer2DBinding, haylen::graphics2d::Pointer2D>;

    // An event of 2D tells nothing besides what both dimensions share.
    static void setSpace(lua_State*, const haylen::graphics2d::Pointer2D::Event&) noexcept {}
};

} // namespace haylen::lua::graphics2d
