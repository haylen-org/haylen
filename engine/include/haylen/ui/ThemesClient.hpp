// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `3452ac67e5a08766453e8b4aabea9aee9cc6ab3e277b87c45f4d308f053c9391`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Themes`, which calls the table of its provider. The themes that the GUIs draw with, among which the app picks the theme on screen by name. The UI keeps the name that the app picked, so it draws the theme `dark` once the last theme of that name leaves and shows a theme of the name again once one is added.
class ThemesClient final {
  public:
    // How a change of theme reaches the screen.
    struct Change {
        float seconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiThemesChange toC(const Change& value) noexcept {
            HaylenUiThemesChange result{};
            result.header.type = HAYLEN_UI_THEMES_CHANGE_TYPE;
            result.header.next = value.next;
            result.seconds = value.seconds;
            return result;
        }
        [[nodiscard]] static Change fromC(const HaylenUiThemesChange& value) noexcept {
            Change result;
            result.seconds = value.seconds;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Themes";

    ThemesClient() = default;
    explicit ThemesClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiThemesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view definition, std::string_view base, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(definition), haylen::core::ContractValues::toC(base), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle theme) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, theme, failure.getError());
        failure.check(code, kName, "remove");
    }

    void setActive(std::string_view name, const ThemesClient::Change& options) const {
        const HaylenUiThemesChange optionsValue = ThemesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setActive(self, haylen::core::ContractValues::toC(name), &optionsValue, failure.getError());
        failure.check(code, kName, "setActive");
    }

    [[nodiscard]] std::string_view getActive() const noexcept {
        return haylen::core::ContractValues::fromC(table->getActive(self));
    }

    [[nodiscard]] bool isMoving() const noexcept {
        return table->isMoving(self);
    }

  private:
    const HaylenUiThemesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
