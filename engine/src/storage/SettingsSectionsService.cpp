#include "storage/SettingsSectionsService.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void SettingsSectionsService::start(core::LifetimesClient lifetimes, Preferences& values) {
    registry = std::make_unique<core::ContractRegistry<SettingsSectionClient>>(kService, lifetimes);
    preferences = &values;
}

void SettingsSectionsService::stop() noexcept {
    registry.reset();
    keys.clear();
    running.clear();
    preferences = nullptr;
}

HaylenHandle SettingsSectionsService::add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) {
    core::ContractRegistry<SettingsSectionClient>& sections = require();
    if (key.empty() || key.find('.') != std::string_view::npos) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The settings section \"{}\" needs a key of the preferences without dots, such as \"audio\".", key));
    }

    takeSnapshot();
    if (std::ranges::any_of(running, [key](const Running& entry) { return entry.key == key; })) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The settings section \"{}\" already exists. Each key of the preferences has one section.", key));
    }

    running.clear();
    const HaylenHandle handle = sections.add(section, owner);
    keys.emplace(handle, std::string(key));
    return handle;
}

void SettingsSectionsService::remove(HaylenHandle section) {
    require().remove(section);
    keys.erase(section);
}

void SettingsSectionsService::capture() {
    takeSnapshot();
    ContractRefusal::run([this] { requireObjects(); });
    for (const Running& entry : running) {
        const std::string stored = preferences->get(entry.key, core::Json::object()).dump();
        core::Json captured = ContractRefusal::run([&entry, &stored] { return readCaptured(entry.section.capture(stored), entry.key); });
        preferences->set(entry.key, std::move(captured));
    }

    running.clear();
}

void SettingsSectionsService::apply() {
    takeSnapshot();
    ContractRefusal::run([this] { requireObjects(); });
    for (const Running& entry : running) {
        if (preferences->has(entry.key)) {
            entry.section.apply(preferences->get(entry.key).dump());
        }
    }

    running.clear();
}

core::ContractRegistry<SettingsSectionClient>& SettingsSectionsService::require() const {
    if (!registry) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *registry;
}

void SettingsSectionsService::takeSnapshot() {
    running.clear();
    // clang-format off
    require().forEach([this](HaylenHandle handle, const SettingsSectionClient& section) {
        running.push_back({.handle = handle, .key = keys.at(handle), .section = section});
    });
    // clang-format on
    std::erase_if(keys, [this](const auto& entry) { return std::ranges::none_of(running, [&entry](const Running& live) { return live.handle == entry.first; }); });
}

void SettingsSectionsService::requireObjects() const {
    for (const Running& entry : running) {
        if (preferences->has(entry.key) && !preferences->get(entry.key).is_object()) {
            throw std::invalid_argument(std::format("The preference \"{}\" has a value of the wrong type. It holds settings of the engine, which are an object.", entry.key));
        }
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
