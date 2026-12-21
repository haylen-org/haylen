// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c2b0b5ec232109d38323ebd26355f95554b599efd9de652b83858a08d3e894c9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/ThemesClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Themes`, whose object fills the table of the contract with the functions of the class.
class ThemesProvider {
  public:
    virtual ~ThemesProvider() = default;

    ThemesProvider(const ThemesProvider&) = delete;
    ThemesProvider& operator=(const ThemesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ThemesClient getClient() noexcept {
        return ThemesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ThemesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ThemesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setActive(std::string_view name, const ThemesClient::Change& options) = 0;
    [[nodiscard]] virtual std::string_view getActive() noexcept = 0;
    [[nodiscard]] virtual bool isMoving() noexcept = 0;

  protected:
    ThemesProvider() = default;

  private:
    static HaylenResult setActiveEntry(void* self, HaylenString name, const HaylenUiThemesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ThemesClient::kName, "setActive", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_THEMES_CHANGE_TYPE, "haylen.ui.Themes.Change"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ThemesProvider*>(self)->getKnownChains(), ThemesClient::kName, "setActive");
            static_cast<ThemesProvider*>(self)->setActive(haylen::core::ContractValues::fromC(name), ThemesClient::Change::fromC(*options));
        });
        // clang-format on
    }

    static HaylenString getActiveEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ThemesClient::kName, "getActive", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ThemesProvider*>(self)->getActive()); });
    }

    static bool isMovingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ThemesClient::kName, "isMoving", {}}, [&]() noexcept { return static_cast<ThemesProvider*>(self)->isMoving(); });
    }

    [[nodiscard]] static const HaylenUiThemesTable& getTable() noexcept {
        static constexpr HaylenUiThemesTable table{.setActive = &ThemesProvider::setActiveEntry, .getActive = &ThemesProvider::getActiveEntry, .isMoving = &ThemesProvider::isMovingEntry};
        return table;
    }
};

} // namespace haylen::ui
