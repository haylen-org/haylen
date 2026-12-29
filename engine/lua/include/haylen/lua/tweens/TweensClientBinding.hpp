// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `60cd6e4809d83a96a58696ae4b5b6085135691bd717d1a326c2af9dc71514f64`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/LoopMode.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"
#include "haylen/tweens/TweensClient.hpp"

namespace haylen::lua::tweens {

// The client of the service `haylen.tweens.Tweens` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
class TweensClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Tweens";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 23> methods{{
            {"animate", &animate}, {"animateTrack", &animateTrack}, {"cancel", &cancel}, {"complete", &complete}, {"pause", &pause}, {"resume", &resume}, {"restart", &restart}, {"reverse", &reverse}, {"seek", &seek}, {"setProgress", &setProgress}, {"setTweenTimeScale", &setTweenTimeScale}, {"getState", &getState}, {"cancelTag", &cancelTag}, {"play", &play}, {"overwrite", &overwrite}, {"completeTag", &completeTag}, {"pauseTag", &pauseTag}, {"resumeTag", &resumeTag}, {"cancelAll", &cancelAll}, {"setTagTimeScale", &setTagTimeScale}, {"getTagTimeScale", &getTagTimeScale}, {"getCount", &getCount}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int animate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto object = haylen::lua::ContractValues::readInstance(L, 2);
            const auto property = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto finished = haylen::lua::ContractValues::readCallback(L, 4, &pushCTweensTweensFinished, storage);
            const auto options = readTweensTweensOptions(L, 5, storage);
            haylen::lua::ContractValues::handOver(L, 5, {"parent"}, "\"haylen.tweens.Tweens\", which took it in \"animate\"");
            storage.handCallbacks();
            const auto result = client.animate(object, property, finished, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int animateTrack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto track = readTweensTweenTrackObject(L, 2);
            const auto finished = haylen::lua::ContractValues::readCallback(L, 3, &pushCTweensTweensFinished, storage);
            const auto options = readTweensTweensOptions(L, 4, storage);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.tweens.Tweens\", which took it in \"animateTrack\"");
            haylen::lua::ContractValues::handOver(L, 4, {"parent"}, "\"haylen.tweens.Tweens\", which took it in \"animateTrack\"");
            storage.handCallbacks();
            const auto result = client.animateTrack(track, finished, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.cancel(tween);
            return 0;
        });
        // clang-format on
    }

    static int complete(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.complete(tween);
            return 0;
        });
        // clang-format on
    }

    static int pause(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.pause(tween);
            return 0;
        });
        // clang-format on
    }

    static int resume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.resume(tween);
            return 0;
        });
        // clang-format on
    }

    static int restart(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.restart(tween);
            return 0;
        });
        // clang-format on
    }

    static int reverse(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.reverse(tween);
            return 0;
        });
        // clang-format on
    }

    static int seek(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto seconds = haylen::lua::Stack::read<double>(L, 3);
            client.seek(tween, seconds);
            return 0;
        });
        // clang-format on
    }

    static int setProgress(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto progress = haylen::lua::Stack::read<float>(L, 3);
            client.setProgress(tween, progress);
            return 0;
        });
        // clang-format on
    }

    static int setTweenTimeScale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto scale = haylen::lua::Stack::read<float>(L, 3);
            client.setTweenTimeScale(tween, scale);
            return 0;
        });
        // clang-format on
    }

    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getState(tween);
            pushTweensTweensState(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancelTag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.cancelTag(tag);
            return 0;
        });
        // clang-format on
    }

    static int play(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = readTweensTweenObject(L, 2);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.tweens.Tweens\", which took it in \"play\"");
            const auto result = client.play(tween);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int overwrite(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tween = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.overwrite(tween);
            return 0;
        });
        // clang-format on
    }

    static int completeTag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readTweensTweensCompletion(L, 3);
            client.completeTag(tag, options);
            return 0;
        });
        // clang-format on
    }

    static int pauseTag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.pauseTag(tag);
            return 0;
        });
        // clang-format on
    }

    static int resumeTag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.resumeTag(tag);
            return 0;
        });
        // clang-format on
    }

    static int cancelAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.cancelAll();
            return 0;
        });
        // clang-format on
    }

    static int setTagTimeScale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto scale = haylen::lua::Stack::read<float>(L, 3);
            client.setTagTimeScale(tag, scale);
            return 0;
        });
        // clang-format on
    }

    static int getTagTimeScale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getTagTimeScale(tag);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCTweensTweensFinished(lua_State* L, const void* value) {
        pushTweensTweensFinished(L, haylen::core::ContractStruct::read<haylen::tweens::TweensClient::Finished>(value));
    }

    static void pushTweensTweensFinished(lua_State* L, const haylen::tweens::TweensClient::Finished& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.tween);
        lua_setfield(L, -2, "tween");
        haylen::lua::Stack::push(L, value.completed);
        lua_setfield(L, -2, "completed");
    }

    static void pushTweensTweensState(lua_State* L, const haylen::tweens::TweensClient::State& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.time);
        lua_setfield(L, -2, "time");
        haylen::lua::Stack::push(L, value.progress);
        lua_setfield(L, -2, "progress");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
        haylen::lua::Stack::push(L, value.timeScale);
        lua_setfield(L, -2, "timeScale");
        haylen::lua::Stack::push(L, value.paused);
        lua_setfield(L, -2, "paused");
        haylen::lua::Stack::push(L, value.reversed);
        lua_setfield(L, -2, "reversed");
    }

    [[nodiscard]] static haylen::core::ProcessModeSourceClient readCoreProcessModeSourceObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.core.ProcessModeSource", object)) {
            return haylen::core::ProcessModeSourceClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.core.ProcessModeSource", "Scripts call the objects of the interface \"haylen.core.ProcessModeSource\" and implement none. Scripts give a timer or a tween the mode of its owner through the `owner` of its options, and the engine follows the `processMode` of that owner, so no script implements a source. Implement it in the engine part of the plugin.");
        return haylen::core::ProcessModeSourceClient();
    }

    [[nodiscard]] static haylen::tweens::TweenClient readTweensTweenObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.tweens.Tween", object)) {
            return haylen::tweens::TweenClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.tweens.Tween", "Scripts call the objects of the interface \"haylen.tweens.Tween\" and implement none. Scripts make their tweens with `haylen.tween`, which hands them to the service, so no script implements one. Implement it in the engine part of the plugin.");
        return haylen::tweens::TweenClient();
    }

    [[nodiscard]] static haylen::tweens::TweenTrackClient readTweensTweenTrackObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.tweens.TweenTrack", object)) {
            return haylen::tweens::TweenTrackClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.tweens.TweenTrack", "Scripts call the objects of the interface \"haylen.tweens.TweenTrack\" and implement none. Scripts animate the fields of their tables and objects with `haylen.tween`, which writes them itself, so no script implements a track. Implement it in the engine part of the plugin.");
        return haylen::tweens::TweenTrackClient();
    }

    [[nodiscard]] static haylen::tweens::TweensClient::Completion readTweensTweensCompletion(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tweens::TweensClient::Completion result;
        haylen::lua::ContractValues::readField(L, table, "callbacks", [&] { result.callbacks = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::tweens::TweensClient::Options readTweensTweensOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tweens::TweensClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "from", [&] { result.from = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "to", [&] { result.to = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "delay", [&] { result.delay = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "ease", [&] { result.ease = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "interpolator", [&] { result.interpolator = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "motion", [&] { result.motion = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "motionParameters", [&] { result.motionParameters = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "repeatCount", [&] { result.repeatCount = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "repeatDelay", [&] { result.repeatDelay = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loopMode", [&] { result.loopMode = haylen::lua::Stack::read<haylen::tweens::LoopMode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "processMode", [&] { result.processMode = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = readCoreProcessModeSourceObject(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "unscaled", [&] { result.unscaled = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tag", [&] { result.tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "target", [&] { result.target = haylen::lua::ContractValues::readOwner(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::tweens
