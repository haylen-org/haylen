#include "storage/PreferencesService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

std::string_view PreferencesService::get(std::string_view key) {
    const Preferences& values = require();
    answer = ContractRefusal::run([&values, key] { return values.get(key).dump(); });
    return answer;
}

void PreferencesService::set(std::string_view key, std::string_view value) {
    Preferences& values = require();
    // clang-format off
    ContractRefusal::run([&values, key, value] {
        values.set(key, StoredJson::parse(value, std::format("The value of the preference \"{}\"", key)));
    });
    // clang-format on
}

bool PreferencesService::remove(std::string_view key) {
    Preferences& values = require();
    return ContractRefusal::run([&values, key] { return values.remove(key); });
}

bool PreferencesService::has(std::string_view key) {
    const Preferences& values = require();
    return ContractRefusal::run([&values, key] { return values.has(key); });
}

std::string_view PreferencesService::getValues() {
    answer = require().getValues().dump();
    return answer;
}

void PreferencesService::clear() {
    require().clear();
}

bool PreferencesService::isDirty() noexcept {
    return preferences != nullptr && preferences->isDirty();
}

void PreferencesService::save() {
    Preferences& values = require();
    ContractRefusal::run([&values] { values.save(); });
}

void PreferencesService::load() {
    require().load();
}

Preferences& PreferencesService::require() const {
    if (preferences == nullptr) {
        throw std::logic_error("The storage plugin has not started.");
    }

    return *preferences;
}

} // namespace haylen::storage
