#include "audio/ZoneBinding.hpp"

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/audio/Audio.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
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
    static const HaylenName name = haylen::core::Names::intern(haylen::audio::MixerClient::kName);
    return haylen::audio::MixerClient(lua::Runtime::getEngine(L).findObject(name));
}

haylen::audio::Mixer& ZoneBinding::getMixer(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer();
}

// The zone goes through the service of the contract, so a plugin that provides the mixer of the app hears it, and ends with the owner of scripts that the options name.
int ZoneBinding::addZone(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kAddFields});
    haylen::audio::MixerClient::Zone zone{.space = haylen::audio::SpatializerClient::Space::World, .shape = haylen::audio::MixerClient::ZoneShape::Box, .halfExtents = {1.0F, 1.0F, 1.0F}, .radius = 1.0F, .rotation = haylen::math::Quat::identity(), .send = 1.0F};
    readZone(L, fields, zone);

    HaylenOwner owner = 0;
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, lua::Owners::pushOwner(L, fields), owner);
    HaylenHandle id = 0;
    try {
        id = getClient(L).addZone(zone, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<AudioZone>(L, AudioZone{.id = id, .owner = std::move(connection)});
    return 1;
}

// Changes the keys that `set(options)` names and keeps the rest of the zone.
int ZoneBinding::set(lua_State* L) {
    const AudioZone& entry = lua::Userdata::check<AudioZone>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const std::optional<haylen::audio::Mixer::Zone> current = getMixer(L).getZone(entry.id);
    if (!current) {
        throw std::invalid_argument("The audio zone was removed. Add a new zone with \"audio.addZone\".");
    }

    haylen::audio::MixerClient::Zone zone{.space = current->space, .shape = current->shape, .center = current->center, .halfExtents = current->halfExtents, .radius = current->radius, .rotation = current->rotation, .blend = current->blend, .bus = toHandle(L, current->bus), .reverbBus = toHandle(L, current->reverbBus), .send = current->send, .priority = current->priority};
    const lua::Options fields(L, 2, {kSetFields});
    readZone(L, fields, zone);
    getClient(L).setZone(entry.id, zone);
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
    const std::optional<haylen::audio::Mixer::Zone> zone = getMixer(L).getZone(lua::Userdata::check<AudioZone>(L, 1).id);
    if (!zone) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, zone->shape);
    return 1;
}

int ZoneBinding::getCenter(lua_State* L) {
    const std::optional<haylen::audio::Mixer::Zone> zone = getMixer(L).getZone(lua::Userdata::check<AudioZone>(L, 1).id);
    if (!zone) {
        lua_pushnil(L);
        return 1;
    }

    if (zone->space == haylen::audio::Emitter::Space::Plane) {
        lua::Stack::push(L, haylen::math::Vec2{zone->center.x, zone->center.y});
        return 1;
    }

    lua::Stack::push(L, zone->center);
    return 1;
}

int ZoneBinding::getBus(lua_State* L) {
    const std::optional<haylen::audio::Mixer::Zone> zone = getMixer(L).getZone(lua::Userdata::check<AudioZone>(L, 1).id);
    if (!zone || !zone->bus) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, getMixer(L).getBusName(*zone->bus));
    return 1;
}

int ZoneBinding::getReverbBus(lua_State* L) {
    const std::optional<haylen::audio::Mixer::Zone> zone = getMixer(L).getZone(lua::Userdata::check<AudioZone>(L, 1).id);
    if (!zone || !zone->reverbBus) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, getMixer(L).getBusName(*zone->reverbBus));
    return 1;
}

// A zone of the plane takes its center and its half extents as 2D vectors, and its depth stays the one of the plane.
void ZoneBinding::readZone(lua_State* L, const lua::Options& fields, haylen::audio::MixerClient::Zone& zone) {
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
    zone.bus = readBus(L, fields, "bus", zone.bus);
    zone.reverbBus = readBus(L, fields, "reverbBus", zone.reverbBus);
}

HaylenHandle ZoneBinding::readBus(lua_State* L, const lua::Options& fields, const char* field, HaylenHandle current) {
    std::optional<std::string> name;
    fields.read(field, name);
    if (!name) {
        return current;
    }

    if (!getMixer(L).findBus(*name)) {
        throw std::invalid_argument(std::format("The audio bus \"{}\" does not exist. Add it with \"audio.addBus\" first.", *name));
    }

    return getClient(L).findBus(*name);
}

HaylenHandle ZoneBinding::toHandle(lua_State* L, std::optional<haylen::audio::Mixer::BusId> bus) {
    if (!bus) {
        return 0;
    }

    return getClient(L).findBus(getMixer(L).getBusName(*bus));
}

void ZoneBinding::install(lua_State* L) {
    lua::ClassBuilder<AudioZone>(L).property("active", &lua::Binding::native<&isActive>).property("shape", &lua::Binding::native<&getShape>).property("center", &lua::Binding::native<&getCenter>).property("bus", &lua::Binding::native<&getBus>).property("reverbBus", &lua::Binding::native<&getReverbBus>).function("set", &lua::Binding::native<&set>).function("remove", &lua::Binding::native<&remove>).install();
}

} // namespace haylen::lua::audio
