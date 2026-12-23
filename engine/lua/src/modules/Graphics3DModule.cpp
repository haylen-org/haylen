#include "haylen/lua/modules/Graphics3DModule.hpp"

#include <memory>

#include "3d/graphics/Graphics3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Model3DBinding.hpp"
#include "3d/graphics/Splats3DBinding.hpp"
#include "3d/graphics/VertexAnimation3DBinding.hpp"
#include "3d/graphics/VolumeData3DBinding.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/graphics/VertexAnimation3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Graphics3DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::graphics3d::Graphics3DBinding::install(L);
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<haylen::graphics3d::Model3D>("model3d", &lua::graphics3d::Model3DBinding::push);
    assets.addPusher<haylen::graphics3d::Material3D>("material3d", &lua::graphics3d::Material3DBinding::push);
    assets.addPusher<haylen::graphics3d::Splats3D>("splats3d", &lua::graphics3d::Splats3DBinding::pushAsset);
    assets.addPusher<haylen::graphics3d::VertexAnimation3D>("vertexAnimation3d", &lua::graphics3d::VertexAnimation3DBinding::push);
    assets.addPusher<std::shared_ptr<haylen::graphics3d::VolumeData3D>>("volume3d", &lua::graphics3d::VolumeData3DBinding::push);
}

} // namespace haylen::lua::modules
