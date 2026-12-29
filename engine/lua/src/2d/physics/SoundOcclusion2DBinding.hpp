#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "2d/physics/Owner2DBinding.hpp"
#include "haylen/2d/physics/SoundOcclusion2D.hpp"
#include "haylen/lua/Type.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::SoundOcclusion2D>> {
    static constexpr const char* kName = "haylen.SoundOcclusion2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::SoundOcclusion2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

// Installs the `SoundOcclusion2D` class of `haylen.physics2d`, which muffles the voices of `haylen.audio` that the bodies of a world hide from the listener.
class SoundOcclusion2DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addSoundOcclusion` of `PhysicsWorld2D`, whose occlusions keep their world alive.
    static int addSoundOcclusion(lua_State* L);

  private:
    using Owned = Owner2DBinding<haylen::physics2d::SoundOcclusion2D>;
    using Options = haylen::physics2d::SoundOcclusion2D::Options;

    static constexpr std::array<std::string_view, 4> kOcclusionFields{"direct", "reverb", "spread", "smoothing"};

    // Returns the occlusion at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static haylen::physics2d::SoundOcclusion2D& check(lua_State* L);

    static int addVoice(lua_State* L);
    static int removeVoice(lua_State* L);
    static int hasVoice(lua_State* L);
    static int getBlocked(lua_State* L);
    static int getCount(lua_State* L);
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field, typename Value> static int setOption(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
    static int getIgnore(lua_State* L);
    static int setIgnore(lua_State* L);
};

} // namespace haylen::lua::physics2d
