// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `00ef294e26ddb2f30585c24424661ba106b783fc6b69b8103e0b52b7748b3599`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::debug {

// The client of the interface `haylen.debug.DebugWindow`, which calls the table of its provider. A window of the debug tools, which shows in the debug layer of the UI, over every other layer, with the look of the debug theme, a title bar that moves it and closes it and a body that scrolls. The window gives the nodes of its body as the trees of `haylen.ui` and hears what they report.
class DebugWindowClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.DebugWindow";

    DebugWindowClient() = default;
    explicit DebugWindowClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugDebugWindowTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getTitle() const noexcept {
        return core::ContractValues::fromC(table->getTitle(self));
    }

    [[nodiscard]] bool isShown() const noexcept {
        return table->isShown(self);
    }

    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return table->getRevision(self);
    }

    [[nodiscard]] std::string_view getBody() const {
        HaylenString result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBody(self, &result, failure.getError());
        failure.check(code, kName, "getBody");
        return core::ContractValues::fromC(result);
    }

    void hear(std::string_view node, std::string_view event) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->hear(self, core::ContractValues::toC(node), core::ContractValues::toC(event), failure.getError());
        failure.check(code, kName, "hear");
    }

    void close() const noexcept {
        table->close(self);
    }

  private:
    const HaylenDebugDebugWindowTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
