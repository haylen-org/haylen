#include "3d/graphics/StyleEffects3DBinding.hpp"

namespace haylen::lua::graphics3d {

void StyleEffects3DBinding::install(lua_State* L) {
    add<haylen::graphics3d::EdgeLines3D>(L);
    add<haylen::graphics3d::EyeDome3D>(L);
    add<haylen::graphics3d::Pixelation3D>(L);
    add<haylen::graphics3d::Posterize3D>(L);
    add<haylen::graphics3d::Halftone3D>(L);
    add<haylen::graphics3d::Glitch3D>(L);
    add<haylen::graphics3d::ColorLook3D>(L);
    add<haylen::graphics3d::Mirror3D>(L);
    add<haylen::graphics3d::Ascii3D>(L);
    add<haylen::graphics3d::Crt3D>(L);
    add<haylen::graphics3d::Blur3D>(L);
    add<haylen::graphics3d::Afterimage3D>(L);
}

} // namespace haylen::lua::graphics3d
