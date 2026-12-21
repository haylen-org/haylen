// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `92d6b27f4454230534337749f5334eac073e38d522a45eb376a3a7fc85069e64`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.Inspector`, which calls the table of its provider. The inspector, which lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects of the app by path, such as `scenes.1`, and shows them in its window, in development runs and wherever the setting `debug.console` of `haylen.json` turns it on.
class InspectorClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.Inspector";

    InspectorClient() = default;
    explicit InspectorClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugInspectorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setVisible(bool visible) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVisible(self, visible, failure.getError());
        failure.check(code, kName, "setVisible");
    }

    [[nodiscard]] bool isVisible() const noexcept {
        return table->isVisible(self);
    }

    [[nodiscard]] std::string_view list(std::string_view path) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->list(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "list");
        return haylen::core::ContractValues::fromC(result);
    }

    void set(std::string_view path, std::string_view value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "set");
    }

  private:
    const HaylenDebugInspectorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
