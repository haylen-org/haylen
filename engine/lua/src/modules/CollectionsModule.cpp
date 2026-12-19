#include "modules/CollectionsModule.hpp"

#include "core/CollectionsBinding.hpp"

namespace haylen::lua::modules {

void CollectionsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::CollectionsBinding::install(L);
}

} // namespace haylen::lua::modules
