// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `878672f150b66a91dc0e284f443ef91085209ca15e02b0aa4f68b07452f792dc`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// The client of the interface `haylen.xr.Runtime`, which calls the table of its provider. A runtime of XR, which a plugin adds to `Runtimes`: it tells whether it runs a mode of session and opens the sessions of that mode. The engine asks the runtimes in the order they were added, the last one first, so a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine.
class RuntimeClient final {
  public:
    // What a session shows.
    enum class Mode : std::uint32_t {
        Inline,
        ImmersiveVr,
        ImmersiveAr,
    };

    // Whether the runtime runs a mode, in the vocabulary of the answers of the system.
    enum class SupportState : std::uint32_t {
        Granted,
        Prompt,
        Denied,
        Unsupported,
    };

    // What an action of the app reads.
    enum class ActionType : std::uint32_t {
        Button,
        Axis,
        Vector,
    };

    // Whether the runtime runs a mode, which stays valid while the callback runs.
    struct Support {
        static constexpr std::uint64_t kType = HAYLEN_XR_RUNTIME_SUPPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Runtime.Support";

        RuntimeClient::SupportState state{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrRuntimeSupport toC(const Support& value) noexcept {
            HaylenXrRuntimeSupport result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Support fromC(const HaylenXrRuntimeSupport& value) noexcept {
            Support result;
            result.state = static_cast<RuntimeClient::SupportState>(value.state);
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    // A binding of an action of the action map of the app to a control of the controller of a hand.
    struct ActionBinding {
        static constexpr std::uint64_t kType = HAYLEN_XR_RUNTIME_ACTION_BINDING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Runtime.ActionBinding";

        std::string_view action{};
        RuntimeClient::ActionType type{};
        SessionClient::Handedness handedness{};
        std::string_view control{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrRuntimeActionBinding toC(const ActionBinding& value) noexcept {
            HaylenXrRuntimeActionBinding result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.action = haylen::core::ContractValues::toC(value.action);
            result.type = static_cast<std::uint32_t>(value.type);
            result.handedness = static_cast<std::uint32_t>(value.handedness);
            result.control = haylen::core::ContractValues::toC(value.control);
            return result;
        }
        [[nodiscard]] static ActionBinding fromC(const HaylenXrRuntimeActionBinding& value) noexcept {
            ActionBinding result;
            result.action = haylen::core::ContractValues::fromC(value.action);
            result.type = static_cast<RuntimeClient::ActionType>(value.type);
            result.handedness = static_cast<SessionClient::Handedness>(value.handedness);
            result.control = haylen::core::ContractValues::fromC(value.control);
            result.next = value.header.next;
            return result;
        }
    };

    // The session that an app asks for.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_XR_RUNTIME_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Runtime.Request";

        RuntimeClient::Mode mode{};
        SessionClient::Space space{};
        std::span<const HaylenString> required{};
        std::span<const HaylenString> optional{};
        std::span<const HaylenXrRuntimeActionBinding> actions{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrRuntimeRequest toC(const Request& value) noexcept {
            HaylenXrRuntimeRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.space = static_cast<std::uint32_t>(value.space);
            result.required = value.required.data();
            result.requiredCount = value.required.size();
            result.optional = value.optional.data();
            result.optionalCount = value.optional.size();
            result.actions = value.actions.data();
            result.actionsCount = value.actions.size();
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenXrRuntimeRequest& value) noexcept {
            Request result;
            result.mode = static_cast<RuntimeClient::Mode>(value.mode);
            result.space = static_cast<SessionClient::Space>(value.space);
            result.required = value.requiredCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.required, value.requiredCount);
            result.optional = value.optionalCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.optional, value.optionalCount);
            result.actions = value.actionsCount == 0 ? std::span<const HaylenXrRuntimeActionBinding>() : std::span<const HaylenXrRuntimeActionBinding>(value.actions, value.actionsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Runtime";

    RuntimeClient() = default;
    explicit RuntimeClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrRuntimeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getName == nullptr) {
            return "the function \"getName\"";
        }
        if (table->getSupport == nullptr) {
            return "the function \"getSupport\"";
        }
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    void getSupport(RuntimeClient::Mode mode, HaylenCallback done) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSupport(self, static_cast<std::uint32_t>(mode), done, failure.getError());
        failure.check(code, kName, "getSupport");
    }

    [[nodiscard]] SessionClient open(const RuntimeClient::Request& request, HaylenCallback events, TrackingClient tracking) const {
        const HaylenXrRuntimeRequest requestValue = RuntimeClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &requestValue, events, tracking.getObject(), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<SessionClient>(result, kName, "open");
        return SessionClient(result);
    }

  private:
    const HaylenXrRuntimeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::RuntimeClient::Mode> : EnumTable<haylen::xr::RuntimeClient::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"inline", Value::Inline}, {"immersiveVr", Value::ImmersiveVr}, {"immersiveAr", Value::ImmersiveAr}}};
};

template <> struct EnumNames<haylen::xr::RuntimeClient::SupportState> : EnumTable<haylen::xr::RuntimeClient::SupportState> {
    static constexpr std::array<Entry, 4> kNames{{{"granted", Value::Granted}, {"prompt", Value::Prompt}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}}};
};

template <> struct EnumNames<haylen::xr::RuntimeClient::ActionType> : EnumTable<haylen::xr::RuntimeClient::ActionType> {
    static constexpr std::array<Entry, 3> kNames{{{"button", Value::Button}, {"axis", Value::Axis}, {"vector", Value::Vector}}};
};

} // namespace haylen::core
