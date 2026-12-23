#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::lighting3d::LightProbes3D> {
    static constexpr const char* kName = "haylen.LightProbes3D";
    using Storage = haylen::lighting3d::LightProbes3D;
};

} // namespace haylen::lua

namespace haylen::lua::lighting3d {

// Installs the `LightProbes3D` class of `haylen.lighting3d`, the baked light of the probes of a grid, which `lighting3d.newLightProbes` makes.
class LightProbes3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes the probes of a grid with `newLightProbes({counts, harmonics, weights})`, whose harmonics are a list of `LightHarmonics3D` or a `FloatBuffer` with 27 numbers for each probe.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"counts", "harmonics", "weights"};

    // The numbers of a probe in a buffer, a color for each harmonic.
    static constexpr std::size_t kProbeNumbers = haylen::lighting3d::LightHarmonics3D::kCount * 3;

    [[nodiscard]] static std::vector<haylen::lighting3d::LightHarmonics3D> readHarmonics(lua_State* L, int index);
    static int getCounts(lua_State* L);
    static int getWeights(lua_State* L);

    // The numbers of every probe in a new buffer with `probes:harmonics()`, in the form that `newLightProbes` takes.
    static int getHarmonics(lua_State* L);

    // The light at a place of the grid with `probes:sample(place)`, from 0 to 1 along each axis.
    static int sample(lua_State* L);
};

} // namespace haylen::lua::lighting3d
