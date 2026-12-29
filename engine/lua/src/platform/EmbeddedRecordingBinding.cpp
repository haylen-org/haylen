#include "platform/EmbeddedRecordingBinding.hpp"

#include <lua.hpp>

#include <string_view>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::platform {

using haylen::platform::EmbeddedRecording;

int EmbeddedRecordingBinding::decode(lua_State* L) {
    lua::Userdata::emplace<EmbeddedRecording>(L, std::make_shared<EmbeddedRecording>(EmbeddedRecording::decode(lua::Stack::read<std::string_view>(L, 1))));
    return 1;
}

int EmbeddedRecordingBinding::encode(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRecording>(L, 1).encode());
    return 1;
}

int EmbeddedRecordingBinding::width(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRecording>(L, 1).getWidth());
    return 1;
}

int EmbeddedRecordingBinding::height(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRecording>(L, 1).getHeight());
    return 1;
}

int EmbeddedRecordingBinding::frames(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<EmbeddedRecording>(L, 1).getFrames().size()));
    return 1;
}

int EmbeddedRecordingBinding::duration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<EmbeddedRecording>(L, 1).getDuration());
    return 1;
}

void EmbeddedRecordingBinding::install(lua_State* L) {
    lua::ClassBuilder<EmbeddedRecording>(L).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("frames", &lua::Binding::native<&frames>).property("duration", &lua::Binding::native<&duration>).function("encode", &lua::Binding::native<&encode>).install();
}

} // namespace haylen::lua::platform
