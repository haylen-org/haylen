#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/math/Mat4.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

// A source of picks that a script adds with `graphics3d.addPickSource`, whose function `place` tells where an instance stands and whose function `move` takes another place for it. A source without `move` moves nothing.
class ScriptedPickSource3D final : public haylen::graphics3d::Renderer3D::PickSource {
  public:
    // Reads the functions of the table at the index, which the owner at its index keeps, or 0 for none.
    ScriptedPickSource3D(lua_State* L, int index, int owner, std::string_view name);

    bool place(const haylen::graphics3d::RenderWorld3D& world, haylen::graphics3d::MeshInstance3D instance, haylen::debug::Picking::Placement3D& placement) const override;
    void move(haylen::graphics3d::RenderWorld3D& world, haylen::graphics3d::MeshInstance3D instance, const haylen::math::Mat4& transform) const override;

  private:
    static constexpr std::array<std::string_view, 2> kSourceFields{"place", "move"};
    static constexpr std::array<std::string_view, 2> kPlacementFields{"transform", "parent"};

    // Pushes the function and the instance and returns `true`, or pushes nothing and returns `false` once the owner of the function ended or for a world that no script draws.
    [[nodiscard]] static bool pushCall(lua_State* L, const lua::Owners::Function& function, const haylen::graphics3d::RenderWorld3D& world, haylen::graphics3d::MeshInstance3D instance);
    void readPlacement(lua_State* L, haylen::debug::Picking::Placement3D& placement) const;

    std::string source;
    lua_State* main;
    std::shared_ptr<lua::Owners::Function> placeFunction;
    std::shared_ptr<lua::Owners::Function> moveFunction;
};

} // namespace haylen::lua::graphics3d
