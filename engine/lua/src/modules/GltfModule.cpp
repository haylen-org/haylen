#include "haylen/lua/modules/GltfModule.hpp"

#include "3d/gltf/Gltf3DBinding.hpp"

namespace haylen::lua::modules {

void GltfModule::install(haylen::core::Engine&, lua_State* L) {
    lua::gltf::Gltf3DBinding::install(L);
}

} // namespace haylen::lua::modules
