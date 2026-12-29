// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fc63ab44b9b51d65ff91e2b0b59b940dac84342b6f4b1499d43738056c3cf928`.
#pragma once

#include <array>
#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/xr/ScriptedSessionProvider.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimeProvider.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::lua::xr {

// The provider of the interface `haylen.xr.Runtime` that a Lua table gives, calling the method of the table with the name of each function. A runtime of XR, which a plugin adds to `Runtimes`: it tells whether it runs a mode of session and opens the sessions of that mode. The engine asks the runtimes in the order they were added, the last one first, so a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine.
class ScriptedRuntimeProvider final : public haylen::xr::RuntimeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRuntimeProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Runtime";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getName", "getSupport", "open"});
    }

    [[nodiscard]] std::string_view getName() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getName", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override {
        // clang-format off
        runMethod("getSupport", [&](lua_State* L) {
            haylen::lua::Stack::push(L, mode);
            haylen::lua::ContractValues::pushCallback(L, done, &callXrRuntimeSupport);
            callCompleting(L, "getSupport", 2, kXrRuntimeSupportFailure);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override {
        haylen::lua::ContractValues::Lent lent;
        haylen::xr::SessionClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            pushXrRuntimeRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, events, &callXrSessionEvent);
            haylen::lua::ContractValues::pushObject(L, tracking.getObject(), "haylen.xr.Tracking", &lent);
            callMethod(L, 3, 1);
            result = readXrSessionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"open\" of \"haylen.xr.Runtime\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static constexpr std::array<std::string_view, 2> kXrRuntimeSupportFailureStates{"denied", "unsupported"};
    static constexpr FailedAnswer kXrRuntimeSupportFailure{.holder = nullptr, .state = "state", .states = kXrRuntimeSupportFailureStates, .code = nullptr, .message = "reason", .data = nullptr};

    static void callXrRuntimeSupport(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::xr::RuntimeClient::Support value = readXrRuntimeSupport(L, index, storage);
        const HaylenXrRuntimeSupport converted = haylen::xr::RuntimeClient::Support::toC(value);
        callback.invoke(converted.header);
    }

    static void callXrSessionEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::xr::SessionClient::Event value = readXrSessionEvent(L, index, storage);
        const HaylenXrSessionEvent converted = haylen::xr::SessionClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushXrRuntimeActionBinding(lua_State* L, const haylen::xr::RuntimeClient::ActionBinding& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.action);
        lua_setfield(L, -2, "action");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.handedness);
        lua_setfield(L, -2, "handedness");
        haylen::lua::Stack::push(L, value.control);
        lua_setfield(L, -2, "control");
    }

    static void pushXrRuntimeActionBindingList(lua_State* L, std::span<const HaylenXrRuntimeActionBinding> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushXrRuntimeActionBinding(L, haylen::xr::RuntimeClient::ActionBinding::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushXrRuntimeRequest(lua_State* L, const haylen::xr::RuntimeClient::Request& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.mode);
        lua_setfield(L, -2, "mode");
        haylen::lua::Stack::push(L, value.space);
        lua_setfield(L, -2, "space");
        pushStringList(L, value.required);
        lua_setfield(L, -2, "required");
        pushStringList(L, value.optional);
        lua_setfield(L, -2, "optional");
        pushXrRuntimeActionBindingList(L, value.actions);
        lua_setfield(L, -2, "actions");
    }

    [[nodiscard]] static haylen::xr::RuntimeClient::Support readXrRuntimeSupport(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::RuntimeClient::Support result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::platform::AnswerState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reason", [&] { result.reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Event readXrSessionEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::xr::SessionClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::xr::SessionClient::State>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient readXrSessionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Session", object)) {
            return haylen::xr::SessionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::xr::ScriptedSessionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.xr.Session", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::xr::SessionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Session");
        return haylen::xr::SessionClient();
    }

    haylen::lua::ContractValues::Storage results;
    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::xr
