// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `2e5425b559af75f412945ee6472250b3190108913642a329236584cda27485c2`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::debug {

// The client of the interface `haylen.debug.InspectorRoot`, which calls the table of its provider. A root of the inspector that a plugin adds, such as the values of the runtime of a language, which lists and edits the values under it by the keys of a path after the name of the root.
class InspectorRootClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.InspectorRoot";

    InspectorRootClient() = default;
    explicit InspectorRootClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugInspectorRootTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->summarize == nullptr) {
            return "the function \"summarize\"";
        }
        if (table->list == nullptr) {
            return "the function \"list\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view summarize() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->summarize(self, &result, failure.getError());
        failure.check(code, kName, "summarize");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view list(std::string_view path) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "list");
        return haylen::core::ContractValues::fromC(result);
    }

    void set(std::string_view path, std::string_view value) const {
        if (table->set == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The value is read only.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "set");
    }

    void highlight(std::string_view path) const noexcept {
        if (table->highlight == nullptr) {
            return;
        }
        table->highlight(self, haylen::core::ContractValues::toC(path));
    }

  private:
    const HaylenDebugInspectorRootTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
