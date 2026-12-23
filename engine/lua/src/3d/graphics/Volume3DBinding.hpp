#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Volume3D> {
    static constexpr const char* kName = "haylen.Volume3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Volume3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Volume3D` class of `haylen.graphics3d`, whose properties are the options that `world:addVolume` takes. A volume keeps its render world alive.
class Volume3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a volume to the render world with `world:addVolume(options)`.
    static int addVolume(lua_State* L);

    // Shows data in a `volume3d` component with `graphics3d.setVolumeData(component, data)`.
    static int setComponentData(lua_State* L);

  private:
    using Volume3D = haylen::graphics3d::Volume3D;

    static constexpr std::array<std::string_view, 20> kFields{"data", "size", "transfer", "window", "density", "color", "emission", "noise", "crop", "stepSize", "maxSteps", "lit", "toneMapped", "fog", "renderOrder", "layers", "receivesShadows", "visible", "pickable", "transform"};
    static constexpr std::array<std::string_view, 2> kPointFields{"value", "color"};
    static constexpr std::array<std::string_view, 6> kNoiseFields{"amount", "frequency", "speed", "octaves", "gain", "seed"};

    [[nodiscard]] static std::vector<Volume3D::TransferPoint> readTransfer(lua_State* L, int index);
    [[nodiscard]] static Volume3D::Noise readNoise(lua_State* L, int index);

    static int getData(lua_State* L);
    static int setData(lua_State* L);
    static int getSize(lua_State* L);
    static int setSize(lua_State* L);
    static int getTransfer(lua_State* L);
    static int setTransfer(lua_State* L);
    static int getWindow(lua_State* L);
    static int setWindow(lua_State* L);
    static int getDensity(lua_State* L);
    static int setDensity(lua_State* L);
    static int getCrop(lua_State* L);
    static int setCrop(lua_State* L);
    static int getNoise(lua_State* L);
    static int setNoise(lua_State* L);

    // Returns how each part of a volume that no device draws as it is shows with `volume:support()`.
    static int support(lua_State* L);
};

} // namespace haylen::lua::graphics3d
