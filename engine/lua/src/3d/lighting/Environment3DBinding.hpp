#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::lighting3d::Environment3D> {
    static constexpr const char* kName = "haylen.Environment3D";
    using Storage = haylen::lighting3d::Environment3D;
};

} // namespace haylen::lua

namespace haylen::lua::lighting3d {

// Installs `haylen.lighting3d` with its `Environment3D` class, whose properties are its options, and every handle of one environment sees what another one sets.
class Environment3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);

    static constexpr std::array<std::string_view, 21> kFields{"sky", "color", "texture", "faces", "gradient", "atmosphere", "clouds", "shader", "values", "lightInterval", "starIntensity", "intensity", "rotation", "ambient", "ambientColor", "groundColor", "ambientHarmonics", "ambientIntensity", "reflectionIntensity", "background", "resolution"};
    static constexpr std::array<std::string_view, 3> kGradientFields{"zenithColor", "horizonColor", "groundColor"};
    static constexpr std::array<std::string_view, 17> kAtmosphereFields{"airDensity", "hazeDensity", "ozoneDensity", "airScattering", "airHeight", "hazeScattering", "hazeAbsorption", "hazeHeight", "hazeAnisotropy", "ozoneAbsorption", "groundColor", "planetRadius", "thickness", "seaLevel", "dimsLights", "moonPhases", "aerialPerspective"};
    static constexpr const char* kCloudsList = "The clouds of an environment need a list of one or two layers, each a table of its options.";
    static constexpr std::array<std::string_view, 9> kCloudFields{"coverage", "density", "height", "size", "wind", "color", "shadow", "thickness", "erosion"};
    static constexpr std::array<std::string_view, 4> kBackgroundFields{"blur", "intensity", "rotation", "ground"};
    static constexpr std::array<std::string_view, 3> kGroundFields{"center", "radius", "height"};

    // Creates an environment with `newEnvironment([options])`, whose options are the properties of an environment.
    static int create(lua_State* L);

    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);

    // The texture of a panorama or a cube sky, which reads `nil` for an environment without one and takes it away when set to `nil`.
    static int getTexture(lua_State* L);
    static int setTexture(lua_State* L);

    // The six textures of a sky of faces, a list in the order +X, -X, +Y, -Y, +Z and -Z, which reads `nil` for an environment without them and takes them away when set to `nil`.
    static int getFaces(lua_State* L);
    static int setFaces(lua_State* L);

    // The shader of a sky of a shader, which reads `nil` for an environment without one and takes it away with its values when set to `nil`, and the value of a uniform or a texture of it by name.
    static int getShader(lua_State* L);
    static int setShader(lua_State* L);
    static int getValue(lua_State* L);
    static int setValue(lua_State* L);

    // The nine ambient harmonics, a list of `Vec3` in the order of their bands.
    static int getAmbientHarmonics(lua_State* L);
    static int setAmbientHarmonics(lua_State* L);
    [[nodiscard]] static std::array<haylen::math::Vec3, 9> readHarmonics(lua_State* L, int index);

    // The gradient, the atmosphere and the background read as tables, and a table sets them with the defaults for what it leaves out.
    static int getGradient(lua_State* L);
    static int setGradient(lua_State* L);
    static int getAtmosphere(lua_State* L);
    static int setAtmosphere(lua_State* L);
    static int getBackground(lua_State* L);
    static int setBackground(lua_State* L);

    // The layers of clouds, a list of at most two tables, which reads `nil` for a sky without clouds and takes them away when set to `nil`.
    static int getClouds(lua_State* L);
    static int setClouds(lua_State* L);

    static void pushGradient(lua_State* L, const haylen::lighting3d::Environment3D::Gradient& gradient);
    static void pushAtmosphere(lua_State* L, const haylen::lighting3d::Environment3D::Atmosphere& atmosphere);
    static void pushBackground(lua_State* L, const haylen::lighting3d::Environment3D::Background& background);
    [[nodiscard]] static std::array<haylen::graphics::Texture, 6> readFaces(lua_State* L, int index);
    static void readValues(lua_State* L, int index, haylen::lighting3d::Environment3D::Options& options);
    [[nodiscard]] static haylen::lighting3d::Environment3D::Gradient readGradient(lua_State* L, int index);
    [[nodiscard]] static haylen::lighting3d::Environment3D::Atmosphere readAtmosphere(lua_State* L, int index);
    [[nodiscard]] static std::array<std::optional<haylen::lighting3d::Environment3D::CloudLayer>, haylen::lighting3d::Environment3D::kMaxCloudLayers> readClouds(lua_State* L, int index);
    [[nodiscard]] static haylen::lighting3d::Environment3D::Background readBackground(lua_State* L, int index);
};

} // namespace haylen::lua::lighting3d
