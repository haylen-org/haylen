#include "modules/AudioModule.hpp"

#include <memory>

#include "audio/AudioBinding.hpp"
#include "audio/HrtfSetBinding.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void AudioModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::audio::AudioBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::audio::SoundData>>("sound", [](lua_State* state, const std::shared_ptr<haylen::audio::SoundData>& asset) {
        lua::Stack::push(state, haylen::audio::Sound(asset));
    });
    assets.addPusher<std::shared_ptr<const haylen::audio::HrtfSet>>("hrtfSet", [](lua_State* state, const std::shared_ptr<const haylen::audio::HrtfSet>& asset) {
        lua::Userdata::emplace<const haylen::audio::HrtfSet>(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
