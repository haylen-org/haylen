#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/ResumeState.hpp"
#include "haylen/storage/SaveSlots.hpp"

namespace haylen::plugins {

// Owns the save slots, the preferences and the resume state of the app. Preferences load when the engine starts, and unsaved changes are written when the app stops and when it goes to the background, after the listeners of `appBackground` have run. The resume state of the run before loads when the engine starts, the current one is written when the app goes to the background, after those listeners, and removed when the app comes back or stops. Background storage operations run on the I/O pool one at a time, in the order they were queued.
class StoragePlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.storage.StoragePlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] storage::SaveSlots& getSaveSlots();
    [[nodiscard]] storage::Preferences& getPreferences();
    [[nodiscard]] storage::ResumeState& getResumeState();

    // The state of the navigation that a router keeps, which reaches user storage when the app goes to the background or restarts and leaves it when the app comes back or stops normally.
    [[nodiscard]] storage::ResumeState& getNavigationState();

    // Runs the operation on the I/O pool once every operation queued before it finished, so operations on the same files never overlap and reach the disk in order. The operation hands its result back itself, such as through the frame queue of the job system, and an exception it throws reaches the engine as an error while the operations after it still run. Stopping the plugin runs the operations still waiting on the frame thread, so a save queued just before the app quits still reaches the disk.
    void queueOperation(std::function<void()> operation);

    // Stores the volume and mute state of every audio bus in the groups `audio.volume` and `audio.muted`, whose keys are the bus names, the fullscreen state under `window.fullscreen` and the action map under `input.actions`.
    void captureEnginePreferences(core::Engine& engine);

    // Applies whichever of those values are stored. Buses the app has not created are left alone, and a stored action map replaces the current one.
    void applyEnginePreferences(core::Engine& engine);

  private:
    // Writes pending preferences from shutdown paths, where a failure must not escape.
    static void saveQuietly(storage::Preferences& target) noexcept;

    // Writes a resume state while the app is away, or removes it, where a failure is logged and the app goes on.
    static void writeResumeState(storage::ResumeState& state, bool kept) noexcept;

    // Saves what the app changed and keeps its resume states when it goes to the background, and removes them when it comes back.
    void keepAway() noexcept;
    void comeBack() noexcept;

    // Tells whether a stored value is absent or of the JSON type, where any number counts as a float.
    [[nodiscard]] static bool hasStoredType(const core::Json& value, core::Json::value_t type) noexcept;

    // Returns the stored preference, or null when it is absent, and rejects a stored value of another JSON type.
    [[nodiscard]] static core::Json getStoredPreference(const storage::Preferences& source, const std::string& key, core::Json::value_t type);

    // Returns the value of the bus in the group stored under the key, or null when it is absent, and rejects a value of another JSON type.
    [[nodiscard]] static core::Json getStoredBusPreference(const core::Json& group, const std::string& key, const std::string& bus, core::Json::value_t type);

    // The operations on the I/O pool, from the start of the plugin to its stop.
    std::unique_ptr<core::SerialQueue> operations;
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
