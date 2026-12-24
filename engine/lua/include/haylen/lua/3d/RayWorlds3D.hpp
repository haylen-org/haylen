#pragma once

#include <lua.hpp>

#include <optional>
#include <span>
#include <string_view>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/UserdataFunctions.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"

namespace haylen::lua {

// The Lua classes of the worlds that a segment meets, such as the worlds of 3D physics and the render worlds of 3D, through which `arc:trace` of `haylen.navigation3d` follows its arc. The binding of each world adds its class as it installs, so no module links the worlds of another one, and a plugin adds the class of a world of its own the same way in the install of its module.
class RayWorlds3D final {
  public:
    // Where a segment meets the world, if it meets it.
    using Cast = haylen::core::FunctionRef<std::optional<haylen::math::RayHit3D>(const haylen::math::Ray3D& segment)>;

    // What a class of worlds gives a function that casts segments: the options of its filter, which the function takes next to its own, and `cast`, which reads them from the table at the index `options`, whose names the function checked, or takes the default filter at 0, and runs the body with the cast of the world at the index `world`. The cast ends with the body.
    struct World {
        std::span<const std::string_view> filterFields;
        void (*cast)(lua_State* L, int world, int options, haylen::core::FunctionRef<void(Cast)> body) = nullptr;
    };

    // Adds the Lua class of the worlds `T`. The class `Segments` casts for one call: its constant `kFilterFields` names the options of its filter, its constructor takes the Lua state, the world and the index of the options, or 0 without any, and it is called with a `math::Ray3D` and returns the `math::RayHit3D` of a hit.
    template <typename T, typename Segments> static void add(lua_State* L) {
        kWorlds.add(L, Type<T>::kName, &kWorld<T, Segments>);
    }

    // The class of the world at the index, which raises an argument error with the names of the added classes for any other value.
    [[nodiscard]] static const World& check(lua_State* L, int index);

  private:
    // The messages name the types of the engine without this start.
    static constexpr std::string_view kEnginePrefix = "haylen.";

    static constexpr UserdataFunctions<const World*> kWorlds{"haylen.rayWorlds3D"};

    template <typename T, typename Segments> static void castSegments(lua_State* L, int world, int options, haylen::core::FunctionRef<void(Cast)> body) {
        const Segments segments(L, Userdata::check<T>(L, world), options);
        body(segments);
    }

    template <typename T, typename Segments> static constexpr World kWorld{.filterFields = Segments::kFilterFields, .cast = &castSegments<T, Segments>};
};

} // namespace haylen::lua
