#include "ui/FilePreviewBinding.hpp"

#include <lua.hpp>

#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "runtime/Owners.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

int FilePreviewBinding::add(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});

    std::string type;
    haylen::ui::FilePreviews::View view;
    fields.read("type", type);
    fields.read("kind", view.kind);
    fields.read("property", view.property);

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    haylen::core::Connection connection = UiBinding::getUi(L).getComponents().getFilePreviews().add(std::move(type), std::move(view), lifetime);
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    return 1;
}

} // namespace haylen::lua::ui
