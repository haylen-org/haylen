#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Obb3D.hpp"

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Water3D> {
    static constexpr const char* kName = "haylen.Water3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Water3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Water3D` class, the water of a render world that `world:addWater` makes: its waves or the sea of a wind, what pushes it with its wake, its current and the boxes that keep it out.
class Water3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds water to the world at index 1 with `world:addWater(options)`.
    static int addWater(lua_State* L);

  private:
    using Pusher = haylen::graphics3d::Water3D::Pusher;

    static constexpr std::array<std::string_view, 23> kFields{"material", "waves", "spectrum", "time", "origin", "pushers", "exclusions", "detailSize", "foamLife", "flow", "wakeSize", "wakeArea", "wakeLife", "wakeCenter", "level", "reflections", "reflectionScale", "reflectionLayers", "caustics", "causticsSize", "causticsArea", "causticsDepth", "underwater"};
    static constexpr std::array<std::string_view, 5> kFlowFields{"velocity", "map", "columns", "center", "size"};
    static constexpr std::array<std::string_view, 3> kPusherFields{"center", "radius", "depth"};

    // Read the lists at the index, tables `{center, radius, depth}` and `Obb3D` boxes.
    [[nodiscard]] static std::vector<Pusher> readPushers(lua_State* L, int index);
    [[nodiscard]] static std::vector<haylen::math::Obb3D> readExclusions(lua_State* L, int index);

    // Reads a current at the index, a table `{velocity, map, columns, center, size}` whose map is a list or a float buffer of two numbers for each place.
    [[nodiscard]] static haylen::graphics3d::Water3D::Flow readFlow(lua_State* L, int index);

    // Pushes an option of the water that a value of Lua holds as it is.
    template <auto Member> static int getOption(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<haylen::graphics3d::Water3D>(L, 1).getOptions().*Member);
        return 1;
    }

    static int getMaterial(lua_State* L);
    static int getWaves(lua_State* L);
    static int setWaves(lua_State* L);
    static int getSpectrum(lua_State* L);
    static int setSpectrum(lua_State* L);
    static int setTime(lua_State* L);
    static int setOrigin(lua_State* L);
    static int getPushers(lua_State* L);
    static int setPushers(lua_State* L);
    static int getExclusions(lua_State* L);
    static int setExclusions(lua_State* L);
    static int getFlow(lua_State* L);
    static int setFlow(lua_State* L);
    static int setWakeCenter(lua_State* L);
    static int setLevel(lua_State* L);
    static int setReflections(lua_State* L);
    static int setCaustics(lua_State* L);
    static int setUnderwater(lua_State* L);
    static int getDetailHeight(lua_State* L);
    static int support(lua_State* L);
};

} // namespace haylen::lua::graphics3d
