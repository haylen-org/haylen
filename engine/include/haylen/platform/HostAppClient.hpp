// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e5c192660c162b9d66477b8188512f10dc4136954557f9698902767a2999c180`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.HostApp`, which calls the table of its provider. The app that runs this app inside it, with which this app exchanges messages.
class HostAppClient final {
  public:
    // A message of the app around this one, valid while the listener runs.
    struct Message {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_HOST_APP_MESSAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.HostApp.Message";

        std::string_view name{};
        std::string_view data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformHostAppMessage toC(const Message& value) noexcept {
            HaylenPlatformHostAppMessage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Message fromC(const HaylenPlatformHostAppMessage& value) noexcept {
            Message result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.HostApp";
    static constexpr std::string_view kAbsent = "No other app runs this app inside it.";

    HostAppClient() = default;
    explicit HostAppClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformHostAppTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void send(std::string_view name, std::string_view data) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
    }

    HaylenHandle listen(HaylenCallback listener, HaylenOwner owner) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(listener);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->listen(self, listener, owner, &result, failure.getError());
        failure.check(code, kName, "listen");
        return result;
    }

    void removeListener(HaylenHandle listener) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeListener(self, listener, failure.getError());
        failure.check(code, kName, "removeListener");
    }

  private:
    const HaylenPlatformHostAppTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
