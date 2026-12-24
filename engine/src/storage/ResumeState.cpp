#include "haylen/storage/ResumeState.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/StoredText.hpp"

namespace haylen::storage {

ResumeState::ResumeState(UserStorage& storage, std::string file) : userStorage(storage), path(std::move(file)) {}

void ResumeState::load() {
    restored.reset();

    if (!userStorage.exists(path)) {
        return;
    }

    // A file that cannot be read now belongs to the run before, so it goes once this run came back or stopped, as its own would.
    written = true;
    const core::Json stored = core::Json::parse(StoredText::read(userStorage, path), nullptr, false);
    discard();
    const auto savedAt = stored.is_object() ? stored.find("savedAt") : stored.end();
    if (stored.is_discarded() || !stored.is_object() || savedAt == stored.end() || !savedAt->is_number() || !stored.contains("value")) {
        throw std::runtime_error("The resume state \"" + path + "\" is damaged, so the app starts without it.");
    }

    restored = Restored{.value = stored.at("value"), .age = std::max(0.0, now() - savedAt->get<double>())};
}

void ResumeState::set(core::Json state) {
    core::JsonValidator::requireWritable(state);
    value = std::move(state);
}

void ResumeState::save() {
    if (value.is_null()) {
        discard();
        return;
    }

    userStorage.writeText(path, core::Json{{"savedAt", now()}, {"value", value}}.dump(), UserStorage::Durability::Durable);
    userStorage.flush();
    written = true;
}

void ResumeState::discard() {
    if (!std::exchange(written, false)) {
        return;
    }

    userStorage.remove(path);
    userStorage.flush();
}

double ResumeState::now() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// The time of the save is the time of the call, when the app went to the background, and not the time that the I/O pool reached it.
core::TaskHandle ResumeState::saveAsync(UserStorage::Done<void> done, core::Lifetime owner) {
    if (value.is_null()) {
        return discardAsync(std::move(done), std::move(owner));
    }

    written = true;
    // clang-format off
    return userStorage.queue([&storage = userStorage, file = path, saved = core::Json{{"savedAt", now()}, {"value", value}}] {
        storage.writeText(file, saved.dump(), UserStorage::Durability::Durable);
    }, std::move(done), UserStorage::Durability::Durable, std::move(owner));
    // clang-format on
}

core::TaskHandle ResumeState::discardAsync(UserStorage::Done<void> done, core::Lifetime owner) {
    const bool removing = std::exchange(written, false);
    const UserStorage::Durability durability = removing ? UserStorage::Durability::Durable : UserStorage::Durability::Atomic;
    // clang-format off
    return userStorage.queue([&storage = userStorage, file = path, removing] {
        if (removing) {
            storage.remove(file);
        }
    }, std::move(done), durability, std::move(owner));
    // clang-format on
}

} // namespace haylen::storage
