// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `a5b5f7f71412ed7b3711aeb0e421257b399733f1436310292c53407601953cfd`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/ErrorScreenClient.hpp"

namespace haylen::core {

// The client of the service `haylen.core.ErrorScreens`, which calls the table of its provider. The screens that plugins add, which show the error that stopped the app in place of the screen that the engine draws. The screen added last shows each error, the screen of the engine shows while no plugin added one, and it shows in place of a screen whose function fails, with the failure in the log. A screen hears the input of the player through `haylen.input.Filters` and copies the report through `haylen.platform.Clipboard`.
class ErrorScreensClient final {
  public:
    // What the person asks of the app that stopped.
    enum class Action : std::uint32_t {
        Restart,
        Back,
        Close,
    };

    static constexpr std::string_view kName = "haylen.core.ErrorScreens";

    ErrorScreensClient() = default;
    explicit ErrorScreensClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreErrorScreensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(ErrorScreenClient screen, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, screen.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle screen) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, screen, failure.getError());
        failure.check(code, kName, "remove");
    }

    void perform(ErrorScreensClient::Action action) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->perform(self, static_cast<std::uint32_t>(action), failure.getError());
        failure.check(code, kName, "perform");
    }

  private:
    const HaylenCoreErrorScreensTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::ErrorScreensClient::Action> : EnumTable<haylen::core::ErrorScreensClient::Action> {
    static constexpr std::array<Entry, 3> kNames{{{"restart", Value::Restart}, {"back", Value::Back}, {"close", Value::Close}}};
};

} // namespace haylen::core
