#include "modules/AiModule.hpp"

#include "ai/AiBinding.hpp"

namespace haylen::lua::modules {

void AiModule::install(haylen::core::Engine&, lua_State* L) {
    lua::ai::AiBinding::install(L);
}

} // namespace haylen::lua::modules
