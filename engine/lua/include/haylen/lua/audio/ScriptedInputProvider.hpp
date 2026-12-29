// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3959a0e5147f227ae3c23d5b10e1879796b7e4d253c32ab5cd6057f0df9cc704`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/audio/InputClient.hpp"
#include "haylen/audio/InputProvider.hpp"
#include "haylen/audio/RecordingClient.hpp"
#include "haylen/audio/SinkClient.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/audio/ScriptedRecordingProvider.hpp"

namespace haylen::lua::audio {

// The provider of the service `haylen.audio.Input` that a Lua table gives, calling the method of the table with the name of each function. The audio input of the app, such as the microphone of the device, which a plugin of the microphone provides together with its permission, since the engine owns no permission. A recording writes into the sink of the engine from the thread that records, and the audio session of the app records while a recording is open, as a call when it processes the voice.
class ScriptedInputProvider final : public haylen::audio::InputProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedInputProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.audio.Input";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"open"});
    }

    [[nodiscard]] haylen::audio::RecordingClient open(const haylen::audio::InputClient::Request& request, haylen::audio::SinkClient sink) override {
        haylen::lua::ContractValues::Lent lent;
        haylen::audio::RecordingClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            pushAudioInputRequest(L, request);
            haylen::lua::ContractValues::pushObject(L, sink.getObject(), "haylen.audio.Sink", &lent);
            callMethod(L, 2, 1);
            result = readAudioRecordingObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"open\" of \"haylen.audio.Input\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static void pushAudioInputRequest(lua_State* L, const haylen::audio::InputClient::Request& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
        haylen::lua::Stack::push(L, value.processing);
        lua_setfield(L, -2, "processing");
    }

    [[nodiscard]] static haylen::audio::RecordingClient readAudioRecordingObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.Recording", object)) {
            return haylen::audio::RecordingClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::audio::ScriptedRecordingProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.audio.Recording", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::audio::RecordingClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.Recording");
        return haylen::audio::RecordingClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::audio
