#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

#include "haylen/input/Playback.hpp"
#include "haylen/input/Recording.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::input::Recording> {
    static constexpr const char* kName = "haylen.InputRecording";
    using Storage = std::shared_ptr<haylen::input::Recording>;
};

template <> struct Type<haylen::input::Playback> {
    static constexpr const char* kName = "haylen.InputPlayback";
    using Storage = std::shared_ptr<haylen::input::Playback>;
};

} // namespace haylen::lua

namespace haylen::lua::input {

// Installs the `InputRecording` and `InputPlayback` classes of `haylen.input` with `input.newRecording`, `input.decodeRecording` and `input.newPlayback`. Players count from 1 in Lua.
class InputRecordingBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions of recordings on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kRecordingOptions{"buttons", "players", "data"};

    [[nodiscard]] static std::size_t readPlayer(lua_State* L, int index, std::size_t players);

    static int newRecording(lua_State* L);
    static int decodeRecording(lua_State* L);
    static int newPlayback(lua_State* L);
    static int write(lua_State* L);
    static int advance(lua_State* L);
    static int encode(lua_State* L);
    static int recordingSteps(lua_State* L);
    static int recordingPlayers(lua_State* L);
    static int recordingButtons(lua_State* L);
    static int recordingData(lua_State* L);
    static int mask(lua_State* L);
    static int hash(lua_State* L);
    static int play(lua_State* L);
    static int seek(lua_State* L);
    static int playbackStep(lua_State* L);
    static int playbackSteps(lua_State* L);
    static int finished(lua_State* L);
    static int playbackData(lua_State* L);
};

} // namespace haylen::lua::input
