#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::lua::physics3d {

// A soft body held by Lua, which keeps its world alive, with the storage that its moves and skins reuse. Its user value is the Lua world object.
struct ScriptedSoftBody {
    std::shared_ptr<haylen::physics3d::World> world;
    haylen::physics3d::SoftBody3D softBody;
    std::vector<std::uint32_t> vertices{};
    std::vector<float> targets{};
    std::vector<haylen::math::Mat4> matrices{};
};

} // namespace haylen::lua::physics3d

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedSoftBody> {
    static constexpr const char* name = "haylen.SoftBody3D";
    using Storage = lua::physics3d::ScriptedSoftBody;
};

template <> struct Type<const haylen::physics3d::SoftBodyShape3D> {
    static constexpr const char* name = "haylen.SoftBodyShape3D";
    using Storage = std::shared_ptr<const haylen::physics3d::SoftBodyShape3D>;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::SoftBodyShape3D::Bend> {
    static std::optional<haylen::physics3d::SoftBodyShape3D::Bend> fromName(std::string_view name) {
        return haylen::physics3d::SoftBodyShape3D::bendFromName(name);
    }
    static std::string_view name(haylen::physics3d::SoftBodyShape3D::Bend value) {
        return haylen::physics3d::SoftBodyShape3D::bendName(value);
    }
};

template <> struct EnumNames<haylen::physics3d::SoftBodyShape3D::Tether> {
    static std::optional<haylen::physics3d::SoftBodyShape3D::Tether> fromName(std::string_view name) {
        return haylen::physics3d::SoftBodyShape3D::tetherFromName(name);
    }
    static std::string_view name(haylen::physics3d::SoftBodyShape3D::Tether value) {
        return haylen::physics3d::SoftBodyShape3D::tetherName(value);
    }
};

template <> struct EnumNames<haylen::physics3d::SoftBodyShape3D::Cloth::Pin> {
    static std::optional<haylen::physics3d::SoftBodyShape3D::Cloth::Pin> fromName(std::string_view name) {
        return haylen::physics3d::SoftBodyShape3D::pinFromName(name);
    }
    static std::string_view name(haylen::physics3d::SoftBodyShape3D::Cloth::Pin value) {
        return haylen::physics3d::SoftBodyShape3D::pinName(value);
    }
};

} // namespace haylen::core

namespace haylen::lua::physics3d {

// Installs the `SoftBodyShape3D` and `SoftBody3D` classes of `haylen.physics3d`, the functions that make templates of cloth, ropes, soft boxes, balloons and meshes, and the method `world:addSoftBody`. Vertices count from one like a Lua array, and every bulk read and write moves three floats for each vertex through a float buffer.
class SoftBody3DBinding final {
  public:
    static void install(lua_State* L);
    static void addFunctions(lua_State* L);

    // Adds a soft body with `world:addSoftBody(options)`.
    static int addSoftBody(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 8> kTemplateFields{"mass", "stretchCompliance", "shearCompliance", "bend", "bendCompliance", "volumeCompliance", "tether", "tetherStretch"};
    static constexpr std::array<std::string_view, 5> kClothFields{"width", "height", "columns", "rows", "pin"};
    static constexpr std::array<std::string_view, 5> kRopeFields{"start", "end", "segments", "pinStart", "pinEnd"};
    static constexpr std::array<std::string_view, 2> kBoxFields{"size", "resolution"};
    static constexpr std::array<std::string_view, 3> kSphereFields{"radius", "rings", "segments"};
    static constexpr std::array<std::string_view, 8> kMeshFields{"vertices", "faces", "edges", "bendEdges", "tetrahedra", "pinned", "inverseBinds", "skinned"};
    static constexpr std::array<std::string_view, 6> kSkinnedFields{"vertex", "joints", "weights", "maxDistance", "backStopDistance", "backStopRadius"};
    static constexpr std::array<std::string_view, 16> kOptionFields{"shape", "position", "rotation", "iterations", "pressure", "linearDamping", "maxLinearSpeed", "gravityScale", "friction", "restitution", "vertexRadius", "sleepEnabled", "doubleSided", "category", "mask", "group"};
    static constexpr std::array<std::string_view, 1> kWindFields{"acceleration"};

    static void pushShape(lua_State* L, std::shared_ptr<const haylen::physics3d::SoftBodyShape3D> shape);
    [[nodiscard]] static const std::shared_ptr<const haylen::physics3d::SoftBodyShape3D>& checkShape(lua_State* L, int index);
    [[nodiscard]] static ScriptedSoftBody& checkScripted(lua_State* L, int index);
    [[nodiscard]] static haylen::physics3d::SoftBody3D& check(lua_State* L, int index);

    // Reads the settings of a template that every maker takes into the settings that the maker built.
    static void readTemplate(lua_State* L, int index, haylen::physics3d::SoftBodyShape3D::Settings& settings);

    // Reads a list of whole numbers from 1 on at the index into vertices counted from zero, as the option or argument `what`.
    static void readVertices(lua_State* L, int index, std::string_view what, std::vector<std::uint32_t>& vertices);
    [[nodiscard]] static std::uint32_t readVertex(lua_State* L, int index);
    [[nodiscard]] static haylen::physics3d::SoftBodyShape3D::Settings readMesh(lua_State* L);
    static void readSkinned(lua_State* L, int index, haylen::physics3d::SoftBodyShape3D::Settings& settings);
    [[nodiscard]] static haylen::physics3d::SoftBody3D::Options readOptions(lua_State* L, int index);
    static int make(lua_State* L, const haylen::physics3d::SoftBodyShape3D::Settings& settings);

    static int newCloth(lua_State* L);
    static int newRope(lua_State* L);
    static int newSoftBox(lua_State* L);
    static int newSoftSphere(lua_State* L);
    static int newSoftBodyShape(lua_State* L);
    static int newSoftBodyShapeAsync(lua_State* L);

    static int getVertexCount(lua_State* L);
    static int getJointCount(lua_State* L);
    static int getShapeBackend(lua_State* L);
    static int getFaces(lua_State* L);
    static int getPinned(lua_State* L);

    // A property that reads a getter of the soft body.
    template <auto Getter> static int get(lua_State* L);
    // A property that writes a setter of the soft body with the value after the key.
    template <auto Setter, typename Value> static int set(lua_State* L);
    // Reads or writes the vertices of the soft body through a float buffer.
    template <haylen::physics3d::SoftBody3D::VertexData Which> static int readData(lua_State* L);

    static int isValid(lua_State* L);
    static int getShape(lua_State* L);
    static int getSoftVertexCount(lua_State* L);
    static int getCategory(lua_State* L);
    static int setCategory(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
    static int getGroup(lua_State* L);
    static int setGroup(lua_State* L);
    static int writeVelocities(lua_State* L);
    static int isPinned(lua_State* L);
    static int setPinned(lua_State* L);
    static int moveVertices(lua_State* L);
    static int attach(lua_State* L);
    static int detach(lua_State* L);
    static int skin(lua_State* L);
    static int applyWind(lua_State* L);
    static int destroy(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::physics3d
