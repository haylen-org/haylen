// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `44d995a49de11819373a4a5251a8758895abf5cbff63a427efa81f4c9411d1dd`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/Placement.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Guis`, which calls the table of its provider. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
class GuisClient final {
  public:
    // How a GUI mounts.
    struct Mount {
        static constexpr std::uint64_t kType = HAYLEN_UI_GUIS_MOUNT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Guis.Mount";

        Placement placement{};
        std::int32_t layer{};
        HaylenHandle surface{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiGuisMount toC(const Mount& value) noexcept {
            HaylenUiGuisMount result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.placement = static_cast<std::uint32_t>(value.placement);
            result.layer = value.layer;
            result.surface = value.surface;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Mount fromC(const HaylenUiGuisMount& value) noexcept {
            Mount result;
            result.placement = static_cast<Placement>(value.placement);
            result.layer = value.layer;
            result.surface = value.surface;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // An event that a node of a GUI reported, valid while the listener runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_UI_GUIS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Guis.Event";

        HaylenHandle gui{};
        std::string_view node{};
        std::string_view name{};
        haylen::core::Variant value{};
        std::string_view part{};
        std::string_view item{};
        bool hasIndex{};
        std::uint32_t index{};
        std::string_view cellType{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiGuisEvent toC(const Event& value) {
            HaylenUiGuisEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.gui = value.gui;
            result.node = haylen::core::ContractValues::toC(value.node);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.value = haylen::core::ContractValues::toC(value.value);
            result.part = haylen::core::ContractValues::toC(value.part);
            result.item = haylen::core::ContractValues::toC(value.item);
            result.hasIndex = value.hasIndex;
            result.index = value.index;
            result.cellType = haylen::core::ContractValues::toC(value.cellType);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenUiGuisEvent& value) {
            Event result;
            result.gui = value.gui;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.part = haylen::core::ContractValues::fromC(value.part);
            result.item = haylen::core::ContractValues::fromC(value.item);
            result.hasIndex = value.hasIndex;
            result.index = value.index;
            result.cellType = haylen::core::ContractValues::fromC(value.cellType);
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

    [[nodiscard]] HaylenHandle mount(const haylen::core::Variant& tree, const GuisClient::Mount& options) const {
        const HaylenUiGuisMount optionsValue = GuisClient::Mount::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->mount(self, haylen::core::ContractValues::toC(tree), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "mount");
        return result;
    }

    void unmount(HaylenHandle gui) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unmount(self, gui, failure.getError());
        failure.check(code, kName, "unmount");
    }

    void set(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, gui, haylen::core::ContractValues::toC(node), haylen::core::ContractValues::toC(properties), failure.getError());
        failure.check(code, kName, "set");
    }

    [[nodiscard]] haylen::core::Variant get(HaylenHandle gui, std::string_view node, std::string_view property) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->get(self, gui, haylen::core::ContractValues::toC(node), haylen::core::ContractValues::toC(property), &result, failure.getError());
        failure.check(code, kName, "get");
        return haylen::core::ContractValues::fromC(result);
    }

    void replaceChildren(HaylenHandle gui, std::string_view node, const haylen::core::Variant& children) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replaceChildren(self, gui, haylen::core::ContractValues::toC(node), haylen::core::ContractValues::toC(children), failure.getError());
        failure.check(code, kName, "replaceChildren");
    }

    void command(HaylenHandle gui, std::string_view node, std::string_view name, const haylen::core::Variant& arguments) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->command(self, gui, haylen::core::ContractValues::toC(node), haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(arguments), failure.getError());
        failure.check(code, kName, "command");
    }

    void show(HaylenHandle gui) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, gui, failure.getError());
        failure.check(code, kName, "show");
    }

    void hide(HaylenHandle gui) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->hide(self, gui, failure.getError());
        failure.check(code, kName, "hide");
    }

    [[nodiscard]] bool isVisible(HaylenHandle gui) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isVisible(self, gui, &result, failure.getError());
        failure.check(code, kName, "isVisible");
        return result;
    }

    void setAnchor(HaylenHandle gui, GuiAnchorClient anchor) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAnchor(self, gui, anchor.getObject(), failure.getError());
        failure.check(code, kName, "setAnchor");
    }

    void clearAnchor(HaylenHandle gui) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearAnchor(self, gui, failure.getError());
        failure.check(code, kName, "clearAnchor");
    }

    HaylenHandle listen(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, gui, haylen::core::ContractValues::toC(node), haylen::core::ContractValues::toC(event), listener, owner, &result, failure.getError());
        failure.check(code, kName, "listen");
        return result;
    }

    void removeListener(HaylenHandle listener) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeListener(self, listener, failure.getError());
        failure.check(code, kName, "removeListener");
    }

    [[nodiscard]] haylen::math::Rect2D getBounds(HaylenHandle gui, std::string_view node) const {
        HaylenRect result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBounds(self, gui, haylen::core::ContractValues::toC(node), &result, failure.getError());
        failure.check(code, kName, "getBounds");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

    [[nodiscard]] HaylenHandle listenAll(HaylenCallback listener, HaylenOwner owner) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(listener);
        });
        // clang-format on
        if (table->listenAll == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The service hears the events of one GUI at a time.");
        }
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->listenAll(self, listener, owner, &result, failure.getError());
        failure.check(code, kName, "listenAll");
        return result;
    }

  private:
    const HaylenUiGuisTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
