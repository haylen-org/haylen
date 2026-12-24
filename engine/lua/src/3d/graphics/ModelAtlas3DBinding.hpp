#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/ModelAtlas3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ModelAtlas3D> {
    static constexpr const char* kName = "haylen.ModelAtlas3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ModelAtlas3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ModelAtlas3D` class of `haylen.graphics3d`, an atlas that draws models of 3D as pictures for sprites.
class ModelAtlas3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes an atlas with `newModelAtlas({unitsPerMeter, pitch, yaw, resolution, pageSize, shadows, samples, toneMapping, exposure, owner})`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 10> kFields{"unitsPerMeter", "pitch", "yaw", "resolution", "pageSize", "shadows", "samples", "toneMapping", "exposure", "owner"};
    static constexpr std::array<std::string_view, 3> kModelFields{"width", "height", "scale"};

    static int addModel(lua_State* L);
    static int destroy(lua_State* L);
    static int getOptions(lua_State* L);
    static int getRenderWorld(lua_State* L);
    static int getSun(lua_State* L);
    static int getAmbient(lua_State* L);

    // Pushes the light under the name, which the atlas at 1 keeps, so every read returns the same value.
    static void pushLight(lua_State* L, const char* name, haylen::graphics3d::LightInstance3D light);
    static int isCastingShadows(lua_State* L);
    static int isPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int getModelCount(lua_State* L);
    static int getPageCount(lua_State* L);
};

} // namespace haylen::lua::graphics3d
