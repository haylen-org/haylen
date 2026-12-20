#include "modules/VideoModule.hpp"

#include <memory>

#include "graphics/VideoBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void VideoModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::graphics::VideoBinding::install(L);
    engine.getService<ScriptPlugin>().getModule<AssetsModule>().addPusher<std::shared_ptr<haylen::graphics::VideoFile>>("video", &lua::graphics::VideoBinding::pushFile);
}

} // namespace haylen::lua::modules
