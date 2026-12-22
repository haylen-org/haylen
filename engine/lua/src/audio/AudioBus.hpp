#pragma once

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Runtime.hpp"

namespace haylen::lua::audio {

// A bus of the mixer of the app, which scripts name by its name and the mixer of the contract by its handle.
struct AudioBus {
    HaylenHandle handle = 0;

    friend bool operator==(const AudioBus&, const AudioBus&) = default;
};

} // namespace haylen::lua::audio

namespace haylen::lua {

// A bus crosses into Lua as its name and comes back from the name of a bus that exists, both through the mixer of the contract.
template <> struct Converter<audio::AudioBus> {
    static void push(lua_State* L, audio::AudioBus bus) {
        Converter<std::string_view>::push(L, getMixer(L).getBusName(bus.handle));
    }

    static audio::AudioBus read(lua_State* L, int index) {
        const std::string_view name = Converter<std::string_view>::read(L, index);
        const std::optional<HaylenHandle> bus = haylen::audio::MixerValues::findBus(getMixer(L), name);
        if (!bus) {
            throw std::invalid_argument(std::format("The audio bus \"{}\" does not exist. Add it with \"audio.addBus\" first.", name));
        }

        return {.handle = *bus};
    }

    static bool is(lua_State* L, int index) {
        return lua_type(L, index) == LUA_TSTRING && haylen::audio::MixerValues::findBus(getMixer(L), Converter<std::string_view>::read(L, index)).has_value();
    }

  private:
    [[nodiscard]] static haylen::audio::MixerClient getMixer(lua_State* L) {
        return Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
    }
};

} // namespace haylen::lua
