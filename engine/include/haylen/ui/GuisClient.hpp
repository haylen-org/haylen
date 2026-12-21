// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `8c9c9ab100897a795a93aff17e0bae05c3185f0d317e67910d7e8d39d2dcb3cb`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Placement.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Guis`, which calls the table of its provider. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
class GuisClient final {
  public:
    // How a GUI mounts.
    struct Mount {
        Placement placement{};
        std::int32_t layer{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiGuisMount toC(const Mount& value) noexcept {
            HaylenUiGuisMount result{};
            result.header.type = HAYLEN_UI_GUIS_MOUNT_TYPE;
            result.header.next = value.next;
            result.placement = static_cast<std::uint32_t>(value.placement);
            result.layer = value.layer;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Mount fromC(const HaylenUiGuisMount& value) noexcept {
            Mount result;
            result.placement = static_cast<Placement>(value.placement);
            result.layer = value.layer;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Guis";

    GuisClient() = default;
    explicit GuisClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiGuisTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle mount(const core::Variant& tree, const GuisClient::Mount& options) const {
        const HaylenUiGuisMount optionsValue = GuisClient::Mount::toC(options);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->mount(self, core::ContractValues::toC(tree), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "mount");
        return result;
    }

    void unmount(HaylenHandle gui) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->unmount(self, gui, failure.getError());
        failure.check(code, kName, "unmount");
    }

    void set(HaylenHandle gui, std::string_view node, const core::Variant& properties) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, gui, core::ContractValues::toC(node), core::ContractValues::toC(properties), failure.getError());
        failure.check(code, kName, "set");
    }

    [[nodiscard]] math::Rect2D getBounds(HaylenHandle gui, std::string_view node) const {
        HaylenRect result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBounds(self, gui, core::ContractValues::toC(node), &result, failure.getError());
        failure.check(code, kName, "getBounds");
        return core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

  private:
    const HaylenUiGuisTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
