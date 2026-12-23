#pragma once

#include <memory>

#include "haylen/3d/graphics/ModelSounds3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ModelSounds3D> {
    static constexpr const char* kName = "haylen.ModelSounds3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ModelSounds3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ModelSounds3D` class of `haylen.graphics3d`, the sounds that one copy of a model plays, which `graphics3d.modelSounds` returns.
class ModelSounds3DBinding final {
  public:
    static void install(lua_State* L);
    static void push(lua_State* L, std::shared_ptr<haylen::graphics3d::ModelSounds3D> sounds);

  private:
    static int getSources(lua_State* L);
    static int play(lua_State* L);
    static int pause(lua_State* L);
    static int stop(lua_State* L);
    static int getState(lua_State* L);
    static int getGain(lua_State* L);
    static int setGain(lua_State* L);
    static int getVolume(lua_State* L);
    static int setVolume(lua_State* L);
    static int getBus(lua_State* L);
    static int setBus(lua_State* L);
};

} // namespace haylen::lua::graphics3d
