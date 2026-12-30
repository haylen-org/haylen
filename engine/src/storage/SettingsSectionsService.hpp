#pragma once

#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"
#include "haylen/storage/SettingsSectionsProvider.hpp"

namespace haylen::core {

class Engine;

} // namespace haylen::core

namespace haylen::storage {

// The built-in provider of `haylen.storage.SettingsSections`, which keeps the settings that the person changes, such as the volumes of the audio buses, the fullscreen of the window and the bindings of the actions, in the preferences, one section under one key for each subsystem or plugin. Each section turns its state into JSON and back itself, so the storage knows none of them. The preferences are the service that the plugins of the app resolve, so a plugin that provides or wraps them keeps these settings with those of the scripts, and every section is a JSON object, which keeps the keys of the app that share its prefix.
class SettingsSectionsService final : public SettingsSectionsProvider {
  public:
    // Takes the owners of the kernel and the engine whose preferences each capture and each apply finds, since a plugin that replaces or wraps them starts after this one.
    void start(core::LifetimesClient lifetimes, const core::Engine& engine);

    // Removes every section, which the stop of the plugin needs.
    void stop() noexcept;

    HaylenHandle add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) override;
    void remove(HaylenHandle section) override;
    void capture() override;
    void apply() override;

  private:
    // A section that a capture or an apply runs.
    struct Running {
        HaylenHandle handle = 0;
        std::string key;
    };

    static constexpr std::string_view kService = "haylen.storage.SettingsSections";

    [[nodiscard]] core::ContractRegistry<SettingsSectionClient>& require() const;

    // Lists the sections that a capture or an apply runs, which finds each one again before it runs, so a section that adds one changes nothing of the run and one that leaves during it never runs.
    [[nodiscard]] std::vector<Running> takeSnapshot() const;

    // Every stored section is checked before any runs, so a wrong value leaves the engine and the preferences as they were.
    static void requireObjects(PreferencesClient preferences, std::span<const Running> entries);

    // Reads the object that the preferences hold under a key, an empty one when they hold none, and throws for a value of another type.
    [[nodiscard]] static core::Json readStored(PreferencesClient preferences, std::string_view key);

    // Reads the object that a section captured, which must stay an object of the preferences.
    [[nodiscard]] static core::Json readCaptured(std::string_view captured, std::string_view key);

    std::unique_ptr<core::ContractRegistry<SettingsSectionClient>> registry;
    std::map<HaylenHandle, std::string> keys;
    const core::Engine* running = nullptr;
};

} // namespace haylen::storage
