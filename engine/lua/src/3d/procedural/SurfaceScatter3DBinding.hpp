#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/SurfaceScatter3D.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::procedural3d {

// Installs the functions of `haylen.procedural3d` that place things over the surface of a mesh or of a ground.
class SurfaceScatter3DBinding final {
  public:
    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 21> kFields{"mesh", "ground", "method", "density", "spacing", "maximumSpacing", "attempts", "mask", "densityMap", "exclude", "weights", "biome", "layers", "maxSlope", "minScale", "maxScale", "alignToNormal", "offset", "regionSize", "seed", "random"};
    static constexpr std::array<std::string_view, 5> kGroundFields{"heights", "width", "depth", "spacing", "origin"};
    static constexpr std::array<std::string_view, 3> kLayerFields{"minimum", "maximum", "weights"};
    static constexpr std::array<std::string_view, 2> kNoiseFields{"seed", "frequency"};

    // What a scatter reads, which a job keeps for itself.
    struct Work {
        std::vector<haylen::math::Vec3> positions{};
        std::vector<haylen::math::Vec3> normals{};
        std::vector<std::uint32_t> indices{};
        std::vector<float> heights{};
        bool isGround = false;
        int width = 0;
        int depth = 0;
        float spacing = 1.0F;
        haylen::math::Vec3 origin{};
        std::vector<float> mask{};
        float regionSize = 0.0F;
        haylen::procedural3d::SurfaceScatter3D::Options options{};
    };

    // The copies of one type, as a batch of a render world takes them.
    struct Batch {
        lua_Integer type = 0;
        std::shared_ptr<haylen::core::FloatBuffer> copies{};
    };

    [[nodiscard]] static Work readWork(lua_State* L, bool isAsync);
    static void readSurface(lua_State* L, const lua::Options& fields, Work& work);
    static void readLayers(lua_State* L, const lua::Options& fields, Work& work);
    static void readExclusions(lua_State* L, const lua::Options& fields, Work& work);

    // Reads a noise table, or a function of the point outside of asynchronous calls, which stays on the stack for the call.
    [[nodiscard]] static std::function<float(haylen::math::Vec3)> readMap(lua_State* L, const lua::Options& fields, const char* field, bool isAsync, bool isShare);

    [[nodiscard]] static std::vector<Batch> place(const Work& work, haylen::math::Random& random);
    static void pushBatches(lua_State* L, const std::vector<Batch>& batches);

    static int scatter(lua_State* L);
    static int scatterAsync(lua_State* L);
};

} // namespace haylen::lua::procedural3d
