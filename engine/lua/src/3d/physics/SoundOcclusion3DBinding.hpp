#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/SoundOcclusion3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::SoundOcclusion3D>> {
    static constexpr const char* kName = "haylen.SoundOcclusion3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::SoundOcclusion3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `SoundOcclusion3D` class of `haylen.physics3d`, which muffles the voices of `haylen.audio` that the bodies of a world hide from the listener.
class SoundOcclusion3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addSoundOcclusion` of `PhysicsWorld3D`, whose occlusions keep their world alive.
    static int addSoundOcclusion(lua_State* L);

  private:
    using ScriptedOcclusion = ScriptedHelper3D<haylen::physics3d::SoundOcclusion3D>;
    using Options = haylen::physics3d::SoundOcclusion3D::Options;

    static constexpr std::array<std::string_view, 4> kOcclusionFields{"direct", "reverb", "spread", "smoothing"};

    // Returns the occlusion at index 1, and raises an error once its world was destroyed.
    [[nodiscard]] static haylen::physics3d::SoundOcclusion3D& check(lua_State* L);

    static int addVoice(lua_State* L);
    static int removeVoice(lua_State* L);
    static int hasVoice(lua_State* L);
    static int getBlocked(lua_State* L);
    static int remove(lua_State* L);
    static int isValid(lua_State* L);
    static int getCount(lua_State* L);
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field, typename Value> static int setOption(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
    static int getIgnore(lua_State* L);
    static int setIgnore(lua_State* L);
};

} // namespace haylen::lua::physics3d
