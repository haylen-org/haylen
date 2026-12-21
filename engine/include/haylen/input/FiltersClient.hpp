// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `d269d6bf4665f74eb48ba65f32a8e0bfce54dd2793b262704fd592392708ab4d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/FilterClient.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Filters`, which calls the table of its provider. The filters that plugins add, which hear the input of the player as it arrives, in the order they were added, before the input, the UI and the app read it, such as a plugin that turns the keys of a remote into commands of its own. The edits of native text fields reach their fields, and gamepads and the devices of plugins are read as state, so filters never receive them.
class FiltersClient final {
  public:
    static constexpr std::string_view kName = "haylen.input.Filters";

    FiltersClient() = default;
    explicit FiltersClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputFiltersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(FilterClient filter, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, filter.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle filter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, filter, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenInputFiltersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
