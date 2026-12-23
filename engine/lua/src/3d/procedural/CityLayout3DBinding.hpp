#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/BuildingMesher3D.hpp"
#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::CityLayout3D> {
    static constexpr const char* kName = "haylen.CityLayout3D";
    using Storage = std::shared_ptr<haylen::procedural3d::CityLayout3D>;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the `CityLayout3D` class of `haylen.procedural3d` and the functions that plan a city and raise its buildings. A layout never changes after it is made, so the jobs that mesh it read it while the app uses it.
class CityLayout3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kRandomFields{"seed", "random"};
    static constexpr std::array<std::string_view, 10> kCityFields{"outline", "blockArea", "streetWidth", "avenueWidth", "avenues", "sidewalk", "lotArea", "minLotWidth", "variation", "irregularity"};
    static constexpr std::array<std::string_view, 1> kGroundFields{"curb"};
    static constexpr std::array<std::string_view, 5> kBuildingFields{"floors", "floorHeight", "groundFloorHeight", "windows", "roof"};
    static constexpr std::array<std::string_view, 6> kWindowFields{"size", "sill", "spacing", "margin", "depth", "groundFloor"};
    static constexpr std::array<std::string_view, 6> kRoofFields{"shape", "parapetHeight", "parapetWidth", "pitch", "overhang", "thickness"};

    // The options of a city with the outline that they look at, which a job keeps for itself.
    struct City {
        haylen::procedural3d::CityLayout3D::Options options{};
        std::vector<haylen::math::Vec2> outline{};

        [[nodiscard]] haylen::procedural3d::CityLayout3D plan(haylen::math::Random& random) const;
    };

    [[nodiscard]] static City readCity(lua_State* L, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural3d::CityLayout3D::GroundOptions readGround(lua_State* L, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural3d::BuildingMesher3D::Options readBuilding(lua_State* L, std::span<const std::string_view> extra);

    static int cityLayout(lua_State* L);
    static int cityLayoutAsync(lua_State* L);
    static int buildingMesh(lua_State* L);
    static int buildingMeshAsync(lua_State* L);
    static int groundMesh(lua_State* L);
    static int groundMeshAsync(lua_State* L);
    static int streets(lua_State* L);
    static int blocks(lua_State* L);
    static int lots(lua_State* L);
};

} // namespace haylen::lua::procedural3d
