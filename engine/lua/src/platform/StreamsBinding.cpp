#include "platform/StreamsBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <utility>

#include "audio/AudioStreamBinding.hpp"
#include "graphics/ExternalTextureBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"

namespace haylen::lua::platform {

void StreamsBinding::pushVideoStream(lua_State* L, const std::string& plugin, const std::string& name) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::shared_ptr<haylen::platform::VideoStream> stream = engine.getService<haylen::platform::PlatformPlugin>().getStreams().findVideo(plugin, name);
    if (!stream) {
        lua_pushnil(L);
        return;
    }

    engine.getService<haylen::platform::PlatformPlugin>().watch(engine, stream);
    lua::Userdata::emplace<haylen::graphics::ExternalTexture>(L, stream->getExternalTexture());
}

void StreamsBinding::pushAudioStream(lua_State* L, const std::string& plugin, const std::string& name) {
    std::shared_ptr<haylen::platform::AudioStream> stream = lua::Runtime::getEngine(L).getService<haylen::platform::PlatformPlugin>().getStreams().findAudio(plugin, name);
    if (!stream) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<haylen::platform::AudioStream>(L, std::move(stream));
}

void StreamsBinding::install(lua_State* L) {
    lua::graphics::ExternalTextureBinding::install(L);
    lua::audio::AudioStreamBinding::install(L);
}

} // namespace haylen::lua::platform
