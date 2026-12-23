#include "audio/ZoneBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <utility>

#include "audio/AudioBus.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::audio {

haylen::audio::MixerClient ZoneBinding::getClient(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
}

std::optional<haylen::audio::MixerClient::Zone> ZoneBinding::findZone(lua_State* L) {
    const AudioZone& entry = lua::Userdata::check<AudioZone>(L, 1);
    return entry.owner.isConnected() ? std::optional(getClient(L).getZone(entry.id)) : std::nullopt;
}

int ZoneBinding::pushBus(lua_State* L, HaylenHandle bus) {
    if (bus == 0) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, AudioBus{.handle = bus});
    return 1;
}

// The zone goes through the service of the contract, so a plugin that provides the mixer of the app hears it, and ends with the owner of scripts that the options name.
int ZoneBinding::addZone(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kAddFields});
    haylen::audio::MixerClient::Zone zone{.space = haylen::audio::SpatializerClient::Space::World, .shape = haylen::audio::MixerClient::ZoneShape::Box, .halfExtents = {1.0F, 1.0F, 1.0F}, .radius = 1.0F, .rotation = haylen::math::Quat::identity(), .send = 1.0F};
    readZone(fields, zone);

    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, fields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    HaylenHandle id = 0;
    try {
        id = getClient(L).addZone(zone, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<AudioZone>(L, AudioZone{.id = id, .owner = std::move(connection)});
    lua::Owners::hold(L, holder);
    return 1;
}

// Changes the keys that `set(options)` names and keeps the rest of the zone.
int ZoneBinding::set(lua_State* L) {
    const HaylenHandle id = lua::Userdata::check<AudioZone>(L, 1).id;
    luaL_checktype(L, 2, LUA_TTABLE);
    std::optional<haylen::audio::MixerClient::Zone> zone = findZone(L);
    if (!zone) {
        throw std::invalid_argument("The audio zone was removed. Add a new zone with \"audio.addZone\".");
    }

    const lua::Options fields(L, 2, {kSetFields});
    readZone(fields, *zone);
    getClient(L).setZone(id, *zone);
    return 0;
}

int ZoneBinding::remove(lua_State* L) {
    lua::Userdata::check<AudioZone>(L, 1).owner.disconnect();
    return 0;
}

int ZoneBinding::isActive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<AudioZone>(L, 1).owner.isConnected());
    return 1;
}

int ZoneBinding::getShape(lua_State* L) {
    const std::optional<haylen::audio::MixerClient::Zone> zone = findZone(L);
    if (!zone) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, zone->shape);
    return 1;
}

int ZoneBinding::getCenter(lua_State* L) {
    const std::optional<haylen::audio::MixerClient::Zone> zone = findZone(L);
    if (!zone) {
        lua_pushnil(L);
        return 1;
    }

    if (zone->space == haylen::audio::SpatializerClient::Space::Plane) {
        lua::Stack::push(L, haylen::math::Vec2{zone->center.x, zone->center.y});
        return 1;
    }

    lua::Stack::push(L, zone->center);
    return 1;
}

int ZoneBinding::getBus(lua_State* L) {
    const std::optional<haylen::audio::MixerClient::Zone> zone = findZone(L);
    return pushBus(L, zone ? zone->bus : 0);
}

int ZoneBinding::getReverbBus(lua_State* L) {
    const std::optional<haylen::audio::MixerClient::Zone> zone = findZone(L);
    return pushBus(L, zone ? zone->reverbBus : 0);
}

// A zone of the plane takes its center and its half extents as 2D vectors, and its depth stays the one of the plane.
void ZoneBinding::readZone(const lua::Options& fields, haylen::audio::MixerClient::Zone& zone) {
    fields.read("space", zone.space);
    fields.read("shape", zone.shape);
    if (zone.space == haylen::audio::SpatializerClient::Space::Plane) {
        haylen::math::Vec2 center{zone.center.x, zone.center.y};
        haylen::math::Vec2 halfExtents{zone.halfExtents.x, zone.halfExtents.y};
        fields.read("center", center);
        fields.read("halfExtents", halfExtents);
        zone.center = {center.x, center.y, 0.0F};
        zone.halfExtents = {halfExtents.x, halfExtents.y, zone.halfExtents.z};
    } else {
        fields.read("center", zone.center);
        fields.read("halfExtents", zone.halfExtents);
    }

    fields.read("radius", zone.radius);
    fields.read("rotation", zone.rotation);
    fields.read("blend", zone.blend);
    fields.read("send", zone.send);
    fields.read("priority", zone.priority);
    zone.bus = readBus(fields, "bus", zone.bus);
    zone.reverbBus = readBus(fields, "reverbBus", zone.reverbBus);
}

HaylenHandle ZoneBinding::readBus(const lua::Options& fields, const char* field, HaylenHandle current) {
    AudioBus bus{.handle = current};
    fields.read(field, bus);
    return bus.handle;
}

void ZoneBinding::install(lua_State* L) {
    lua::ClassBuilder<AudioZone>(L).property("active", &lua::Binding::native<&isActive>).property("shape", &lua::Binding::native<&getShape>).property("center", &lua::Binding::native<&getCenter>).property("bus", &lua::Binding::native<&getBus>).property("reverbBus", &lua::Binding::native<&getReverbBus>).function("set", &lua::Binding::native<&set>).function("remove", &lua::Binding::native<&remove>).install();
}

} // namespace haylen::lua::audio
