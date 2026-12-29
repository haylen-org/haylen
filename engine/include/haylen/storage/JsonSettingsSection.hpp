#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/storage/SettingsSectionProvider.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"

namespace haylen::storage {

// A section of the settings whose capture and apply work on JSON values, which a C++ subsystem or plugin adds to `haylen.storage.SettingsSections`, as the audio adds the volumes of its buses under `haylen.audio` of the preferences.
class JsonSettingsSection final : public SettingsSectionProvider {
  public:
    // The one key of the preferences that holds every section under its own key, so the engine and its plugins never take another key of an app.
    static constexpr std::string_view kGroup = "haylen";

    // Receives the object that the preferences hold under the key, or an empty one, and returns it with the state of the subsystem, keeping what it does not own.
    using Capture = std::function<core::Json(core::Json stored)>;

    // Receives the stored object and sets what it holds.
    using Apply = std::function<void(const core::Json& stored)>;

    JsonSettingsSection(std::string key, Capture capture, Apply apply);

    JsonSettingsSection(const JsonSettingsSection&) = delete;
    JsonSettingsSection& operator=(const JsonSettingsSection&) = delete;

    // Adds the section under its key, until `remove` or the end of the owner, such as the owner of the plugin.
    void add(SettingsSectionsClient sections, HaylenOwner owner);

    // Removes the section that `add` added while its owner still lasts.
    void remove();

    [[nodiscard]] std::string_view capture(std::string_view stored) override;
    void apply(std::string_view stored) override;

    // Returns a field of a stored section, or null when it is absent. Throws `std::invalid_argument` naming the preference when the field holds another type of JSON, where any number counts as a float.
    [[nodiscard]] static core::Json readField(const core::Json& stored, std::string_view section, std::string_view field, core::Json::value_t type);

  private:
    [[nodiscard]] core::Json read(std::string_view stored) const;

    std::string key;
    Capture captureState;
    Apply applyState;
    SettingsSectionsClient added;
    HaylenHandle handle = 0;

    // The text of the last capture, which stays valid until the next one.
    std::string captured;
};

} // namespace haylen::storage
