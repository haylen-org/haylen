#include "haylen/storage/JsonSettingsSection.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/storage/StoredJson.hpp"

namespace haylen::storage {

JsonSettingsSection::JsonSettingsSection(std::string name, Capture capture, Apply apply) : key(std::move(name)), captureState(std::move(capture)), applyState(std::move(apply)) {
    if (!captureState || !applyState) {
        throw std::invalid_argument(std::format("The settings section \"{}\" needs both a capture and an apply.", key));
    }
}

void JsonSettingsSection::add(SettingsSectionsClient sections, HaylenOwner owner) {
    if (handle != 0) {
        throw std::logic_error(std::format("The settings section \"{}\" was added already.", key));
    }

    handle = sections.add(key, getClient(), owner);
    added = sections;
}

void JsonSettingsSection::remove() {
    if (handle == 0) {
        return;
    }

    added.remove(std::exchange(handle, 0));
    added = {};
}

std::string_view JsonSettingsSection::capture(std::string_view stored) {
    captured = captureState(read(stored)).dump();
    return captured;
}

void JsonSettingsSection::apply(std::string_view stored) {
    applyState(read(stored));
}

core::Json JsonSettingsSection::read(std::string_view stored) const {
    return StoredJson::parse(stored, std::format("The settings section \"{}\"", key));
}

core::Json JsonSettingsSection::readField(const core::Json& stored, std::string_view section, std::string_view field, core::Json::value_t type) {
    const auto found = stored.find(field);
    if (found == stored.end()) {
        return nullptr;
    }

    const bool matches = found->type() == type || (type == core::Json::value_t::number_float && found->is_number());
    if (!matches) {
        throw std::invalid_argument(std::format("The preference \"{}.{}.{}\" has a value of the wrong type.", kGroup, section, field));
    }

    return *found;
}

} // namespace haylen::storage
