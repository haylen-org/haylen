// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `87dc69137fe260d8c1db311ea6f2951d7873565f96129563c59d59e5dc6b452d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/Direction.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::lua::scenes {

// The client of the service `haylen.scenes.Scenes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
class ScenesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.Scenes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 24> methods{{
            {"push", &push}, {"replace", &replace}, {"completeLoad", &completeLoad}, {"failLoad", &failLoad}, {"setLoadProgress", &setLoadProgress}, {"pop", &pop}, {"getOwner", &getOwner}, {"getTree", &getTree}, {"getDepth", &getDepth}, {"isTransitioning", &isTransitioning}, {"pushScene", &pushScene}, {"replaceScene", &replaceScene}, {"makeScene", &makeScene}, {"lendScene", &lendScene}, {"describe", &describe}, {"popTo", &popTo}, {"preload", &preload}, {"cancelPreload", &cancelPreload}, {"isPreloaded", &isPreloaded}, {"clear", &clear}, {"getScene", &getScene}, {"getLoadingViewOpacity", &getLoadingViewOpacity}, {"makeEffect", &makeEffect}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readScenesScenesChange(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 3, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"push\"");
            storage.handCallbacks();
            const auto result = client.push(type, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int replace(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readScenesScenesChange(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 3, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"replace\"");
            storage.handCallbacks();
            const auto result = client.replace(type, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int completeLoad(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.completeLoad(scene);
            return 0;
        });
        // clang-format on
    }

    static int failLoad(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.failLoad(scene, message);
            return 0;
        });
        // clang-format on
    }

    static int setLoadProgress(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto value = haylen::lua::Stack::read<float>(L, 3);
            const auto message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            client.setLoadProgress(scene, value, message);
            return 0;
        });
        // clang-format on
    }

    static int pop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readScenesScenesChange(L, 2, storage);
            haylen::lua::ContractValues::handOver(L, 2, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"pop\"");
            storage.handCallbacks();
            client.pop(options);
            return 0;
        });
        // clang-format on
    }

    static int getOwner(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getOwner(scene);
            haylen::lua::ContractValues::pushOwner(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTree(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto dimension = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.getTree(scene, dimension);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDepth(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getDepth();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isTransitioning(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isTransitioning();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int pushScene(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto scene = readScenesSceneObject(L, 2);
            const auto options = readScenesScenesChange(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.scenes.Scenes\", which took it in \"pushScene\"");
            haylen::lua::ContractValues::handOver(L, 3, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"pushScene\"");
            storage.handCallbacks();
            client.pushScene(scene, options);
            return 0;
        });
        // clang-format on
    }

    static int replaceScene(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto scene = readScenesSceneObject(L, 2);
            const auto options = readScenesScenesChange(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.scenes.Scenes\", which took it in \"replaceScene\"");
            haylen::lua::ContractValues::handOver(L, 3, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"replaceScene\"");
            storage.handCallbacks();
            client.replaceScene(scene, options);
            return 0;
        });
        // clang-format on
    }

    static int makeScene(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.makeScene(type);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.scenes.Scene");
            return 1;
        });
        // clang-format on
    }

    static int lendScene(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.lendScene(scene);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.scenes.Scene");
            return 1;
        });
        // clang-format on
    }

    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = readScenesSceneObject(L, 2);
            const auto result = client.describe(scene);
            pushScenesScenesDescription(L, result);
            return 1;
        });
        // clang-format on
    }

    static int popTo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto level = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto options = readScenesScenesChange(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 3, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"popTo\"");
            storage.handCallbacks();
            client.popTo(level, options);
            return 0;
        });
        // clang-format on
    }

    static int preload(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto scene = readScenesSceneObject(L, 2);
            const auto options = readScenesScenesChange(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.scenes.Scenes\", which took it in \"preload\"");
            haylen::lua::ContractValues::handOver(L, 3, {"custom"}, "\"haylen.scenes.Scenes\", which took it in \"preload\"");
            storage.handCallbacks();
            client.preload(scene, options);
            return 0;
        });
        // clang-format on
    }

    static int cancelPreload(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = readScenesSceneObject(L, 2);
            client.cancelPreload(scene);
            return 0;
        });
        // clang-format on
    }

    static int isPreloaded(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = readScenesSceneObject(L, 2);
            const auto result = client.isPreloaded(scene);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int clear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.clear();
            return 0;
        });
        // clang-format on
    }

    static int getScene(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getScene(index);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.scenes.Scene");
            return 1;
        });
        // clang-format on
    }

    static int getLoadingViewOpacity(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getLoadingViewOpacity();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int makeEffect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readScenesScenesEffectOptions(L, 3);
            const auto result = client.makeEffect(name, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.scenes.Transition");
            return 1;
        });
        // clang-format on
    }

    static void pushCScenesScenesEnded(lua_State* L, const void* value) {
        pushScenesScenesEnded(L, haylen::core::ContractStruct::read<haylen::scenes::ScenesClient::Ended>(value));
    }

    static void pushScenesScenesDescription(lua_State* L, const haylen::scenes::ScenesClient::Description& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.scene);
        lua_setfield(L, -2, "scene");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.progress);
        lua_setfield(L, -2, "progress");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.takingInput);
        lua_setfield(L, -2, "takingInput");
    }

    static void pushScenesScenesEnded(lua_State* L, const haylen::scenes::ScenesClient::Ended& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static haylen::scenes::SceneClient readScenesSceneObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.scenes.Scene", object)) {
            return haylen::scenes::SceneClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.scenes.Scene", "Scripts call the objects of the interface \"haylen.scenes.Scene\" and implement none. Scripts hand the tables of their scenes to `haylen.scene`, which lends them to the service, so no script implements one. Implement it in the engine part of the plugin.");
        return haylen::scenes::SceneClient();
    }

    [[nodiscard]] static haylen::scenes::ScenesClient::Change readScenesScenesChange(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::ScenesClient::Change result;
        haylen::lua::ContractValues::readField(L, table, "parameters", [&] { result.parameters = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transition", [&] { result.transition = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "seconds", [&] { result.seconds = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "easing", [&] { result.easing = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "custom", [&] { result.custom = readScenesTransitionObject(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "inputDuringChange", [&] { result.inputDuringChange = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "motionReduction", [&] { result.motionReduction = haylen::lua::Stack::read<haylen::core::MotionReduction>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "ended", [&] { result.ended = haylen::lua::ContractValues::readCallback(L, -1, &pushCScenesScenesEnded, storage); });
        return result;
    }

    [[nodiscard]] static haylen::scenes::ScenesClient::EffectOptions readScenesScenesEffectOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::ScenesClient::EffectOptions result;
        haylen::lua::ContractValues::readField(L, table, "direction", [&] { result.direction = haylen::lua::Stack::read<haylen::scenes::Direction>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "color", [&] { result.color = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::scenes::TransitionClient readScenesTransitionObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.scenes.Transition", object)) {
            return haylen::scenes::TransitionClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.scenes.Transition", "Scripts call the objects of the interface \"haylen.scenes.Transition\" and implement none. Scripts describe their transitions in the options of `haylen.scene`, which lends them to the service, so no script implements one. Implement it in the engine part of the plugin.");
        return haylen::scenes::TransitionClient();
    }
};

} // namespace haylen::lua::scenes
