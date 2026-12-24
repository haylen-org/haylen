// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `139b140e68424af2a76a681c5430622f28d28dc58655259b1e8b932039490dba`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/animation/TrackClient.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation {

// The client of the service `haylen.animation.Tracks` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The tracks that plugins add by name, which the clips of characters key under the name of the track.
class TracksClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.animation.Tracks";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation::TracksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto track = readAnimationTrackObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, track, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation::TracksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto track = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(track);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation::TracksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.animation.Track");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::animation::TrackClient readAnimationTrackObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.animation.Track", object)) {
            return haylen::animation::TrackClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.animation.Track", "The interface \"haylen.animation.Track\" stays out of Lua. Every animator hands its tracks their values in every update, which a call across the Lua boundary would make a call for each animator and each target of every frame, so scripts name the tracks of plugins in the clips of their characters. Implement it in the engine part of the plugin.");
        return haylen::animation::TrackClient();
    }
};

} // namespace haylen::lua::animation
