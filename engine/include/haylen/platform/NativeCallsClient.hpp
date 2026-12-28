// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6795856dfc817128ccf0ce7bbc18dfe0400c4cdb3a5e636157826f736f5f8b34`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.NativeCalls`, which calls the table of its provider. The native parts of plugins in the language of the platform, such as Swift, Kotlin or JavaScript, which answer the calls of apps through `haylen.platform.NativeReplies` from any thread. A runtime provides it where its platform runs such parts, and the engine answers every call of a platform without it with the code `noHandler`, after the handlers of `haylen.platform.BridgeHandlers` had their turn.
class NativeCallsClient final {
  public:
    // The plugins whose native part the platform loaded.
    struct Plugins {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_CALLS_PLUGINS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeCalls.Plugins";

        std::span<const HaylenString> ids{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeCallsPlugins toC(const Plugins& value) noexcept {
            HaylenPlatformNativeCallsPlugins result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ids = value.ids.data();
            result.idsCount = value.ids.size();
            return result;
        }
        [[nodiscard]] static Plugins fromC(const HaylenPlatformNativeCallsPlugins& value) noexcept {
            Plugins result;
            result.ids = value.idsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.ids, value.idsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A call of an app to the native part of a plugin.
    struct Call {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_CALLS_CALL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeCalls.Call";

        std::uint64_t id{};
        std::string_view method{};
        std::string_view params{};
        std::span<const HaylenBytes> buffers{};
        std::span<varn_dataview* const> views{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeCallsCall toC(const Call& value) noexcept {
            HaylenPlatformNativeCallsCall result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.method = haylen::core::ContractValues::toC(value.method);
            result.params = haylen::core::ContractValues::toC(value.params);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.views = value.views.data();
            result.viewsCount = value.views.size();
            return result;
        }
        [[nodiscard]] static Call fromC(const HaylenPlatformNativeCallsCall& value) noexcept {
            Call result;
            result.id = value.id;
            result.method = haylen::core::ContractValues::fromC(value.method);
            result.params = haylen::core::ContractValues::fromC(value.params);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.views = value.viewsCount == 0 ? std::span<varn_dataview* const>() : std::span<varn_dataview* const>(value.views, value.viewsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeCalls";
    static constexpr std::string_view kAbsent = "This platform runs no native parts of plugins in its own language.";

    NativeCallsClient() = default;
    explicit NativeCallsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeCallsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] NativeCallsClient::Plugins getPlugins() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenPlatformNativeCallsPlugins result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPlugins(self, &result, failure.getError());
        failure.check(code, kName, "getPlugins");
        return NativeCallsClient::Plugins::fromC(result);
    }

    void dispatch(const NativeCallsClient::Call& call) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformNativeCallsCall callValue = NativeCallsClient::Call::toC(call);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dispatch(self, &callValue, failure.getError());
        failure.check(code, kName, "dispatch");
    }

    void cancel(std::uint64_t id) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, id, failure.getError());
        failure.check(code, kName, "cancel");
    }

    void reportError(std::string_view report) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reportError(self, haylen::core::ContractValues::toC(report), failure.getError());
        failure.check(code, kName, "reportError");
    }

    void deliver(std::string_view event, std::string_view payload) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->deliver(self, haylen::core::ContractValues::toC(event), haylen::core::ContractValues::toC(payload), failure.getError());
        failure.check(code, kName, "deliver");
    }

  private:
    const HaylenPlatformNativeCallsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
