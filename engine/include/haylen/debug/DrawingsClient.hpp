// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `de017f3a8d679bd5608aa3a108b6239ce1223cca1acc89608fde77f53be8fbf1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DrawerClient.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.Drawings`, which calls the table of its provider. The debug drawings, which draw over every canvas and view of the app by name while they are on, such as `physics2d` for the bodies of the physics worlds and `bounds2d` for the outlines of the sprites. A drawing is on or off by its name, and the drawers that plugins add draw it.
class DrawingsClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.Drawings";

    DrawingsClient() = default;
    explicit DrawingsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugDrawingsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, DrawerClient drawer, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, core::ContractValues::toC(name), drawer.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle drawer) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, drawer, failure.getError());
        failure.check(code, kName, "remove");
    }

    void enable(std::string_view name) const noexcept {
        table->enable(self, core::ContractValues::toC(name));
    }

    void disable(std::string_view name) const noexcept {
        table->disable(self, core::ContractValues::toC(name));
    }

    [[nodiscard]] bool isEnabled(std::string_view name) const noexcept {
        return table->isEnabled(self, core::ContractValues::toC(name));
    }

    void toggle() const noexcept {
        table->toggle(self);
    }

  private:
    const HaylenDebugDrawingsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
