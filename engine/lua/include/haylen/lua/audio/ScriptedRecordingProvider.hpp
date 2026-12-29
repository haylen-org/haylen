// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8458abb76a26ea3697842d39e51e21efc4c907f967071160dac9a3e915506cfe`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/audio/RecordingClient.hpp"
#include "haylen/audio/RecordingProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The provider of the interface `haylen.audio.Recording` that a Lua table gives, calling the method of the table with the name of each function. One opening of the audio input, which the engine starts once it read its format and stops and releases when the app closes the input. The start and the stop never fail, and a recording that stops working after it opened says why through `getFailure`.
class ScriptedRecordingProvider final : public haylen::audio::RecordingProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRecordingProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.audio.Recording";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getFormat", "start", "stop", "getFailure"});
    }

    [[nodiscard]] haylen::audio::RecordingClient::Format getFormat() noexcept override {
        haylen::audio::RecordingClient::Format result{};
        try {
            // clang-format off
            runMethod("getFormat", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readAudioRecordingFormat(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void start() noexcept override {
        try {
            // clang-format off
            runMethod("start", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void stop() noexcept override {
        try {
            // clang-format off
            runMethod("stop", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::audio::RecordingClient::Failure getFailure() noexcept override {
        results.clear();
        haylen::audio::RecordingClient::Failure result{};
        try {
            // clang-format off
            runMethod("getFailure", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readAudioRecordingFailure(L, -1, results);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                static_cast<void>(tryMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                }));
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    [[nodiscard]] static haylen::audio::RecordingClient::Failure readAudioRecordingFailure(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::RecordingClient::Failure result;
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::audio::RecordingClient::Format readAudioRecordingFormat(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::RecordingClient::Format result;
        haylen::lua::ContractValues::readField(L, table, "sampleRate", [&] { result.sampleRate = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "channels", [&] { result.channels = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::audio
