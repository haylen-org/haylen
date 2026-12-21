#include "modules/Nodes2DModule.hpp"

#include "2d/nodes/Nodes2DBinding.hpp"

namespace haylen::lua::modules {

void Nodes2DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::nodes2d::Nodes2DBinding::install(L);
}

} // namespace haylen::lua::modules
