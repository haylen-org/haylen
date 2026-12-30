#pragma once

#include <lua.hpp>

#include <array>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::physics3d {

// Installs the `CollisionShape3D` class of `haylen.physics3d` and the functions of the module that make shapes, with an asynchronous version of each heavy one that builds on the task pool. Vertices, triangles and samples count from one like a Lua array.
class CollisionShape3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions that make shapes on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Pushes a shape as a `CollisionShape3D`.
    static void push(lua_State* L, std::shared_ptr<const haylen::physics3d::CollisionShape3D> shape);

    // Returns the shape of the `CollisionShape3D` at the stack index.
    [[nodiscard]] static const std::shared_ptr<const haylen::physics3d::CollisionShape3D>& check(lua_State* L, int index);

    // Reads the heights, the count of samples and the options of `newHeightField` from the first index on, where `extra` names the other keys the options may hold.
    [[nodiscard]] static haylen::physics3d::CollisionShape3D::HeightField readHeightField(lua_State* L, std::initializer_list<lua::Table::FieldNames> extra);

  private:
    static constexpr std::array<std::string_view, 1> kDensityFields{"density"};
    static constexpr std::array<std::string_view, 2> kRoundedFields{"density", "convexRadius"};
    static constexpr std::array<std::string_view, 3> kHeightFieldFields{"scale", "offset", "holes"};
    static constexpr std::array<std::string_view, 1> kPlaneFields{"halfExtent"};
    static constexpr std::array<std::string_view, 1> kCompoundFields{"mutable"};
    static constexpr std::array<std::string_view, 3> kChildFields{"shape", "position", "rotation"};

    // Reads the density and, for a shape with edges to round, the convex radius of the options at the stack index into the settings of the geometry, where `extra` names the other keys the options may hold.
    template <typename Geometry> [[nodiscard]] static haylen::physics3d::CollisionShape3D::Settings readSettings(lua_State* L, int options, Geometry geometry, std::span<const std::string_view> extra = {});

    // Returns the place in the file of the node table at index, a node of the glTF document at index 1.
    [[nodiscard]] static std::size_t readGltfNode(lua_State* L, int index);
    [[nodiscard]] static haylen::physics3d::CollisionShape3D::Settings readHull(lua_State* L, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::physics3d::CollisionShape3D::Settings readMesh(lua_State* L, std::span<const std::string_view> extra);

    // Returns the stack index of the options of a hull or a mesh, which follow the arguments of its form.
    [[nodiscard]] static int findHullOptions(lua_State* L);
    [[nodiscard]] static int findMeshOptions(lua_State* L);
    [[nodiscard]] static std::vector<haylen::physics3d::CollisionShape3D::Child> readChildren(lua_State* L, int index);
    [[nodiscard]] static std::vector<float> readHeights(lua_State* L, int index);
    [[nodiscard]] static std::vector<std::uint32_t> readHoles(lua_State* L, int index, std::size_t samples);

    // Makes the shape now with the backend and pushes it, or makes it on the task pool with the backend that the options at index name and pushes a promise of it, which the `owner` and the `cancel` of those options give up, under the name of the function.
    static int make(lua_State* L, const haylen::physics3d::CollisionShape3D::Settings& settings, const std::shared_ptr<haylen::physics3d::Backend3D>& backend);
    static int makeAsync(lua_State* L, haylen::physics3d::CollisionShape3D::Settings settings, int options, std::string_view function);

    static int newSphere(lua_State* L);
    static int newBox(lua_State* L);
    static int newCapsule(lua_State* L);
    static int newTaperedCapsule(lua_State* L);
    static int newCylinder(lua_State* L);
    static int newTaperedCylinder(lua_State* L);
    static int newConvexHull(lua_State* L);
    static int newConvexHullAsync(lua_State* L);
    static int newMesh(lua_State* L);
    static int newMeshAsync(lua_State* L);
    static int newHeightField(lua_State* L);
    static int newHeightFieldAsync(lua_State* L);
    static int newPlane(lua_State* L);
    static int newCompound(lua_State* L);
    static int newScaled(lua_State* L);
    static int newOffsetCenterOfMass(lua_State* L);

    static int getKind(lua_State* L);
    static int getBackend(lua_State* L);
    static int getBounds(lua_State* L);
    static int getCenterOfMass(lua_State* L);
    static int getVolume(lua_State* L);
    static int getMass(lua_State* L);
    static int isSolid(lua_State* L);
    static int readTriangles(lua_State* L);
    static int readGeometry(lua_State* L);

    // Sets a field of the table at the top of the stack.
    template <typename T> static void setField(lua_State* L, const char* name, const T& value);

    // Pushes numbers and points as float buffers, a list of children and the fields of each kind of geometry into the table at the top of the stack.
    static void pushFloats(lua_State* L, std::span<const float> values);
    static void pushPoints(lua_State* L, const std::vector<haylen::math::Vec3>& points);
    static void pushChildren(lua_State* L, const std::vector<haylen::physics3d::CollisionShape3D::Child>& children);
    static void pushHeightField(lua_State* L, const haylen::physics3d::CollisionShape3D::HeightField& field);
};

} // namespace haylen::lua::physics3d
