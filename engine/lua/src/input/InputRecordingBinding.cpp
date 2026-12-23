#include "input/InputRecordingBinding.hpp"

#include <array>
#include <lua.hpp>
#include <optional>

#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "input/ActionMapBinding.hpp"

namespace haylen::lua::input {

std::size_t InputRecordingBinding::readPlayer(lua_State* L, int index, std::size_t players) {
    const lua_Integer player = luaL_checkinteger(L, index);
    if (player < 1 || player > static_cast<lua_Integer>(players)) {
        throw std::runtime_error(std::format("The input recording has players from 1 to {}.", players));
    }

    return static_cast<std::size_t>(player - 1);
}

// Creates a recording with `newRecorder({buttons, players = 1, data = ''})`, which keeps the identifier and the fixed rate of the app.
int InputRecordingBinding::newRecorder(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kRecorderOptions});
    const haylen::core::AppConfig& config = lua::Runtime::getEngine(L).getConfig();
    haylen::input::Recording::Header header{.identifier = config.identifier, .fixedRate = config.fixedRate};
    fields.read("buttons", header.buttons);
    fields.read("players", header.players);
    fields.read("data", header.data);
    lua::Userdata::emplace<haylen::input::Recording>(L, std::make_shared<haylen::input::Recording>(std::move(header)));
    return 1;
}

// Reads the bytes of `recording:bytes()`, which must come from this app at its fixed rate, since a replay at another rate takes other steps.
int InputRecordingBinding::loadRecording(lua_State* L) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, 1);
    auto recording = std::make_shared<haylen::input::Recording>(haylen::input::Recording::fromBytes(std::as_bytes(std::span(text.data(), text.size()))));
    const haylen::core::AppConfig& config = lua::Runtime::getEngine(L).getConfig();
    const haylen::input::Recording::Header& header = recording->getHeader();
    if (header.identifier != config.identifier) {
        throw std::runtime_error("The recording belongs to another app.");
    }

    if (std::fabs(header.fixedRate - config.fixedRate) > 1e-9) {
        const std::string message = std::format("The recording was made at {} fixed steps a second, and the app runs at {}.", header.fixedRate, config.fixedRate);
        throw std::runtime_error(message);
    }

    lua::Userdata::emplace<haylen::input::Recording>(L, std::move(recording));
    return 1;
}

int InputRecordingBinding::newPlayback(lua_State* L) {
    std::shared_ptr<haylen::input::Recording> recording = lua::Userdata::checkShared<haylen::input::Recording>(L, 1);
    lua::Userdata::emplace<haylen::input::Playback>(L, std::make_shared<haylen::input::Playback>(std::move(recording)));
    return 1;
}

// Writes the mask of a player for the step, given as an integer or read from the step state of an action map for the buttons of the recording.
int InputRecordingBinding::write(lua_State* L) {
    haylen::input::Recording& recording = lua::Userdata::check<haylen::input::Recording>(L, 1);
    const std::size_t player = readPlayer(L, 2, recording.getHeader().players);
    std::uint32_t mask = 0;
    if (const haylen::input::ActionMap* map = lua::Userdata::test<haylen::input::ActionMap>(L, 3)) {
        const std::vector<std::string>& buttons = recording.getHeader().buttons;
        for (std::size_t button = 0; button < buttons.size(); ++button) {
            if (map->isStepDown(buttons[button])) {
                mask |= 1U << button;
            }
        }
    } else {
        const lua_Integer value = luaL_checkinteger(L, 3);
        luaL_argcheck(L, value >= 0 && value <= static_cast<lua_Integer>(std::numeric_limits<std::uint32_t>::max()), 3, "the buttons of a step are an integer of 32 bits");
        mask = static_cast<std::uint32_t>(value);
    }

    recording.write(player, mask);
    return 0;
}

int InputRecordingBinding::advance(lua_State* L) {
    haylen::input::Recording& recording = lua::Userdata::check<haylen::input::Recording>(L, 1);
    if (lua_isnoneornil(L, 2)) {
        recording.advance();
        return 0;
    }

    const lua_Integer hash = luaL_checkinteger(L, 2);
    luaL_argcheck(L, hash >= 0 && hash <= static_cast<lua_Integer>(std::numeric_limits<std::uint32_t>::max()), 2, "a step hash is an integer of 32 bits");
    recording.advance(static_cast<std::uint32_t>(hash));
    return 0;
}

int InputRecordingBinding::bytes(lua_State* L) {
    const std::vector<std::byte> encoded = lua::Userdata::check<haylen::input::Recording>(L, 1).toBytes();
    lua_pushlstring(L, reinterpret_cast<const char*>(encoded.data()), encoded.size());
    return 1;
}

int InputRecordingBinding::recordingSteps(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::input::Recording>(L, 1).getStepCount()));
    return 1;
}

int InputRecordingBinding::recordingPlayers(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::input::Recording>(L, 1).getHeader().players));
    return 1;
}

int InputRecordingBinding::recordingButtons(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::Recording>(L, 1).getHeader().buttons);
    return 1;
}

int InputRecordingBinding::recordingData(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::Recording>(L, 1).getHeader().data);
    return 1;
}

int InputRecordingBinding::mask(lua_State* L) {
    const haylen::input::Playback& playback = lua::Userdata::check<haylen::input::Playback>(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(playback.getMask(readPlayer(L, 2, playback.getRecording().getHeader().players))));
    return 1;
}

int InputRecordingBinding::hash(lua_State* L) {
    const std::optional<std::uint32_t> value = lua::Userdata::check<haylen::input::Playback>(L, 1).getHash();
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(*value));
    return 1;
}

int InputRecordingBinding::play(lua_State* L) {
    lua::Userdata::check<haylen::input::Playback>(L, 1).advance();
    return 0;
}

int InputRecordingBinding::seek(lua_State* L) {
    haylen::input::Playback& playback = lua::Userdata::check<haylen::input::Playback>(L, 1);
    const lua_Integer step = luaL_checkinteger(L, 2);
    if (step < 0 || step > static_cast<lua_Integer>(playback.getRecording().getStepCount())) {
        throw std::runtime_error(std::format("The playback has steps from 0 to {}.", playback.getRecording().getStepCount()));
    }

    playback.seek(static_cast<std::uint32_t>(step));
    return 0;
}

int InputRecordingBinding::playbackStep(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::input::Playback>(L, 1).getStep()));
    return 1;
}

int InputRecordingBinding::playbackSteps(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::input::Playback>(L, 1).getRecording().getStepCount()));
    return 1;
}

int InputRecordingBinding::finished(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::Playback>(L, 1).isFinished());
    return 1;
}

int InputRecordingBinding::playbackData(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::input::Playback>(L, 1).getRecording().getHeader().data);
    return 1;
}

void InputRecordingBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::input::Recording>(L).function("write", &lua::Binding::native<&write>).function("advance", &lua::Binding::native<&advance>).function("bytes", &lua::Binding::native<&bytes>).property("steps", &lua::Binding::native<&recordingSteps>).property("players", &lua::Binding::native<&recordingPlayers>).property("buttons", &lua::Binding::native<&recordingButtons>).property("data", &lua::Binding::native<&recordingData>).install();
    lua::ClassBuilder<haylen::input::Playback>(L).function("mask", &lua::Binding::native<&mask>).function("hash", &lua::Binding::native<&hash>).function("advance", &lua::Binding::native<&play>).function("seek", &lua::Binding::native<&seek>).property("step", &lua::Binding::native<&playbackStep>).property("steps", &lua::Binding::native<&playbackSteps>).property("finished", &lua::Binding::native<&finished>).property("data", &lua::Binding::native<&playbackData>).install();
}

void InputRecordingBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newRecorder", &lua::Binding::native<&newRecorder>},
        {"loadRecording", &lua::Binding::native<&loadRecording>},
        {"newPlayback", &lua::Binding::native<&newPlayback>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::input
