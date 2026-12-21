// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `70c96c9ff9045b159f0058b3dfb7e519f31a1843574f1bee0474f0059ba77c63`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/LoopMode.hpp"
#include "haylen/tweens/TweensClient.hpp"

namespace haylen::lua::tweens {

// The client of the service `haylen.tweens.Tweens` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
class TweensClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Tweens";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 10> methods{{
            {"animate", &animate},
            {"cancel", &cancel},
            {"complete", &complete},
            {"pause", &pause},
            {"resume", &resume},
            {"cancelTag", &cancelTag},
            {"setTimeScale", &setTimeScale},
            {"getTimeScale", &getTimeScale},
            {"getCount", &getCount},
            {nullptr, nullptr},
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
            const auto finished = haylen::lua::ContractValues::readCallback(L, 4, &pushCTweensTweensFinished);
            const auto options = readTweensTweensOptions(L, 5, storage);
            const auto result = client.animate(object, property, finished, options);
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

    static int setTimeScale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto scale = haylen::lua::Stack::read<float>(L, 3);
            client.setTimeScale(tag, scale);
            return 0;
        });
        // clang-format on
    }

    static int getTimeScale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getTimeScale(tag);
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
        pushTweensTweensFinished(L, haylen::tweens::TweensClient::Finished::fromC(*static_cast<const HaylenTweensTweensFinished*>(value)));
    }

    static void pushTweensTweensFinished(lua_State* L, const haylen::tweens::TweensClient::Finished& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.tween);
        lua_setfield(L, -2, "tween");
        haylen::lua::Stack::push(L, value.completed);
        lua_setfield(L, -2, "completed");
    }

    [[nodiscard]] static haylen::tweens::TweensClient::Options readTweensTweensOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tweens::TweensClient::Options result;
        lua_getfield(L, table, "from");
        if (!lua_isnil(L, -1)) {
            result.from = haylen::lua::VariantConverter::read(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "to");
        if (!lua_isnil(L, -1)) {
            result.to = haylen::lua::VariantConverter::read(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "duration");
        if (!lua_isnil(L, -1)) {
            result.duration = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "delay");
        if (!lua_isnil(L, -1)) {
            result.delay = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "ease");
        if (!lua_isnil(L, -1)) {
            result.ease = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "repeatCount");
        if (!lua_isnil(L, -1)) {
            result.repeatCount = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "loopMode");
        if (!lua_isnil(L, -1)) {
            result.loopMode = haylen::lua::Stack::read<haylen::tweens::LoopMode>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "processMode");
        if (!lua_isnil(L, -1)) {
            result.processMode = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "unscaled");
        if (!lua_isnil(L, -1)) {
            result.unscaled = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "tag");
        if (!lua_isnil(L, -1)) {
            result.tag = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "target");
        if (!lua_isnil(L, -1)) {
            result.target = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::tweens
