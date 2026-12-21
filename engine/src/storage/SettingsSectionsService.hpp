#pragma once

#include <map>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"
#include "haylen/storage/SettingsSectionsProvider.hpp"
#include "haylen/storage/SettingsStore.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::storage {

// The provider of `haylen.storage.SettingsSections`, which adds the sections of plugins of every language to the settings store, as the subsystems of the engine add theirs, and hands each one its object as JSON text.
class SettingsSectionsService final : public SettingsSectionsProvider {
  public:
    explicit SettingsSectionsService(SettingsStore& store) noexcept : settings(store) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) override;
    void remove(HaylenHandle section) override;

    // Removes every section, which the stop of the plugin needs.
    void clear();

  private:
    // Reads the object that a section captured, which must stay an object of the preferences.
    [[nodiscard]] static core::Json readCaptured(std::string_view captured, std::string_view key);

    SettingsStore& settings;
    core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::storage
