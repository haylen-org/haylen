#include "storage/SettingsSectionsService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

// A section that a plugin adds runs as a section of the settings store, whose owner is the lifetime of the owner of the plugin, so the store drops it when that owner ends.
HaylenHandle SettingsSectionsService::add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) {
    if (lifetimes == nullptr) {
        throw std::logic_error("The storage plugin has not started.");
    }

    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    // clang-format off
    SettingsStore::Section wrapped{
        .capture = [section, name = std::string(key)](core::Json stored) { return readCaptured(section.capture(stored.dump()), name); },
        .apply = [section](const core::Json& stored) { section.apply(stored.dump()); },
    };
    // clang-format on

    core::Connection connection = ContractRefusal::run([this, key, &wrapped, &lifetime] { return settings.add(std::string(key), std::move(wrapped), lifetime); });
    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle handle = next++;
    added.emplace(handle, std::move(connection));
    return handle;
}

void SettingsSectionsService::remove(HaylenHandle section) {
    const auto found = added.find(section);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The settings section {} was removed or its owner ended.", section));
    }

    found->second.disconnect();
    added.erase(found);
}

void SettingsSectionsService::clear() {
    for (auto& [handle, connection] : added) {
        connection.disconnect();
    }

    added.clear();
}

core::Json SettingsSectionsService::readCaptured(std::string_view captured, std::string_view key) {
    const std::string subject = std::format("The text that the settings section \"{}\" captured", key);
    core::Json value = StoredJson::parse(captured, subject);
    if (!value.is_object()) {
        throw std::invalid_argument(subject + " is not a JSON object.");
    }

    return value;
}

} // namespace haylen::storage
