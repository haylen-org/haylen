#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MetaballMesh3D.hpp"
#include "haylen/3d/procedural/Metaballs3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::core {
class Engine;
class JobSystem;
} // namespace haylen::core

namespace haylen::lua::procedural3d {

// Installs the `MetaballMesh3D` class of `haylen.procedural3d` and the functions that melt balls into one surface.
class Metaballs3DBinding final {
  public:
    // A mesh with the balls of its last update, whose memory the next one takes again.
    struct Held {
        Held(haylen::core::Engine& engine, const haylen::graphics3d::MetaballMesh3D::Options& options);

        haylen::graphics3d::MetaballMesh3D mesh;
        std::vector<haylen::procedural3d::Metaballs3D::Ball> balls;
    };

    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kSurfaceFields{"box", "spacing", "reach"};
    static constexpr std::array<std::string_view, 2> kMeshFields{"maxTriangles", "compute"};
    static constexpr std::array<std::string_view, 4> kBallFields{"position", "radius", "strength", "color"};

    // The numbers of a ball in a float buffer: its position, its radius, its strength and the red, green and blue of its color.
    static constexpr std::size_t kBallNumbers = 8;

    [[nodiscard]] static haylen::procedural3d::Metaballs3D::Options readSurface(const lua::Options& fields);

    // Reads the balls of a list or a float buffer at the index in place of what the vector holds.
    static void readBalls(lua_State* L, int index, std::vector<haylen::procedural3d::Metaballs3D::Ball>& balls);
    static void readBall(lua_State* L, haylen::procedural3d::Metaballs3D::Ball& ball);
    static void readNumbers(std::span<const float> numbers, std::vector<haylen::procedural3d::Metaballs3D::Ball>& balls);
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::MeshData3D> build(haylen::procedural3d::Metaballs3D& surface, std::span<const haylen::procedural3d::Metaballs3D::Ball> balls, haylen::core::JobSystem& jobs);

    static int newMetaballMesh(lua_State* L);
    static int metaballs(lua_State* L);
    static int metaballsAsync(lua_State* L);
    static int update(lua_State* L);
    static int getMesh(lua_State* L);
    static int getMaxTriangles(lua_State* L);
    static int isComputed(lua_State* L);
};

} // namespace haylen::lua::procedural3d

namespace haylen::lua {

template <> struct Type<procedural3d::Metaballs3DBinding::Held> {
    static constexpr const char* kName = "haylen.MetaballMesh3D";
    using Storage = std::shared_ptr<procedural3d::Metaballs3DBinding::Held>;
};

} // namespace haylen::lua
