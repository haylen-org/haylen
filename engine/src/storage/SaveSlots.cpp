#include "haylen/storage/SaveSlots.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/core/Fnv1a.hpp"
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

void SaveSlots::addMigration(int fromVersion, Migration migration) {
    if (fromVersion < 1 || !migration) {
        throw std::invalid_argument("A save migration needs a version from 1 and a function.");
    }

    const std::scoped_lock lock(mutex);
    migrations.insert_or_assign(fromVersion, std::move(migration));
}

void SaveSlots::clearMigrations() {
    const std::scoped_lock lock(mutex);
    migrations.clear();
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

// The checksum covers every field but itself, in the order of the keys, which JSON objects keep sorted.
std::string SaveSlots::checksumOf(const core::Json& saved) {
    core::Json payload = saved;
    payload.erase("checksum");
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(payload.dump());
    return std::format("{:016x}", hash.getValue());
}

// The checksum only finds damage, since anyone can compute it again, so every field is checked to hold what a write stores, and the depth before anything walks the value.
std::optional<core::Json> SaveSlots::parse(std::string_view text) {
    if (core::JsonValidator::findTooDeep(text, kMaxDepth)) {
        return std::nullopt;
    }

    core::Json saved = core::Json::parse(text, nullptr, false);
    if (!saved.is_object()) {
        return std::nullopt;
    }

    const auto isInteger = [&saved](const char* key) { return saved.contains(key) && saved.at(key).is_number_integer(); };
    const bool versionFits = isInteger("version") && saved.at("version").get<std::int64_t>() >= 1 && saved.at("version").get<std::int64_t>() <= std::numeric_limits<int>::max();
    const bool revisionFits = saved.contains("revision") && saved.at("revision").is_number_unsigned();
    const bool valid = saved.contains("data") && saved.contains("summary") && saved.at("summary").is_object() && isInteger("savedAt") && versionFits && revisionFits && saved.contains("checksum") && saved.at("checksum").is_string();
    if (!valid || saved.at("checksum").get<std::string>() != checksumOf(saved)) {
        return std::nullopt;
    }

    return saved;
}

SaveSlots::Info SaveSlots::infoOf(std::string_view slot, const core::Json& saved, bool recovered) {
    return {.slot = std::string(slot), .savedAt = saved.at("savedAt").get<std::int64_t>(), .summary = saved.at("summary"), .version = saved.at("version").get<int>(), .revision = saved.at("revision").get<std::uint64_t>(), .recovered = recovered};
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

    if (std::optional<core::Json> saved = parse(*text)) {
        return Sound{.text = std::move(*text), .saved = std::move(*saved), .recovered = false};
    }

    std::optional<std::string> backup = readFile(backupOf(slot));
    std::optional<core::Json> previous = backup ? parse(*backup) : std::nullopt;
    if (!previous) {
        return std::nullopt;
    }

    core::Log::warning("The save slot \"{}\" is damaged, and its backup of revision {} takes its place.", slot, previous->at("revision").get<std::uint64_t>());
    return Sound{.text = std::move(*backup), .saved = std::move(*previous), .recovered = true};
}

// An older version of the app cannot read what a newer one saved, so it never writes over it, as an autosave would without a word.
std::optional<SaveSlots::Sound> SaveSlots::findReplaceable(std::string_view slot) const {
    std::optional<Sound> sound = findSound(slot);
    if (sound) {
        requireKnownVersion(slot, sound->saved.at("version").get<int>(), getVersion());
    }

    return sound;
}

// A damaged slot falls back to its backup, the file of the write before, and only a slot without a sound copy fails.
std::optional<SaveSlots::Sound> SaveSlots::readSound(std::string_view slot) const {
    std::optional<Sound> sound = findSound(slot);
    if (!sound && exists(slot)) {
        throw std::runtime_error("The save slot \"" + std::string(slot) + "\" is damaged.");
    }

    return sound;
}

std::optional<SaveSlots::Stored> SaveSlots::load(std::string_view slot) const {
    std::optional<Sound> sound = readSound(slot);
    if (!sound) {
        return std::nullopt;
    }

    Info info = infoOf(slot, sound->saved, sound->recovered);
    return Stored{.data = std::move(sound->saved.at("data")), .info = std::move(info)};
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

SaveSlots::Info SaveSlots::write(std::string_view slot, const core::Json& data, const core::Json& summary) {
    requireStorable(data, summary);
    return store(slot, data, summary);
}

SaveSlots::Info SaveSlots::store(std::string_view slot, const core::Json& data, const core::Json& summary) {
    if (!summary.is_object()) {
        throw std::invalid_argument("A save summary must be a JSON object.");
    }

    const std::string path = pathOf(slot);
    const std::scoped_lock lock(writing);

    // The revision goes on from the copy that a read of the slot takes, so a slot that a write repaired never counts as older than its copy in the cloud.
    const std::optional<Sound> sound = findReplaceable(slot);
    const std::uint64_t revision = sound ? sound->saved.at("revision").get<std::uint64_t>() : 0;
    core::Json saved{{"version", getVersion()}, {"revision", revision + 1}, {"savedAt", clock()}, {"summary", summary}, {"data", data}};
    saved["checksum"] = checksumOf(saved);
    const std::string text = saved.dump();
    if (core::JsonValidator::findTooDeep(text, kMaxDepth)) {
        throw std::invalid_argument(std::format("The data of the save slot \"{}\" nests its lists and objects more than {} levels deep. Keep it flatter, such as a list of entries that name their parent.", slot, kMaxDepth));
    }

    keepBackup(slot, sound);
    userStorage.writeText(path, text, UserStorage::Durability::Durable);
    return infoOf(slot, saved, false);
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
    std::map<int, Migration> steps;
    int target = 1;
    {
        const std::scoped_lock lock(mutex);
        steps = migrations;
        target = version;
    }
    requireKnownVersion(slot, fromVersion, target);
    for (int current = fromVersion; current < target; ++current) {
        const auto step = steps.find(current);
        if (step == steps.end()) {
            throw std::runtime_error(std::format("The save slot \"{}\" has version {} and no migration reaches version {}.", slot, fromVersion, target));
        }

        data = step->second(std::move(data));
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
            saves.push_back(infoOf(slot, sound->saved, sound->recovered));
        } else if (exists(slot)) {
            saves.push_back({.slot = std::string(slot), .damaged = true});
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

std::optional<std::string> SaveSlots::exportSlot(std::string_view slot) const {
    std::optional<Sound> sound = readSound(slot);
    return sound ? std::optional(std::move(sound->text)) : std::nullopt;
}

// A slot that a newer version of the app wrote stays out, since this one could not read it and would lose the slot that it replaces.
bool SaveSlots::importSlot(std::string_view slot, std::string_view bytes, ImportPolicy policy) {
    const std::optional<core::Json> imported = parse(bytes);
    if (!imported) {
        throw std::invalid_argument("The imported save slot \"" + std::string(slot) + "\" is damaged.");
    }

    const std::string path = pathOf(slot);
    requireKnownVersion(slot, imported->at("version").get<int>(), getVersion());
    const std::scoped_lock lock(writing);
    const std::optional<Sound> sound = findReplaceable(slot);
    if (policy == ImportPolicy::KeepNewer && sound) {
        const auto key = [](const core::Json& value) { return std::pair(value.at("revision").get<std::uint64_t>(), value.at("savedAt").get<std::int64_t>()); };
        if (key(*imported) <= key(sound->saved)) {
            return false;
        }
    }

    keepBackup(slot, sound);
    userStorage.writeText(path, std::string(bytes), UserStorage::Durability::Durable);
    return true;
}

core::TaskHandle SaveSlots::writeAsync(std::string slot, core::Json data, core::Json summary, UserStorage::Done<Info> done, core::Lifetime owner) {
    requireStorable(data, summary);
    // clang-format off
    return userStorage.queue([this, slot = std::move(slot), data = std::move(data), summary = std::move(summary)] {
        return store(slot, data, summary);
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
    return userStorage.queue([this, slot = std::move(slot)] { return exportSlot(slot); }, std::move(done), UserStorage::Durability::Atomic, std::move(owner));
}

core::TaskHandle SaveSlots::importSlotAsync(std::string slot, std::string bytes, ImportPolicy policy, UserStorage::Done<bool> done, core::Lifetime owner) {
    return userStorage.queue([this, slot = std::move(slot), bytes = std::move(bytes), policy] { return importSlot(slot, bytes, policy); }, std::move(done), UserStorage::Durability::Durable, std::move(owner));
}

} // namespace haylen::storage
