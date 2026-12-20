#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::storage {

class Preferences;

// The settings that the subsystems of the engine keep for the person in the preferences of the app, such as the volumes of the audio buses, the fullscreen of the window and the bindings of the actions. Each subsystem adds a section of its own under one key of the preferences and turns its state into JSON and back itself, so the storage knows none of them. Every section is a JSON object, which keeps the keys of the app that share its prefix.
class SettingsStore final {
  public:
    // A section of the settings. The capture receives the object that the preferences hold under the key, or an empty one, and returns it with the state of the subsystem, keeping what it does not own. The apply receives the stored object and sets what it holds.
    struct Section {
        std::function<core::Json(core::Json stored)> capture;
        std::function<void(const core::Json& stored)> apply;
    };

    static constexpr std::string_view kService = "haylen.storage.Settings";

    // Adds the section under a key of the preferences, which ends with the owner or the connection. Throws `std::invalid_argument` for a key that is empty, that holds a dot or that a section whose owner did not end already holds, and for a section without a capture or an apply.
    core::Connection add(std::string key, Section section, core::Lifetime owner = {});

    // Stores every section in the preferences, which reach the disk on their next save. Throws `std::invalid_argument` for a key whose stored value is not an object, before any section runs.
    void capture(Preferences& preferences);

    // Applies every section that the preferences hold, with the same check as `capture`.
    void apply(const Preferences& preferences);

    // Returns a field of a stored section, or null when it is absent. Throws `std::invalid_argument` naming the preference when the field holds another type of JSON, where any number counts as a float.
    [[nodiscard]] static core::Json readField(const core::Json& stored, std::string_view key, std::string_view field, core::Json::value_t type);

  private:
    struct Entry final : core::Connection::Link {
        SettingsStore* store = nullptr;
        std::string key;
        Section section;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return store != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    void removeEnded();
    void requireObjects(const Preferences& preferences) const;

    // Copies the sections that run into `running`, so a section that adds or removes another one never changes the list that a capture or an apply runs through.
    void takeSnapshot();

    std::vector<std::shared_ptr<Entry>> entries;
    std::vector<std::shared_ptr<Entry>> running;
};

} // namespace haylen::storage
