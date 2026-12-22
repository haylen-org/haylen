#include "assets/PluginAsset.hpp"

#include "haylen/lua/ContractValues.hpp"

namespace haylen::lua::assets {

void PluginAsset::pushValue(lua_State* L) const {
    lua::ContractValues::pushInstance(L, asset->getValue());
}

} // namespace haylen::lua::assets
