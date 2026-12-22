// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `f9b2ce811bfbfaa03ecb92e4a6d2bc3074c6cb3e97a1162a13db32dfe0cfa475`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/content/UpdateScreenClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::content {

// The client of the service `haylen.content.UpdateScreens`, which calls the table of its provider. The screens that plugins add, which show the content that the start of the app waits for in place of the screen that the engine draws: the progress of its download and, after a failure, its reason with the actions of the person. The screen added last shows, the screen of the engine shows while no plugin added one, and it shows in place of a screen whose function fails, with the failure in the log. A screen hears the input of the player through `haylen.input.Filters`.
class UpdateScreensClient final {
  public:
    // What the person asks after the content failed to come.
    enum class Action : std::uint32_t {
        Retry,
        Quit,
    };

    static constexpr std::string_view kName = "haylen.content.UpdateScreens";

    UpdateScreensClient() = default;
    explicit UpdateScreensClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentUpdateScreensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(UpdateScreenClient screen, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, screen.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle screen) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, screen, failure.getError());
        failure.check(code, kName, "remove");
    }

    void perform(UpdateScreensClient::Action action) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->perform(self, static_cast<std::uint32_t>(action), failure.getError());
        failure.check(code, kName, "perform");
    }

  private:
    const HaylenContentUpdateScreensTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::UpdateScreensClient::Action> : EnumTable<haylen::content::UpdateScreensClient::Action> {
    static constexpr std::array<Entry, 2> kNames{{{"retry", Value::Retry}, {"quit", Value::Quit}}};
};

} // namespace haylen::core
