#include "storage/SettingsSectionsService.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void SettingsSectionsService::start(core::LifetimesClient lifetimes, Preferences& values) {
    registry = std::make_unique<core::ContractRegistry<SettingsSectionClient>>(kService, lifetimes);
    registry->setLeaving([this](HaylenHandle section) { keys.erase(section); });
    preferences = &values;
}

void SettingsSectionsService::stop() noexcept {
    registry.reset();
    keys.clear();
    preferences = nullptr;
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
    const std::vector<Running> running = takeSnapshot();
    ContractRefusal::run([this, &running] { requireObjects(running); });
    for (const Running& entry : running) {
        const std::optional<SettingsSectionClient> section = require().find(entry.handle);
        if (!section) {
            continue;
        }

        const std::string stored = preferences->get(entry.key, core::Json::object()).dump();
        core::Json captured = ContractRefusal::run([&section, &entry, &stored] { return readCaptured(section->capture(stored), entry.key); });
        preferences->set(entry.key, std::move(captured));
    }
}

void SettingsSectionsService::apply() {
    const std::vector<Running> running = takeSnapshot();
    ContractRefusal::run([this, &running] { requireObjects(running); });
    for (const Running& entry : running) {
        const std::optional<SettingsSectionClient> section = require().find(entry.handle);
        if (section && preferences->has(entry.key)) {
            section->apply(preferences->get(entry.key).dump());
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
    std::vector<Running> running;
    require().forEach([this, &running](HaylenHandle handle, const SettingsSectionClient&) { running.push_back({.handle = handle, .key = std::format("{}.{}", JsonSettingsSection::kGroup, keys.at(handle))}); });
    return running;
}

void SettingsSectionsService::requireObjects(std::span<const Running> running) const {
    requireObject(JsonSettingsSection::kGroup);
    for (const Running& entry : running) {
        requireObject(entry.key);
    }
}

void SettingsSectionsService::requireObject(std::string_view key) const {
    if (preferences->has(key) && !preferences->get(key).is_object()) {
        throw std::invalid_argument(std::format("The preference \"{}\" has a value of the wrong type. It holds settings of the engine, which are an object.", key));
    }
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
