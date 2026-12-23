#include "haylen/lua/SnapshotSubjects.hpp"

namespace haylen::lua {

std::unique_ptr<haylen::core::SnapshotPartProvider> SnapshotSubjects::find(lua_State* L, int index, std::string_view name) {
    const Maker maker = kMakers.find(L, index);
    return maker != nullptr ? maker(L, lua_absindex(L, index), name) : nullptr;
}

} // namespace haylen::lua
