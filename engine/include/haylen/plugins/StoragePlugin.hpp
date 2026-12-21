#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/ResumeState.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/SettingsStore.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::plugins {

// Owns the save slots, the preferences, the settings that the subsystems keep in them and the resume state of the app. Preferences load when the engine starts, and unsaved changes are written when the app stops and when it goes to the background, after the listeners of `appBackground` have run. The resume state of the run before loads when the engine starts, the current one is written when the app goes to the background, after those listeners, and removed when the app comes back or stops. These writes run on the I/O pool with the other operations of the user storage, under a hold of `haylen.platform.BackgroundHolds` where the platform suspends apps in the background, and the stop of the plugin waits for them, since the user storage ends with the engine.
class StoragePlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.storage.Storage";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] storage::SaveSlots& getSaveSlots();
    [[nodiscard]] storage::Preferences& getPreferences();
    [[nodiscard]] storage::SettingsStore& getSettings() noexcept {
        return settings;
    }
    [[nodiscard]] storage::ResumeState& getResumeState();

    // The state of the navigation that a router keeps, which reaches user storage when the app goes to the background or restarts and leaves it when the app comes back or stops normally.
    [[nodiscard]] storage::ResumeState& getNavigationState();

  private:
    // The writes that the app queued when it went to the background or stopped, under a hold of the time in the background. The hold ends once the writes finished, or when the system ends that time first, which logs the writes that had not finished.
    class AwayWrites final {
      public:
        // Takes the hold where the platform provides holds, and logs why the writes go on without one when the system refuses it.
        void hold(platform::BackgroundHoldsClient holds, HaylenOwner holder, const std::shared_ptr<AwayWrites>& self);
        void add(std::string_view name, core::TaskHandle task);

        // Ends the hold once the writes finished, which the I/O pool calls after them.
        void finish() noexcept;
        void expire() noexcept;
        [[nodiscard]] std::vector<core::TaskHandle> getTasks() const;

      private:
        struct Write {
            std::string_view name;
            core::TaskHandle task;
        };

        mutable std::mutex mutex;
        platform::BackgroundHoldClient held;
        std::vector<Write> writes;
    };

    static constexpr std::string_view kHoldReason = "The storage writes the preferences and the resume state of the app.";
    static constexpr std::string_view kPreferences = "the preferences";
    static constexpr std::string_view kResumeState = "the resume state";
    static constexpr std::string_view kNavigationState = "the state of the navigation";

    // Logs a write of the lifecycle that failed, where the app goes on as it would without the write.
    [[nodiscard]] static storage::UserStorage::Done<std::monostate> reporting(std::string_view name);

    // Queues the write of the changed preferences and the write or the removal of each resume state under a hold, and returns them.
    [[nodiscard]] std::shared_ptr<AwayWrites> writeAway(core::Engine& engine, bool keepResume, bool keepNavigation);

    // Saves what the app changed and keeps its resume states when it goes to the background, and removes them when it comes back.
    void keepAway(core::Engine& engine);
    void comeBack();

    storage::SettingsStore settings;
    HaylenObject holdsObject{};
    HaylenObject lifetimesObject{};

    // The owner of the holds, from the start of the plugin to the end of its stop, after the last writes.
    HaylenOwner owner = 0;
    core::ConnectionScope listeners;

    // Whether the storage of the app takes files, which the storage of a screen that belongs to no app and of a page that another tab holds refuse, so the plugin neither loads nor saves.
    bool available = false;
    bool away = false;
    std::unique_ptr<storage::SaveSlots> saveSlots;
    std::unique_ptr<storage::Preferences> preferences;
    std::unique_ptr<storage::ResumeState> resumeState;
    std::unique_ptr<storage::ResumeState> navigationState;
};

} // namespace haylen::plugins
