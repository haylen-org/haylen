// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `71f2bc7fb6b9314b7b2c0e5c204d1c7642d2391851832c75414b0094e4706645`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "haylen/tweens/TweensProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the service `haylen.tweens.Tweens` that a Lua table gives, calling the method of the table with the name of each function. The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
class ScriptedTweensProvider final : public haylen::tweens::TweensProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTweensProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Tweens";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"animate", "animateTrack", "cancel", "complete", "pause", "resume", "restart", "reverse", "seek", "setProgress", "setTweenTimeScale", "getState", "cancelTag", "play", "overwrite", "completeTag", "pauseTag", "resumeTag", "cancelAll", "setTagTimeScale", "getTagTimeScale", "getCount"});
    }

    [[nodiscard]] HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const haylen::tweens::TweensClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("animate", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, object);
            haylen::lua::Stack::push(L, property);
            haylen::lua::ContractValues::pushCallback(L, finished, &callTweensTweensFinished);
            pushTweensTweensOptions(L, options);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle animateTrack(haylen::tweens::TweenTrackClient track, HaylenCallback finished, const haylen::tweens::TweensClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("animateTrack", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, track.getObject(), "haylen.tweens.TweenTrack");
            haylen::lua::ContractValues::pushCallback(L, finished, &callTweensTweensFinished);
            pushTweensTweensOptions(L, options);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancel(HaylenHandle tween) override {
        // clang-format off
        runMethod("cancel", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void complete(HaylenHandle tween) override {
        // clang-format off
        runMethod("complete", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void pause(HaylenHandle tween) override {
        // clang-format off
        runMethod("pause", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void resume(HaylenHandle tween) override {
        // clang-format off
        runMethod("resume", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void restart(HaylenHandle tween) override {
        // clang-format off
        runMethod("restart", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void reverse(HaylenHandle tween) override {
        // clang-format off
        runMethod("reverse", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void seek(HaylenHandle tween, double seconds) override {
        // clang-format off
        runMethod("seek", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            haylen::lua::Stack::push(L, seconds);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setProgress(HaylenHandle tween, float progress) override {
        // clang-format off
        runMethod("setProgress", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            haylen::lua::Stack::push(L, progress);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setTweenTimeScale(HaylenHandle tween, float scale) override {
        // clang-format off
        runMethod("setTweenTimeScale", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            haylen::lua::Stack::push(L, scale);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::tweens::TweensClient::State getState(HaylenHandle tween) override {
        haylen::tweens::TweensClient::State result{};
        // clang-format off
        runMethod("getState", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 1);
            result = readTweensTweensState(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancelTag(std::string_view tag) override {
        // clang-format off
        runMethod("cancelTag", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tag);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle play(haylen::tweens::TweenClient tween) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("play", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, tween.getObject(), "haylen.tweens.Tween");
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void overwrite(HaylenHandle tween) override {
        // clang-format off
        runMethod("overwrite", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tween);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void completeTag(std::string_view tag, const haylen::tweens::TweensClient::Completion& options) override {
        // clang-format off
        runMethod("completeTag", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tag);
            pushTweensTweensCompletion(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void pauseTag(std::string_view tag) override {
        // clang-format off
        runMethod("pauseTag", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tag);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void resumeTag(std::string_view tag) override {
        // clang-format off
        runMethod("resumeTag", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tag);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void cancelAll() override {
        // clang-format off
        runMethod("cancelAll", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void setTagTimeScale(std::string_view tag, float scale) override {
        // clang-format off
        runMethod("setTagTimeScale", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tag);
            haylen::lua::Stack::push(L, scale);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] float getTagTimeScale(std::string_view tag) noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getTagTimeScale", [&](lua_State* L) {
                haylen::lua::Stack::push(L, tag);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void callTweensTweensFinished(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        const haylen::tweens::TweensClient::Finished value = readTweensTweensFinished(L, index);
        const HaylenTweensTweensFinished converted = haylen::tweens::TweensClient::Finished::toC(value);
        callback.invoke(converted.header);
    }

    static void pushTweensTweensCompletion(lua_State* L, const haylen::tweens::TweensClient::Completion& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.callbacks);
        lua_setfield(L, -2, "callbacks");
    }

    static void pushTweensTweensOptions(lua_State* L, const haylen::tweens::TweensClient::Options& value) {
        lua_createtable(L, 0, 17);
        haylen::lua::VariantConverter::push(L, value.from);
        lua_setfield(L, -2, "from");
        haylen::lua::VariantConverter::push(L, value.to);
        lua_setfield(L, -2, "to");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
        haylen::lua::Stack::push(L, value.delay);
        lua_setfield(L, -2, "delay");
        haylen::lua::Stack::push(L, value.ease);
        lua_setfield(L, -2, "ease");
        haylen::lua::Stack::push(L, value.interpolator);
        lua_setfield(L, -2, "interpolator");
        haylen::lua::Stack::push(L, value.motion);
        lua_setfield(L, -2, "motion");
        haylen::lua::VariantConverter::push(L, value.motionParameters);
        lua_setfield(L, -2, "motionParameters");
        haylen::lua::Stack::push(L, value.repeatCount);
        lua_setfield(L, -2, "repeatCount");
        haylen::lua::Stack::push(L, value.repeatDelay);
        lua_setfield(L, -2, "repeatDelay");
        haylen::lua::Stack::push(L, value.loopMode);
        lua_setfield(L, -2, "loopMode");
        haylen::lua::Stack::push(L, value.processMode);
        lua_setfield(L, -2, "processMode");
        haylen::lua::ContractValues::pushObject(L, value.parent.getObject(), "haylen.core.ProcessModeSource");
        lua_setfield(L, -2, "parent");
        haylen::lua::Stack::push(L, value.unscaled);
        lua_setfield(L, -2, "unscaled");
        haylen::lua::Stack::push(L, value.tag);
        lua_setfield(L, -2, "tag");
        haylen::lua::ContractValues::pushOwner(L, value.target);
        lua_setfield(L, -2, "target");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::tweens::TweensClient::Finished readTweensTweensFinished(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tweens::TweensClient::Finished result;
        haylen::lua::ContractValues::readField(L, table, "tween", [&] { result.tween = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "completed", [&] { result.completed = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::tweens::TweensClient::State readTweensTweensState(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tweens::TweensClient::State result;
        haylen::lua::ContractValues::readField(L, table, "time", [&] { result.time = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "progress", [&] { result.progress = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "timeScale", [&] { result.timeScale = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "paused", [&] { result.paused = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reversed", [&] { result.reversed = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::tweens
