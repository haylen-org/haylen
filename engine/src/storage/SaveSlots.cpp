#include "haylen/storage/SaveSlots.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <format>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/StoredText.hpp"

namespace haylen::storage {

SaveSlots::SaveSlots(UserStorage& storage, std::string folder, Clock now) : userStorage(storage), directory(std::move(folder)), clock(now ? std::move(now) : Clock(&unixSeconds)) {}

bool SaveSlots::isValidSlot(std::string_view slot) noexcept {
    const auto allowed = [](char character) { return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '-' || character == '_'; };
    return !slot.empty() && slot.size() <= 64 && std::ranges::all_of(slot, allowed);
}

std::int64_t SaveSlots::unixSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

void SaveSlots::setVersion(int value) {
    if (value < 1) {
        throw std::invalid_argument("A save version is a whole number from 1.");
    }

    const std::scoped_lock lock(mutex);
    version = value;
}

int SaveSlots::getVersion() const {
    const std::scoped_lock lock(mutex);
    return version;
}

core::Connection SaveSlots::addMigration(int fromVersion, Migration migration, core::Lifetime owner) {
    if (fromVersion < 1 || !migration) {
        throw std::invalid_argument("A save migration needs a version from 1 and a function.");
    }

    auto step = std::make_shared<Step>(fromVersion, std::move(migration), std::move(owner));
    const std::scoped_lock lock(mutex);
    std::erase_if(steps, [](const std::shared_ptr<Step>& added) { return !added->isConnected(); });
    steps.push_back(step);
    return core::Connection(step);
}

SaveSlots::Migration SaveSlots::findMigration(int fromVersion) const {
    const std::scoped_lock lock(mutex);
    for (const std::shared_ptr<Step>& step : std::views::reverse(steps)) {
        if (step->from == fromVersion && step->isConnected() && !step->isBlocked()) {
            return step->migration;
        }
    }

    return {};
}

std::string SaveSlots::pathOf(std::string_view slot) const {
    if (!isValidSlot(slot)) {
        throw std::invalid_argument("The save slot name \"" + std::string(slot) + "\" must use 1 to 64 letters, digits, dashes or underscores.");
    }

    return directory + "/" + std::string(slot) + std::string(kExtension);
}

std::string SaveSlots::backupOf(std::string_view slot) const {
    return directory + "/" + std::string(slot) + std::string(kBackupExtension);
}

SaveSlots::Info SaveSlots::infoOf(std::string_view slot, const SaveCopy& copy, bool recovered) {
    return {.slot = std::string(slot), .id = copy.getId(), .savedAt = copy.getSavedAt(), .summary = copy.getSummary(), .version = copy.getVersion(), .recovered = recovered};
}

// Another thread may remove the file after the check, which leaves it absent, while a file that is still there failed to read.
std::optional<std::string> SaveSlots::readFile(const std::string& path) const {
    if (!userStorage.exists(path)) {
        return std::nullopt;
    }

    try {
        return StoredText::read(userStorage, path);
    } catch (const std::runtime_error&) {
        if (userStorage.exists(path)) {
            throw;
        }

        return std::nullopt;
    }
}

std::optional<SaveSlots::Sound> SaveSlots::findSound(std::string_view slot) const {
    std::optional<std::string> text = readFile(pathOf(slot));
    if (!text) {
        return std::nullopt;
    }

    if (std::optional<SaveCopy> copy = SaveCopy::parse(*text)) {
        return Sound{.text = std::move(*text), .copy = std::move(*copy), .recovered = false};
    }

    std::optional<std::string> backup = readFile(backupOf(slot));
    std::optional<SaveCopy> previous = backup ? SaveCopy::parse(*backup) : std::nullopt;
    if (!previous) {
        return std::nullopt;
    }

    core::Log::warning("The save slot \"{}\" is damaged, and its backup takes its place.", slot);
    return Sound{.text = std::move(*backup), .copy = std::move(*previous), .recovered = true};
}

// An older version of the app cannot read what a newer one saved, so it never writes over it, as an autosave would without a word.
std::optional<SaveSlots::Sound> SaveSlots::findReplaceable(std::string_view slot) const {
    std::optional<Sound> sound = findSound(slot);
    if (sound) {
        requireKnownVersion(slot, sound->copy.getVersion(), getVersion());
    }

    return sound;
}

// A damaged slot falls back to its backup, the file of the write before, and only a slot without a sound copy fails.
std::optional<SaveSlots::Sound> SaveSlots::readSound(std::string_view slot) const {
    std::optional<Sound> sound = findSound(slot);
    if (!sound && exists(slot)) {
        throw std::runtime_error(std::format("The save slot \"{}\" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with \"removeSlot\".", slot));
    }

    return sound;
}

std::optional<SaveSlots::Stored> SaveSlots::load(std::string_view slot) const {
    std::optional<Sound> sound = readSound(slot);
    if (!sound) {
        return std::nullopt;
    }

    return Stored{.data = sound->copy.getData(), .info = infoOf(slot, sound->copy, sound->recovered)};
}

// The file of the slot becomes its backup before another one replaces it, unless it is damaged, which would replace a sound backup with a broken one.
void SaveSlots::keepBackup(std::string_view slot, const std::optional<Sound>& sound) {
    if (sound && !sound->recovered) {
        userStorage.writeText(backupOf(slot), sound->text, UserStorage::Durability::Durable);
    }
}

void SaveSlots::requireStorable(const core::Json& data, const core::Json& summary) {
    core::JsonValidator::requireWritable(data);
    core::JsonValidator::requireWritable(summary);
}

void SaveSlots::requireSummary(const core::Json& summary) {
    if (!summary.is_object()) {
        throw std::invalid_argument("A save summary must be a JSON object.");
    }
}

SaveSlots::Info SaveSlots::write(std::string_view slot, const core::Json& data, const core::Json& summary) {
    requireStorable(data, summary);
    return store(slot, data, summary);
}

SaveCopy SaveSlots::makeCopy(core::Json data, core::Json summary) const {
    requireStorable(data, summary);
    requireSummary(summary);

    return SaveCopy(std::move(data), std::move(summary), clock(), getVersion());
}

std::string SaveSlots::textOf(std::string_view slot, const SaveCopy& copy) {
    std::string text = copy.toText();
    if (core::JsonValidator::findTooDeep(text, SaveCopy::kMaxDepth)) {
        throw std::invalid_argument(std::format("The data of the save slot \"{}\" nests its lists and objects more than {} levels deep. Keep it flatter, such as a list of entries that name their parent.", slot, SaveCopy::kMaxDepth));
    }

    return text;
}

SaveSlots::Info SaveSlots::store(std::string_view slot, core::Json data, core::Json summary) {
    requireSummary(summary);

    const std::string path = pathOf(slot);
    const std::scoped_lock lock(writing);

    // The write goes on from the copy that a read of the slot takes, so its ancestors stay with a slot that a write repaired.
    const std::optional<Sound> sound = findReplaceable(slot);
    const SaveCopy copy(std::move(data), std::move(summary), clock(), getVersion(), sound ? sound->copy.getAncestors() : std::vector<std::string>());
    const std::string text = textOf(slot, copy);
    keepBackup(slot, sound);
    userStorage.writeText(path, text, UserStorage::Durability::Durable);
    return infoOf(slot, copy);
}

std::optional<SaveSlots::Stored> SaveSlots::readStored(std::string_view slot) const {
    return load(slot);
}

SaveSlots::NewerVersionError::NewerVersionError(std::string_view slot, int saved, int known) : std::runtime_error(std::format("The save slot \"{}\" has version {}, which is newer than the version {} this app reads.", slot, saved, known)) {}

core::Failure SaveSlots::NewerVersionError::getFailure() const {
    return {.code = std::string(kCode), .message = what()};
}

void SaveSlots::requireKnownVersion(std::string_view slot, int saved, int known) {
    if (saved > known) {
        throw NewerVersionError(slot, saved, known);
    }
}

core::Json SaveSlots::migrate(std::string_view slot, core::Json data, int fromVersion) const {
    const int target = getVersion();
    requireKnownVersion(slot, fromVersion, target);
    for (int current = fromVersion; current < target; ++current) {
        const Migration migration = findMigration(current);
        if (!migration) {
            throw std::runtime_error(std::format("The save slot \"{}\" has version {} and no migration reaches version {}.", slot, fromVersion, target));
        }

        data = migration(std::move(data));
    }

    return data;
}

std::optional<core::Json> SaveSlots::read(std::string_view slot) const {
    std::optional<Stored> stored = load(slot);
    if (!stored) {
        return std::nullopt;
    }

    return migrate(slot, std::move(stored->data), stored->info.version);
}

std::optional<SaveSlots::Info> SaveSlots::getInfo(std::string_view slot) const {
    std::optional<Stored> stored = load(slot);
    return stored ? std::optional(std::move(stored->info)) : std::nullopt;
}

bool SaveSlots::exists(std::string_view slot) const {
    return userStorage.exists(pathOf(slot));
}

bool SaveSlots::remove(std::string_view slot) {
    const std::string path = pathOf(slot);
    const std::scoped_lock lock(writing);
    // The backup goes first, so a removal that fails halfway leaves the slot and never a backup alone.
    userStorage.remove(backupOf(slot));
    return userStorage.remove(path);
}

std::vector<SaveSlots::Info> SaveSlots::list() const {
    std::vector<Info> saves;
    const std::string prefix = directory + "/";
    for (const std::string& file : userStorage.list(directory)) {
        if (!file.starts_with(prefix) || !file.ends_with(kExtension)) {
            continue;
        }

        const std::string_view slot = std::string_view(file).substr(prefix.size(), file.size() - prefix.size() - kExtension.size());
        if (!isValidSlot(slot)) {
            continue;
        }

        // A slot removed after the folder was listed is left out.
        if (const std::optional<Sound> sound = findSound(slot)) {
            saves.push_back(infoOf(slot, sound->copy, sound->recovered));
        } else if (exists(slot)) {
            saves.push_back({.slot = std::string(slot), .id = {}, .damaged = true});
        }
    }

    // clang-format off
    std::ranges::sort(saves, [](const Info& lhs, const Info& rhs) {
        if (lhs.damaged != rhs.damaged) {
            return rhs.damaged;
        }

        return lhs.savedAt != rhs.savedAt ? lhs.savedAt > rhs.savedAt : lhs.slot < rhs.slot;
    });
    // clang-format on
    return saves;
}

// A slot of a newer version leaves the device as it is, since this version never writes into it.
std::optional<std::string> SaveSlots::exportSlot(std::string_view slot) {
    std::optional<Sound> sound = readSound(slot);
    if (sound && sound->copy.getVersion() > getVersion()) {
        return std::move(sound->text);
    }

    const std::optional<SaveCopy> shared = share(slot);
    return shared ? std::optional(shared->toText()) : std::nullopt;
}

// The note reaches the disk before the copy leaves, so a device never meets its own copy as one of another device, also after a crash or an upload that failed.
std::optional<SaveCopy> SaveSlots::share(std::string_view slot) {
    const std::string path = pathOf(slot);
    const std::scoped_lock lock(writing);
    std::optional<Sound> sound = readSound(slot);
    if (!sound) {
        return std::nullopt;
    }

    requireKnownVersion(slot, sound->copy.getVersion(), getVersion());
    if (sound->copy.markShared() || sound->recovered) {
        userStorage.writeText(path, textOf(slot, sound->copy), UserStorage::Durability::Durable);
    }

    return std::move(sound->copy);
}

SaveSlots::SyncState SaveSlots::importSlot(std::string_view slot, std::string_view bytes, ImportPolicy policy) {
    std::optional<SaveCopy> imported = SaveCopy::parse(bytes);
    if (!imported) {
        throw std::invalid_argument(std::format("The imported save slot \"{}\" is damaged or another version of Haylen saved it, so this app cannot read it. Save it again on the device that it came from and move it once more.", slot));
    }

    const SyncState state = accept(slot, std::move(*imported), policy);
    report(slot, state);
    return state;
}

// A slot that a newer version of the app wrote stays out, since this one could not read it and would lose the slot that it replaces.
SaveSlots::SyncState SaveSlots::accept(std::string_view slot, SaveCopy copy, ImportPolicy policy) {
    const std::string path = pathOf(slot);
    requireKnownVersion(slot, copy.getVersion(), getVersion());
    copy.markShared();
    const std::scoped_lock lock(writing);
    std::optional<Sound> sound = findReplaceable(slot);
    if (sound) {
        const SaveCopy::Origin origin = sound->copy.compare(copy);
        if (origin == SaveCopy::Origin::Same || origin == SaveCopy::Origin::Ahead) {
            return SyncState::Unchanged;
        }

        // The policy decides only between two copies that do not know each other.
        if (origin == SaveCopy::Origin::Apart) {
            if (policy == ImportPolicy::Refuse) {
                return SyncState::Conflict;
            }

            if (policy == ImportPolicy::Keep) {
                userStorage.writeText(path, textOf(slot, SaveCopy::settle(sound->copy, sound->copy, copy)), UserStorage::Durability::Durable);
                return SyncState::Unchanged;
            }

            copy = SaveCopy::settle(copy, copy, sound->copy);
        }
    }

    keepBackup(slot, sound);
    userStorage.writeText(path, textOf(slot, copy), UserStorage::Durability::Durable);
    return SyncState::Replaced;
}

bool SaveSlots::replace(std::string_view slot, std::string_view expectedId, const SaveCopy& copy) {
    const std::string path = pathOf(slot);
    const std::scoped_lock lock(writing);
    const std::optional<Sound> sound = findReplaceable(slot);
    if (!sound || sound->copy.getId() != expectedId) {
        return false;
    }

    // A choice that keeps the data of the device is no new content, so the backup keeps the write before it.
    if (copy.getData() != sound->copy.getData()) {
        keepBackup(slot, sound);
    }

    userStorage.writeText(path, textOf(slot, copy), UserStorage::Durability::Durable);
    return true;
}

void SaveSlots::report(std::string_view slot, SyncState state) {
    const std::scoped_lock lock(mutex);
    if (state != SyncState::Conflict) {
        if (const auto told = conflicts.find(slot); told != conflicts.end()) {
            conflicts.erase(told);
        }

        return;
    }

    if (conflicts.emplace(slot).second) {
        core::Log::warning("The save slot \"{}\" has a conflict: two devices both saved it without knowing of each other. Both copies stay as they are until the player chooses one, with \"storage.resolveSlotAsync\" for a save backend or the policy of \"storage.importSlot\".", slot);
    }
}

core::TaskHandle SaveSlots::writeAsync(std::string slot, core::Json data, core::Json summary, UserStorage::Done<Info> done, core::Lifetime owner) {
    requireStorable(data, summary);
    // clang-format off
    return userStorage.queue([this, slot = std::move(slot), data = std::move(data), summary = std::move(summary)]() mutable {
        return store(slot, std::move(data), std::move(summary));
    }, std::move(done), UserStorage::Durability::Durable, std::move(owner));
    // clang-format on
}

core::TaskHandle SaveSlots::readAsync(std::string slot, UserStorage::Done<std::optional<core::Json>> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot)] { return read(slot); }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
}

core::TaskHandle SaveSlots::readStoredAsync(std::string slot, UserStorage::Done<std::optional<Stored>> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot)] { return readStored(slot); }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
}

core::TaskHandle SaveSlots::getInfoAsync(std::string slot, UserStorage::Done<std::optional<Info>> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot)] { return getInfo(slot); }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
}

core::TaskHandle SaveSlots::removeAsync(std::string slot, UserStorage::Done<bool> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot)] { return remove(slot); }, std::move(done), UserStorage::Durability::Durable, std::move(owner));
}

core::TaskHandle SaveSlots::listAsync(UserStorage::Done<std::vector<Info>> done, core::Lifetime owner) {
    return userStorage.queue([this] { return list(); }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
}

core::TaskHandle SaveSlots::exportSlotAsync(std::string slot, UserStorage::Done<std::optional<std::string>> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot)] { return exportSlot(slot); }, std::move(done), UserStorage::Durability::Durable, std::move(owner));
}

core::TaskHandle SaveSlots::importSlotAsync(std::string slot, std::string bytes, ImportPolicy policy, UserStorage::Done<SyncState> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot), bytes = std::move(bytes), policy] { return importSlot(slot, bytes, policy); }, std::move(done), UserStorage::Durability::Durable, std::move(owner));
}

} // namespace haylen::storage
