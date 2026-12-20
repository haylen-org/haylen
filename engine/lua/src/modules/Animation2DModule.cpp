#include "modules/Animation2DModule.hpp"

#include <memory>

#include "2d/animation/Animation2DBinding.hpp"
#include "2d/animation/SkeletonBinding.hpp"
#include "haylen/2d/animation/SkeletonData.hpp"
#include "haylen/2d/animation/SpriteAtlas.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Animation2DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::animation2d::Animation2DBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::animation2d::SpriteAtlas>>("spriteAtlas2d", [](lua_State* state, const std::shared_ptr<haylen::animation2d::SpriteAtlas>& asset) {
        lua::Stack::push(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::animation2d::SkeletonData>>("skeleton2d", [](lua_State* state, const std::shared_ptr<haylen::animation2d::SkeletonData>& asset) {
        lua::animation2d::SkeletonBinding::pushData(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
