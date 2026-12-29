#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::audio {

// Installs `audio.addZone` and the `AudioZone` class, an area of the world or the plane that routes the voices inside it to a bus and sends them to a reverb bus.
class ZoneBinding final {
  public:
    // A zone of the mixer, which lives until `remove` or the end of its owner.
    struct AudioZone {
        HaylenHandle id = 0;
        haylen::core::Connection owner;
    };

    static void install(lua_State* L);

    // Adds a zone with `addZone(options)` and returns it.
    static int addZone(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 12> kAddFields{"space", "shape", "center", "halfExtents", "radius", "rotation", "blend", "bus", "reverbBus", "send", "priority", "owner"};
    static constexpr std::array<std::string_view, 11> kSetFields{"space", "shape", "center", "halfExtents", "radius", "rotation", "blend", "bus", "reverbBus", "send", "priority"};

    // Reads the keys that the options hold over the zone, and keeps the rest of it. A zone that exists has a space before, which its new places keep unless `space` names another one.
    static void readZone(const lua::Options& fields, haylen::audio::MixerClient::Zone& zone, std::optional<haylen::audio::Emitter::Space> before);

    // Returns the handle of the bus that the field names, or 0 for a field that names none.
    [[nodiscard]] static HaylenHandle readBus(const lua::Options& fields, const char* field, HaylenHandle current);
    [[nodiscard]] static haylen::audio::MixerClient getClient(lua_State* L);

    // Returns what the mixer holds of a zone that is still active, or nothing for one that its owner or `remove` ended.
    [[nodiscard]] static std::optional<haylen::audio::MixerClient::Zone> findZone(lua_State* L);

    // Pushes the name of a bus of a zone, or `nil` for the handle 0.
    static int pushBus(lua_State* L, HaylenHandle bus);

    static int set(lua_State* L);
    static int remove(lua_State* L);
    static int isActive(lua_State* L);
    static int getShape(lua_State* L);
    static int getCenter(lua_State* L);
    static int getBus(lua_State* L);
    static int getReverbBus(lua_State* L);
};

} // namespace haylen::lua::audio

namespace haylen::lua {

template <> struct Type<haylen::lua::audio::ZoneBinding::AudioZone> {
    static constexpr const char* kName = "haylen.AudioZone";
    using Storage = haylen::lua::audio::ZoneBinding::AudioZone;
};

} // namespace haylen::lua
