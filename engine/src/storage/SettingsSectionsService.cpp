#include "storage/SettingsSectionsService.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void SettingsSectionsService::start(core::LifetimesClient lifetimes, const core::Engine& engine) {
    registry = std::make_unique<core::ContractRegistry<SettingsSectionClient>>(kService, lifetimes);
    registry->setLeaving([this](HaylenHandle section) { keys.erase(section); });
    running = &engine;
}

void SettingsSectionsService::stop() noexcept {
    registry.reset();
    keys.clear();
    running = nullptr;
}

HaylenHandle SettingsSectionsService::add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) {
    core::ContractRegistry<SettingsSectionClient>& sections = require();
    if (key.empty() || key.find('.') != std::string_view::npos) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The settings section \"{}\" needs a key without dots, such as \"audio\".", key));
    }

    if (std::ranges::any_of(keys, [key](const auto& entry) { return entry.second == key; })) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The settings section \"{}\" already exists. Each key has one section.", key));
    }

    const HaylenHandle handle = sections.add(section, owner);
    keys.emplace(handle, std::string(key));
    return handle;
}

void SettingsSectionsService::remove(HaylenHandle section) {
    require().remove(section);
}

void SettingsSectionsService::capture() {
    const std::vector<Running> entries = takeSnapshot();
    const PreferencesClient preferences = running->getClient<PreferencesClient>();
    ContractRefusal::run([&preferences, &entries] { requireObjects(preferences, entries); });
    for (const Running& entry : entries) {
        const std::optional<SettingsSectionClient> section = require().find(entry.handle);
        if (!section) {
            continue;
        }

        const std::string stored = ContractRefusal::run([&preferences, &entry] { return readStored(preferences, entry.key); }).dump();
        const core::Json captured = ContractRefusal::run([&section, &entry, &stored] { return readCaptured(section->capture(stored), entry.key); });
        preferences.set(entry.key, captured.dump());
    }
}

void SettingsSectionsService::apply() {
    const std::vector<Running> entries = takeSnapshot();
    const PreferencesClient preferences = running->getClient<PreferencesClient>();
    ContractRefusal::run([&preferences, &entries] { requireObjects(preferences, entries); });
    for (const Running& entry : entries) {
        const std::optional<SettingsSectionClient> section = require().find(entry.handle);
        if (section && preferences.has(entry.key)) {
            // The section may read or write other preferences while it applies its own, which ends the text that the provider answered.
            const std::string stored(preferences.get(entry.key));
            section->apply(stored);
        }
    }
}

core::ContractRegistry<SettingsSectionClient>& SettingsSectionsService::require() const {
    if (!registry) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *registry;
}

std::vector<SettingsSectionsService::Running> SettingsSectionsService::takeSnapshot() const {
    std::vector<Running> entries;
    require().forEach([this, &entries](HaylenHandle handle, const SettingsSectionClient&) { entries.push_back({.handle = handle, .key = std::format("{}.{}", JsonSettingsSection::kGroup, keys.at(handle))}); });
    return entries;
}

void SettingsSectionsService::requireObjects(PreferencesClient preferences, std::span<const Running> entries) {
    std::ignore = readStored(preferences, JsonSettingsSection::kGroup);
    for (const Running& entry : entries) {
        std::ignore = readStored(preferences, entry.key);
    }
}

core::Json SettingsSectionsService::readStored(PreferencesClient preferences, std::string_view key) {
    core::Json value = StoredJson::parse(preferences.get(key), std::format("The value of the preference \"{}\"", key));
    if (value.is_null()) {
        return core::Json::object();
    }

    if (!value.is_object()) {
        throw std::invalid_argument(std::format("The preference \"{}\" has a value of the wrong type. It holds settings of the engine, which are an object.", key));
    }

    return value;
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
