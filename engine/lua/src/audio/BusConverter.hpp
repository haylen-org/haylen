#pragma once

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/plugins/AudioPlugin.hpp"

namespace haylen::lua {

// A bus of the mixer crosses into Lua as its name, since scripts name their buses, and comes back from the name of a bus that exists.
template <> struct Converter<haylen::audio::Mixer::BusId> {
    static void push(lua_State* L, haylen::audio::Mixer::BusId bus) {
        Converter<std::string_view>::push(L, getMixer(L).getBusName(bus));
    }

    static haylen::audio::Mixer::BusId read(lua_State* L, int index) {
        const std::string_view name = Converter<std::string_view>::read(L, index);
        const std::optional<haylen::audio::Mixer::BusId> bus = getMixer(L).findBus(name);
        if (!bus) {
            throw std::invalid_argument(std::format("The audio bus \"{}\" does not exist. Create it with \"audio.createBus\" first.", name));
        }

        return *bus;
    }

    static bool is(lua_State* L, int index) {
        return lua_type(L, index) == LUA_TSTRING && getMixer(L).findBus(Converter<std::string_view>::read(L, index)).has_value();
    }

  private:
    [[nodiscard]] static haylen::audio::Mixer& getMixer(lua_State* L) {
        return Runtime::getEngine(L).getService<haylen::plugins::AudioPlugin>().getMixer();
    }
};

} // namespace haylen::lua
