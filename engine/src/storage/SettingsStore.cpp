#include "haylen/storage/SettingsStore.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/storage/Preferences.hpp"

namespace haylen::storage {

void SettingsStore::Entry::disconnect() {
    if (store != nullptr) {
        std::erase_if(store->entries, [this](const std::shared_ptr<Entry>& entry) { return entry.get() == this; });
        store = nullptr;
    }
}

core::Connection SettingsStore::add(std::string key, Section section, core::Lifetime owner) {
    if (key.empty() || key.find('.') != std::string::npos) {
        throw std::invalid_argument(std::format("The settings section \"{}\" needs a key of the preferences without dots, such as \"audio\".", key));
    }

    if (!section.capture || !section.apply) {
        throw std::invalid_argument(std::format("The settings section \"{}\" needs both a capture and an apply.", key));
    }

    removeEnded();
    if (std::ranges::any_of(entries, [&key](const std::shared_ptr<Entry>& entry) { return entry->key == key; })) {
        throw std::invalid_argument(std::format("The settings section \"{}\" already exists. Each key of the preferences has one section.", key));
    }

    auto entry = std::make_shared<Entry>();
    entry->store = this;
    entry->key = std::move(key);
    entry->section = std::move(section);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void SettingsStore::removeEnded() {
    // clang-format off
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->store = nullptr;
        return true;
    });
    // clang-format on
}

void SettingsStore::takeSnapshot() {
    removeEnded();
    running.clear();
    std::ranges::copy_if(entries, std::back_inserter(running), [](const std::shared_ptr<Entry>& entry) { return !entry->blocked; });
}

void SettingsStore::capture(Preferences& preferences) {
    takeSnapshot();
    requireObjects(preferences);
    for (const std::shared_ptr<Entry>& entry : running) {
        preferences.set(entry->key, entry->section.capture(preferences.get(entry->key, core::Json::object())));
    }

    running.clear();
}

void SettingsStore::apply(const Preferences& preferences) {
    takeSnapshot();
    requireObjects(preferences);
    for (const std::shared_ptr<Entry>& entry : running) {
        if (preferences.has(entry->key)) {
            entry->section.apply(preferences.get(entry->key));
        }
    }

    running.clear();
}

// Every stored section is checked before any runs, so a wrong value leaves the engine and the preferences as they were.
void SettingsStore::requireObjects(const Preferences& preferences) const {
    for (const std::shared_ptr<Entry>& entry : running) {
        if (preferences.has(entry->key) && !preferences.get(entry->key).is_object()) {
            throw std::invalid_argument(std::format("The preference \"{}\" has a value of the wrong type. It holds settings of the engine, which are an object.", entry->key));
        }
    }
}

core::Json SettingsStore::readField(const core::Json& stored, std::string_view key, std::string_view field, core::Json::value_t type) {
    const auto found = stored.find(field);
    if (found == stored.end()) {
        return nullptr;
    }

    const bool matches = found->type() == type || (type == core::Json::value_t::number_float && found->is_number());
    if (!matches) {
        throw std::invalid_argument(std::format("The preference \"{}.{}\" has a value of the wrong type.", key, field));
    }

    return *found;
}

} // namespace haylen::storage
