#include "haylen/lua/GuiAnchorConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"

#include <memory>

namespace haylen::lua {

std::shared_ptr<haylen::ui::GuiAnchor> GuiAnchorConverter::check(lua_State* L, int index) {
    const Source* found = nullptr;
    if (lua_type(L, index) == LUA_TUSERDATA && lua_getmetatable(L, index) != 0) {
        lua_getfield(L, -1, kField);
        found = static_cast<const Source*>(lua_touserdata(L, -1));
        lua_pop(L, 2);
    }

    if (found == nullptr) {
        ValueCheck::failType(L, index, "GUI anchor");
    }

    std::shared_ptr<haylen::ui::GuiAnchor> anchor = found->share(lua_touserdata(L, index));
    if (!anchor) {
        ValueCheck::fail(L, index, "the anchor was released");
    }

    return anchor;
}

} // namespace haylen::lua
