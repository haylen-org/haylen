#include "haylen/lua/3d/RayWorlds3D.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace haylen::lua {

const RayWorlds3D::World& RayWorlds3D::check(lua_State* L, int index) {
    const World* world = kWorlds.find(L, index);
    if (world != nullptr) {
        return *world;
    }

    std::vector<std::string> names = kWorlds.listTypes(L);
    std::ranges::sort(names);
    std::string expected = names.empty() ? "a world that a ray meets" : "";
    for (std::size_t place = 0; place < names.size(); ++place) {
        const std::string_view separator = place == 0 ? "" : place + 1 == names.size() ? " or " : ", ";
        expected += separator;
        expected += names[place].starts_with(kEnginePrefix) ? names[place].substr(kEnginePrefix.size()) : names[place];
    }

    luaL_typeerror(L, index, expected.c_str());
    return *world;
}

} // namespace haylen::lua
