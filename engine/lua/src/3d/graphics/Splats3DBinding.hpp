#pragma once

#include <array>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <lua.hpp>

#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Splats3D> {
    static constexpr const char* kName = "haylen.Splats3D";
    using Storage = haylen::graphics3d::Splats3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Splats3D` class of `haylen.graphics3d`, a cloud of gaussian splats on the GPU, which `graphics3d.newSplats` and the asset type `splats3d` make and the clouds of models hold, and which an instance of a render world or a mesh component draws.
class Splats3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a cloud from the table of its splats with `newSplats(splats, options)`, whose options take the `label` of its images.
    static int create(lua_State* L);

    // Gives a mesh component a cloud with `setSplats(component, splats)`, and reads the cloud of a mesh component with `splats(component)`, or `nil`.
    static int setSplats(lua_State* L);
    static int getSplats(lua_State* L);

    // Pushes a cloud, or `false` for none, as the lists of the clouds of a model hold them.
    static void push(lua_State* L, const std::optional<haylen::graphics3d::Splats3D>& splats);
    static void pushAsset(lua_State* L, const haylen::graphics3d::Splats3D& splats);

  private:
    static constexpr std::array<std::string_view, 7> kDataFields{"positions", "rotations", "scales", "opacities", "degree", "harmonics", "colorSpace"};
    static constexpr std::array<std::string_view, 1> kOptionFields{"label"};

    static int getCount(lua_State* L);
    static int getDegree(lua_State* L);
    static int getColorSpace(lua_State* L);
    static int getBounds(lua_State* L);
    static int getMesh(lua_State* L);
    static int getMaterial(lua_State* L);

    // A list holds one value for each splat, and bytes hold the floats of every splat one after another.
    template <typename T> static void readValues(lua_State* L, int index, const char* field, std::vector<T>& values) {
        lua_getfield(L, index, field);
        if (lua_istable(L, -1)) {
            lua::Stack::readInto(L, lua_gettop(L), values);
        } else if (!lua_isnil(L, -1)) {
            const std::string_view bytes = lua::TypeConverter::readBytes(L, lua_gettop(L));
            checkBytes(field, bytes.size(), sizeof(T));
            values.resize(bytes.size() / sizeof(T));
            std::memcpy(values.data(), bytes.data(), bytes.size());
        }

        lua_pop(L, 1);
    }

    static void checkBytes(const char* field, std::size_t size, std::size_t valueSize);
};

} // namespace haylen::lua::graphics3d
