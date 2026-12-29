// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `462218ad5cfbf9bf3eda1f71bb4274951f391aaf9f411430b6de6e72b2e9b4a5`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/animation/TrackClient.hpp"
#include "haylen/animation/TracksProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation {

// The provider of the service `haylen.animation.Tracks` that a Lua table gives, calling the method of the table with the name of each function. The tracks that plugins add by name, which the clips of characters key under the name of the track.
class ScriptedTracksProvider final : public haylen::animation::TracksProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTracksProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.animation.Tracks";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::animation::TrackClient track, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, track.getObject(), "haylen.animation.Track", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle track) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, track);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::animation::TrackClient find(std::string_view name) override {
        haylen::animation::TrackClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readAnimationTrackObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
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
