#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::VolumeData3D> {
    static constexpr const char* kName = "haylen.VolumeData3D";
    using Storage = std::shared_ptr<haylen::graphics3d::VolumeData3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `VolumeData3D` class of `haylen.graphics3d`, the values of a volume, which `graphics3d.newVolumeData` makes, the asset type `volume3d` loads and volumes draw.
class VolumeData3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes values with `newVolumeData({width, height, depth, values, bytes})`, and on a worker with `newVolumeDataAsync(values, {owner, cancel})`.
    static int create(lua_State* L);
    static int createAsync(lua_State* L);

    static void push(lua_State* L, const std::shared_ptr<haylen::graphics3d::VolumeData3D>& data);

  private:
    using VolumeData3D = haylen::graphics3d::VolumeData3D;

    static constexpr std::array<std::string_view, 5> kFields{"width", "height", "depth", "values", "bytes"};
    static constexpr std::array<std::string_view, 7> kRegionFields{"x", "y", "z", "width", "height", "depth", "values"};

    // What the data keeps, read from Lua before a worker takes it.
    struct Source {
        VolumeData3D::Size size{};
        std::variant<std::vector<float>, std::vector<std::uint8_t>> values{};
    };

    [[nodiscard]] static Source readSource(lua_State* L);
    [[nodiscard]] static std::shared_ptr<VolumeData3D> make(const Source& source);

    // Changes a box of values with `data:update({x, y, z, width, height, depth, values})`.
    static int update(lua_State* L);

    // The values from a place to the end of a side, or the whole side for a place outside it, which the data refuses.
    [[nodiscard]] static int getRest(int first, int side) noexcept;
    static int sample(lua_State* L);
    static int getWidth(lua_State* L);
    static int getHeight(lua_State* L);
    static int getDepth(lua_State* L);
    static int getFormat(lua_State* L);
    static int getRange(lua_State* L);
};

} // namespace haylen::lua::graphics3d
