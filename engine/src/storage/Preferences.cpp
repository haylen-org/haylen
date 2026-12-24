#include "haylen/storage/Preferences.hpp"

#include <exception>
#include <mutex>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/StoredText.hpp"

namespace haylen::storage {

Preferences::Preferences(UserStorage& storage, std::string file) : userStorage(storage), path(std::move(file)) {}

std::vector<std::string> Preferences::splitKey(std::string_view key) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t dot = key.find('.', start);
        const std::string_view part = key.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start);
        if (part.empty()) {
            throw std::invalid_argument("The preference key \"" + std::string(key) + "\" must be a dotted path without empty parts.");
        }

        parts.emplace_back(part);
        if (dot == std::string_view::npos) {
            return parts;
        }

        start = dot + 1;
    }
}

void Preferences::load() {
    unread = !known;
    core::Json stored = userStorage.exists(path) ? core::Json::parse(StoredText::read(userStorage, path), nullptr, false) : core::Json::object();
    known = true;
    unread = false;
    dirty = false;
    changedKeys.clear();

    if (!stored.is_object()) {
        values = core::Json::object();
        throw std::runtime_error("The preferences file \"" + path + "\" is damaged.");
    }

    values = std::move(stored);
}

// The values in memory began empty when the file could not be read, so they hold only what the app set since. Each key that it set or removed takes the place of what the file holds, a whole group too.
void Preferences::readAgain() {
    if (!unread) {
        return;
    }

    core::Json stored = userStorage.exists(path) ? core::Json::parse(StoredText::read(userStorage, path), nullptr, false) : core::Json::object();
    known = true;
    unread = false;
    if (!stored.is_object()) {
        return;
    }

    const core::Json changed = std::exchange(values, std::move(stored));
    for (const std::string& key : std::exchange(changedKeys, {})) {
        remove(key);
    }

    values.merge_patch(changed);
}

void Preferences::markChanged(std::string_view key) {
    dirty = true;
    if (unread) {
        changedKeys.emplace(key);
    }
}

void Preferences::save() {
    readAgain();
    const std::uint64_t save = ++saves;
    {
        const std::scoped_lock lock(writes->mutex);
        userStorage.writeText(path, values.dump(2));
        userStorage.flush();
        writes->latest = save;
        writes->failed = false;
    }

    dirty = false;
}

// A write that waited in the queue while a later save reached the disk is left out, so it never puts older values back.
core::TaskHandle Preferences::saveAsync(UserStorage::Done<void> done, core::Lifetime owner) {
    try {
        readAgain();
    } catch (...) {
        return userStorage.queue([failure = std::current_exception()] { std::rethrow_exception(failure); }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
    }

    dirty = false;
    // clang-format off
    return userStorage.queue([&storage = userStorage, file = path, saved = values, save = ++saves, shared = writes] {
        const std::scoped_lock lock(shared->mutex);
        if (shared->latest > save) {
            return;
        }

        try {
            storage.writeText(file, saved.dump(2));
            storage.flush();
        } catch (...) {
            shared->failed = true;
            throw;
        }

        shared->latest = save;
        shared->failed = false;
    }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
    // clang-format on
}

const core::Json* Preferences::find(std::string_view key) const {
    const core::Json* node = &values;
    for (const std::string& part : splitKey(key)) {
        if (!node->is_object()) {
            return nullptr;
        }

        const auto child = node->find(part);
        if (child == node->end()) {
            return nullptr;
        }

        node = &*child;
    }

    return node;
}

bool Preferences::has(std::string_view key) const {
    return find(key) != nullptr;
}

core::Json Preferences::get(std::string_view key, const core::Json& defaultValue) const {
    const core::Json* value = find(key);
    return value != nullptr ? *value : defaultValue;
}

void Preferences::set(std::string_view key, core::Json value) {
    if (value.is_null()) {
        remove(key);
        return;
    }

    const std::vector<std::string> parts = splitKey(key);
    core::JsonValidator::requireWritableKey(key);
    core::JsonValidator::requireWritable(value);
    core::Json* node = &values;
    for (std::size_t index = 0; index + 1 < parts.size(); ++index) {
        core::Json& child = (*node)[parts[index]];
        if (child.is_null()) {
            child = core::Json::object();
        }

        if (!child.is_object()) {
            throw std::invalid_argument("The preference key \"" + std::string(key) + "\" passes through \"" + parts[index] + "\", which holds a value instead of a group.");
        }

        node = &child;
    }

    (*node)[parts.back()] = std::move(value);
    markChanged(key);
}

bool Preferences::remove(std::string_view key) {
    const std::vector<std::string> parts = splitKey(key);
    if (unread) {
        markChanged(key);
    }

    core::Json* node = &values;
    for (std::size_t index = 0; index + 1 < parts.size(); ++index) {
        const auto child = node->find(parts[index]);
        if (child == node->end() || !child->is_object()) {
            return false;
        }

        node = &*child;
    }

    const bool removed = node->erase(parts.back()) > 0;
    dirty = dirty || removed;
    return removed;
}

void Preferences::clear() {
    known = true;
    unread = false;
    changedKeys.clear();
    values = core::Json::object();
    dirty = true;
}

} // namespace haylen::storage
