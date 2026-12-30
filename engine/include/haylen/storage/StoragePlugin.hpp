#pragma once

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/storage/CloudSaves.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::storage {

class CloudSavesService;
class FilesService;
class PreferencesService;
class ResumeStoreService;
class SaveSlotsService;
class SettingsSectionsService;

// Owns the save slots, the preferences, the settings that the subsystems keep in them, the resume store and the storages of the app groups of the app. Preferences load when the engine starts, and unsaved changes are written when the app stops and when it goes to the background, after the listeners of `appBackground` have run. The sections of the resume store that the run before left load when the engine starts, the kept ones are written when the app goes to the background, after those listeners, and removed when the app comes back or stops, and a restart keeps them. After them the user storage commits every file of the app, so what the app and those listeners saved is durable on a platform that saves on request, such as the browser. These writes and the commit run on the I/O pool behind the other operations of the user storage, under a hold of `haylen.platform.BackgroundHolds` where the platform suspends apps in the background, and the stop of the plugin waits for them, since the user storage ends with the engine. The storage of each app group that `storage.appGroups` of `haylen.json` lists opens the first time the app asks for it, in the folder that `haylen.storage.SharedContainer` of the platform answers, and saves and stops with the storage of the app. Plugins of every language reach the files, the save slots, the preferences, the sections of the settings and the resume store through `haylen.storage.Files`, `haylen.storage.SaveSlots`, `haylen.storage.Preferences`, `haylen.storage.SettingsSections` and `haylen.storage.ResumeStore`, the folders of the app groups through `haylen.storage.SharedContainer`, add the stores of the save slots outside the device, such as cloud saves, to `haylen.storage.SaveBackends`, and move the slots to and from them through `haylen.storage.CloudSaves`. A plugin that provides `haylen.storage.FileCodec` encodes the files of the user storage from the start of the plugin until it stopped.
class StoragePlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.storage.Storage";

    StoragePlugin();
    ~StoragePlugin() override;

    StoragePlugin(const StoragePlugin&) = delete;
    StoragePlugin& operator=(const StoragePlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] SaveSlots& getSaveSlots();
    // The pushes and pulls of the save slots through the backends that plugins add to `haylen.storage.SaveBackends`.
    [[nodiscard]] CloudSaves& getCloudSaves();
    [[nodiscard]] Preferences& getPreferences();

    // The app groups that `storage.appGroups` of `haylen.json` lists.
    [[nodiscard]] std::span<const std::string> getAppGroups() const noexcept;

    // The storage of the files that the app shares with the other apps and the extensions of an app group, such as a widget. Throws `std::invalid_argument` for a group that `storage.appGroups` does not list, `SharedStorageError` with what is missing where the project of the app lacks what the platform asks for the group, such as a Mac app without a development team, and `std::runtime_error` with the sentence of the platform where it keeps the group from the app for any other reason.
    [[nodiscard]] UserStorage& getSharedStorage(std::string_view group);

  private:
    // The writes that the app queued when it went to the background or stopped, under a hold of the time in the background. The hold ends once the writes finished, or when the system ends that time first, which logs the writes that had not finished.
    class AwayWrites final {
      public:
        // Takes the hold where the platform provides holds, and logs why the writes go on without one when the system refuses it.
        void hold(platform::BackgroundHoldsClient holds, HaylenOwner holder, const std::shared_ptr<AwayWrites>& self);
        void add(std::string name, core::TaskHandle task);

        // Ends the hold once the writes finished, which the I/O pool calls after them.
        void finish() noexcept;
        void expire() noexcept;
        [[nodiscard]] std::vector<core::TaskHandle> getTasks() const;

      private:
        struct Write {
            std::string name;
            core::TaskHandle task;
        };

        mutable std::mutex mutex;
        platform::BackgroundHoldClient held;
        std::vector<Write> writes;
    };

    static constexpr std::string_view kId = "haylen.storage";
    static constexpr std::string_view kHoldReason = "The storage writes the preferences and the resume state of the app and makes its files durable.";
    static constexpr std::string_view kPreferences = "the preferences";
    static constexpr std::string_view kFiles = "the files of the app";
    static constexpr std::string_view kSection = "storage";
    static constexpr std::array<std::string_view, 1> kSectionKeys{"appGroups"};

    // Logs a write of the lifecycle that failed, where the app goes on as it would without the write.
    [[nodiscard]] static UserStorage::Done<void> reporting();

    // Queues the write of the changed preferences, the write or the removal of the sections of the resume store and then the commit of the user storage under a hold, and returns them.
    [[nodiscard]] std::shared_ptr<AwayWrites> writeAway(core::Engine& engine, bool keepResume);

    // Reads the app groups of the section `storage` of `haylen.json`.
    void readSection(const core::Engine& engine);

    // Saves what the app changed and keeps its resume state when it goes to the background, and removes it when it comes back.
    void keepAway(core::Engine& engine);
    void comeBack();

    std::unique_ptr<PreferencesService> preferencesService;
    std::unique_ptr<FilesService> filesService;
    std::unique_ptr<SaveSlotsService> slotsService;
    std::unique_ptr<CloudSavesService> cloudService;
    std::unique_ptr<SettingsSectionsService> sections;
    std::unique_ptr<ResumeStoreService> resume;
    std::unique_ptr<CloudSaves::Backends> saveBackends;
    HaylenObject holdsObject{};
    HaylenObject lifetimesObject{};
    HaylenObject userDataObject{};
    HaylenObject sharedContainerObject{};
    HaylenObject codecObject{};
    HaylenObject fileSystemsObject{};
    core::Engine* running = nullptr;
    std::vector<std::string> appGroups;
    std::map<std::string, std::unique_ptr<UserStorage>, std::less<>> sharedStorages;

    // The owner of the file system of the storage and of the holds, from the start of the plugin to the end of its stop, after the last writes.
    HaylenOwner owner = 0;
    core::ConnectionScope listeners;

    // Whether the storage of the app takes files, which the storage of a screen that belongs to no app and of a page whose user data another tab holds does not, so the plugin neither loads nor saves.
    bool available = false;
    bool away = false;
    std::unique_ptr<SaveSlots> saveSlots;
    std::unique_ptr<CloudSaves> cloudSaves;
    std::unique_ptr<Preferences> preferences;
};

} // namespace haylen::storage
