#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/storage/SaveCopy.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::storage {

// Named save slots kept as JSON files in user storage. Each file holds the saved data, a small summary for load menus, the save version of the app, the origin that tells two copies of the slot on two devices apart, and a checksum of the rest, and the previous file of a slot stays as its backup, which a read falls back to when the slot is damaged. Writes flush the file and its folder to the disk before and after they replace it, so a crash or a loss of power leaves the old slot or the new one. Slot names use letters, digits, dashes and underscores. Every method may run on any thread, and migrations run on the thread of the read. The asynchronous forms run with the operations of the user storage on the I/O pool and answer on the frame thread, so their migrations run on the I/O pool.
class SaveSlots final {
  public:
    struct Info {
        std::string slot;

        // The id of the write, which no other write has.
        std::string id;
        std::int64_t savedAt = 0;
        core::Json summary = nullptr;
        int version = 1;
        bool recovered = false;

        // Whether the file and the backup of the slot are damaged, which only a slot of `list` tells, with its name alone.
        bool damaged = false;
    };

    // A slot as it is stored, before any migration.
    struct Stored {
        core::Json data;
        Info info;
    };

    // What an import does when the slot of the device and the imported copy both changed. A copy that goes on from the other one never asks.
    enum class ImportPolicy : std::uint8_t {
        // Changes nothing and answers `Conflict`.
        Refuse,
        // The data of the imported copy takes the place of the slot of the device, in a new write that goes on from both copies.
        Replace,
        // The data of the slot of the device stays, in a new write that goes on from both copies, so the other device takes it without asking.
        Keep,
    };

    // How the copy of the device and the one from outside stand after an import, a push or a pull.
    enum class SyncState : std::uint8_t {
        // The save backend holds the copy of the device now.
        Stored,
        // The device holds the copy from outside now.
        Replaced,
        // Nothing had to change.
        Unchanged,
        // The save backend holds a copy that goes on from the one of the device, which a pull takes.
        Behind,
        // Two devices both played, so both copies stay until the player chose.
        Conflict,
    };

    // The failure of a read, a write or an import that meets a slot of a newer version than the app reads, which stays as it is. Its code tells an app to ask the person for an update.
    class NewerVersionError final : public std::runtime_error, public core::FailureSource {
      public:
        static constexpr std::string_view kCode = "newerVersion";

        NewerVersionError(std::string_view slot, int saved, int known);

        [[nodiscard]] core::Failure getFailure() const override;
    };

    // Throws `NewerVersionError` when the version of a slot is above the one that the app reads.
    static void requireKnownVersion(std::string_view slot, int saved, int known);

    // Throws `std::invalid_argument` for a summary that is not an object.
    static void requireSummary(const core::Json& summary);

    // Turns the data of one version into the data of the next one.
    using Migration = std::function<core::Json(core::Json data)>;

    // Returns the current time in Unix seconds. Without one, saves are stamped with the system clock.
    using Clock = std::function<std::int64_t()>;

    explicit SaveSlots(UserStorage& storage, std::string folder = "saves", Clock now = {});

    // The version that writes stamp and reads migrate to, 1 by default. Throws `std::invalid_argument` for a version below 1.
    void setVersion(int value);
    [[nodiscard]] int getVersion() const;

    // Adds the step from a version to the next one until the owner ends or the connection is disconnected, when the step added before it for the same version answers again. Throws `std::invalid_argument` for a version below 1 or an empty migration.
    core::Connection addMigration(int fromVersion, Migration migration, core::Lifetime owner = {});

    // Returns what it wrote. Throws `std::invalid_argument` for a bad slot name, a summary that is not an object, and a string or key that is not valid UTF-8 or a number that is not finite, which JSON cannot hold, and for data that nests its lists and objects more than 256 levels deep. Throws `NewerVersionError` over a slot of a newer version, which only `remove` frees.
    Info write(std::string_view slot, const core::Json& data, const core::Json& summary = core::Json::object());

    // Reads a slot and migrates its data to the version of the app. Throws `NewerVersionError` for a slot of a newer version, and `std::runtime_error` for a slot whose file and backup are damaged and a version that no chain of migrations reaches.
    [[nodiscard]] std::optional<core::Json> read(std::string_view slot) const;
    [[nodiscard]] std::optional<Stored> readStored(std::string_view slot) const;
    [[nodiscard]] core::Json migrate(std::string_view slot, core::Json data, int fromVersion) const;

    [[nodiscard]] std::optional<Info> getInfo(std::string_view slot) const;
    [[nodiscard]] bool exists(std::string_view slot) const;

    // Removes the slot and its backup.
    bool remove(std::string_view slot);

    // Lists every slot, newest first, and then the damaged ones, which a load menu shows without their data.
    [[nodiscard]] std::vector<Info> list() const;

    // Returns the file of a slot, or its backup when the file is damaged, to move it to another device, and notes in the slot that this copy left the device. Throws `std::runtime_error` for a slot whose file and backup are damaged.
    [[nodiscard]] std::optional<std::string> exportSlot(std::string_view slot);

    // Takes a file that `exportSlot` returned by the policy, and returns `Replaced`, `Unchanged` or `Conflict`. Throws `std::invalid_argument` for bytes that are not a whole slot, and `NewerVersionError` when they or the slot of the device have a newer version than the app reads, which leaves the slot of the device as it is.
    SyncState importSlot(std::string_view slot, std::string_view bytes, ImportPolicy policy = ImportPolicy::Refuse);

    // Notes that the copy of the slot leaves the device and returns it, or nothing for a slot that the device lacks. Throws as `write` does for a slot that the app may not replace.
    [[nodiscard]] std::optional<SaveCopy> share(std::string_view slot);

    // Takes a copy from outside the device as `importSlot` does.
    SyncState accept(std::string_view slot, SaveCopy copy, ImportPolicy policy);

    // Writes a copy that a player chose or merged, and returns whether it did, which it does not once another write came after the copy of the id.
    bool replace(std::string_view slot, std::string_view expectedId, const SaveCopy& copy);

    // Makes the copy of a new write, whose data and summary are checked as `write` checks them.
    [[nodiscard]] SaveCopy makeCopy(core::Json data, core::Json summary) const;

    // Returns the text of the file of a copy. Throws `std::invalid_argument` for one that nests its lists and objects more than 256 levels deep.
    [[nodiscard]] static std::string textOf(std::string_view slot, const SaveCopy& copy);
    [[nodiscard]] static Info infoOf(std::string_view slot, const SaveCopy& copy, bool recovered = false);

    // Tells how a slot stands to its copy outside the device, whose conflict the log says once until it is settled.
    void report(std::string_view slot, SyncState state);

    // Throws at once for data or a summary that JSON text cannot hold, answers the other failures of `write`, such as a bad slot name, and makes the slot durable before it answers.
    core::TaskHandle writeAsync(std::string slot, core::Json data, core::Json summary, UserStorage::Done<Info> done, core::Lifetime owner = {});
    core::TaskHandle readAsync(std::string slot, UserStorage::Done<std::optional<core::Json>> done, core::Lifetime owner = {});
    core::TaskHandle readStoredAsync(std::string slot, UserStorage::Done<std::optional<Stored>> done, core::Lifetime owner = {});
    core::TaskHandle getInfoAsync(std::string slot, UserStorage::Done<std::optional<Info>> done, core::Lifetime owner = {});
    core::TaskHandle removeAsync(std::string slot, UserStorage::Done<bool> done, core::Lifetime owner = {});
    core::TaskHandle listAsync(UserStorage::Done<std::vector<Info>> done, core::Lifetime owner = {});
    core::TaskHandle exportSlotAsync(std::string slot, UserStorage::Done<std::optional<std::string>> done, core::Lifetime owner = {});
    // Makes the slot durable before it answers what became of the bytes.
    core::TaskHandle importSlotAsync(std::string slot, std::string bytes, ImportPolicy policy, UserStorage::Done<SyncState> done, core::Lifetime owner = {});

  private:
    // The copy of a slot that a read takes: its file, or its backup when the file is damaged.
    struct Sound {
        std::string text;
        SaveCopy copy;
        bool recovered = false;
    };

    static constexpr std::string_view kExtension = ".json";
    static constexpr std::string_view kBackupExtension = ".backup.json";

    [[nodiscard]] static bool isValidSlot(std::string_view slot) noexcept;
    [[nodiscard]] static std::int64_t unixSeconds();

    // Throws `std::invalid_argument` for data or a summary that JSON text cannot hold.
    static void requireStorable(const core::Json& data, const core::Json& summary);
    Info store(std::string_view slot, core::Json data, core::Json summary);

    [[nodiscard]] std::string pathOf(std::string_view slot) const;
    [[nodiscard]] std::string backupOf(std::string_view slot) const;
    [[nodiscard]] std::optional<std::string> readFile(const std::string& path) const;

    // Returns nothing for a slot that the device lacks and for one whose file and backup are damaged, and logs that the backup takes the place of the file.
    [[nodiscard]] std::optional<Sound> findSound(std::string_view slot) const;

    // Finds the copy of a slot that a write replaces, and throws `NewerVersionError` for one of a newer version.
    [[nodiscard]] std::optional<Sound> findReplaceable(std::string_view slot) const;

    // Returns nothing for a slot that the device lacks, and throws for one whose file and backup are damaged.
    [[nodiscard]] std::optional<Sound> readSound(std::string_view slot) const;
    [[nodiscard]] std::optional<Stored> load(std::string_view slot) const;
    void keepBackup(std::string_view slot, const std::optional<Sound>& sound);

    // The migration from one version with the link of its connection, which reads on any thread ask.
    struct Step final : core::Connection::Link {
        Step(int start, Migration work, core::Lifetime lifetime) : from(start), migration(std::move(work)), owner(std::move(lifetime)) {}

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

        int from;
        Migration migration;
        core::Lifetime owner;
        std::atomic<bool> connected = true;
        std::atomic<bool> blocked = false;
    };

    // The migration that takes the data of a version to the next one, or nothing without one.
    [[nodiscard]] Migration findMigration(int fromVersion) const;

    UserStorage& userStorage;
    std::string directory;
    Clock clock;
    mutable std::mutex mutex;

    // Writes, imports and removals of slots run one at a time, so each one goes on from the copy that the one before it wrote.
    std::mutex writing;

    // The slots whose conflict the log told.
    std::set<std::string, std::less<>> conflicts;
    int version = 1;
    std::vector<std::shared_ptr<Step>> steps;
};

} // namespace haylen::storage

namespace haylen::core {

template <> struct EnumNames<haylen::storage::SaveSlots::ImportPolicy> : EnumTable<haylen::storage::SaveSlots::ImportPolicy> {
    static constexpr std::array<Entry, 3> kNames{{{"refuse", Value::Refuse}, {"replace", Value::Replace}, {"keep", Value::Keep}}};
};

template <> struct EnumNames<haylen::storage::SaveSlots::SyncState> : EnumTable<haylen::storage::SaveSlots::SyncState> {
    static constexpr std::array<Entry, 5> kNames{{{"stored", Value::Stored}, {"replaced", Value::Replaced}, {"unchanged", Value::Unchanged}, {"behind", Value::Behind}, {"conflict", Value::Conflict}}};
};

} // namespace haylen::core
