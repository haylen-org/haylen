#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::storage {

// Named save slots kept as JSON files in user storage. Each file holds the saved data, a small summary for load menus, the save version of the app, a revision that counts the writes of the slot and a checksum of the rest, and the previous file of a slot stays as its backup, which a read falls back to when the slot is damaged. Writes flush the file and its folder to the disk before and after they replace it, so a crash or a loss of power leaves the old slot or the new one. Slot names use letters, digits, dashes and underscores. Every method may run on any thread, and migrations run on the thread of the read. The asynchronous forms run with the operations of the user storage on the I/O pool and answer on the frame thread, so their migrations run on the I/O pool.
class SaveSlots final {
  public:
    struct Info {
        std::string slot;
        std::int64_t savedAt = 0;
        core::Json summary = nullptr;
        int version = 1;
        std::uint64_t revision = 0;
        bool recovered = false;

        // Whether the file and the backup of the slot are damaged, which only a slot of `list` tells, with its name alone.
        bool damaged = false;
    };

    // A slot as it is stored, before any migration.
    struct Stored {
        core::Json data;
        Info info;
    };

    // Whether an imported slot replaces the slot of the device, or only when its revision is higher, or its save time when the revisions tie.
    enum class ImportPolicy : std::uint8_t {
        Replace,
        KeepNewer,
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

    // Turns the data of one version into the data of the next one.
    using Migration = std::function<core::Json(core::Json data)>;

    // Returns the current time in Unix seconds. Without one, saves are stamped with the system clock.
    using Clock = std::function<std::int64_t()>;

    explicit SaveSlots(UserStorage& storage, std::string folder = "saves", Clock now = {});

    // The version that writes stamp and reads migrate to, 1 by default. Throws `std::invalid_argument` for a version below 1.
    void setVersion(int value);
    [[nodiscard]] int getVersion() const;

    // Registers the step from a version to the next one. Throws `std::invalid_argument` for a version below 1 or an empty migration.
    void addMigration(int fromVersion, Migration migration);
    void clearMigrations();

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

    // Returns the file of a slot as it is stored, or its backup when the file is damaged, for cloud saves to move it to another device. Throws `std::runtime_error` for a slot whose file and backup are damaged.
    [[nodiscard]] std::optional<std::string> exportSlot(std::string_view slot) const;

    // Takes a file that `exportSlot` returned and returns whether it replaced the slot. Throws `std::invalid_argument` for bytes that are not a whole slot, and `NewerVersionError` when they or the slot of the device have a newer version than the app reads, which leaves the slot of the device as it is.
    bool importSlot(std::string_view slot, std::string_view bytes, ImportPolicy policy);

    // Throws at once for data or a summary that JSON text cannot hold, answers the other failures of `write`, such as a bad slot name, and makes the slot durable before it answers.
    core::TaskHandle writeAsync(std::string slot, core::Json data, core::Json summary, UserStorage::Done<Info> done, core::Lifetime owner = {});
    core::TaskHandle readAsync(std::string slot, UserStorage::Done<std::optional<core::Json>> done, core::Lifetime owner = {});
    core::TaskHandle readStoredAsync(std::string slot, UserStorage::Done<std::optional<Stored>> done, core::Lifetime owner = {});
    core::TaskHandle getInfoAsync(std::string slot, UserStorage::Done<std::optional<Info>> done, core::Lifetime owner = {});
    core::TaskHandle removeAsync(std::string slot, UserStorage::Done<bool> done, core::Lifetime owner = {});
    core::TaskHandle listAsync(UserStorage::Done<std::vector<Info>> done, core::Lifetime owner = {});
    core::TaskHandle exportSlotAsync(std::string slot, UserStorage::Done<std::optional<std::string>> done, core::Lifetime owner = {});
    // Makes the slot durable before it answers whether the bytes replaced it.
    core::TaskHandle importSlotAsync(std::string slot, std::string bytes, ImportPolicy policy, UserStorage::Done<bool> done, core::Lifetime owner = {});

  private:
    // The copy of a slot that a read takes: its file, or its backup when the file is damaged.
    struct Sound {
        std::string text;
        core::Json saved;
        bool recovered = false;
    };

    // How deep the lists and objects of a slot file nest, more than the values of a script ever do, so a file from somewhere else never makes the reader recurse without bound.
    static constexpr std::size_t kMaxDepth = 256;
    static constexpr std::string_view kExtension = ".json";
    static constexpr std::string_view kBackupExtension = ".backup.json";

    [[nodiscard]] static bool isValidSlot(std::string_view slot) noexcept;
    [[nodiscard]] static std::int64_t unixSeconds();
    [[nodiscard]] static std::string checksumOf(const core::Json& saved);

    // Parses a stored file and returns it when its fields and its checksum hold.
    [[nodiscard]] static std::optional<core::Json> parse(std::string_view text);
    [[nodiscard]] static Info infoOf(std::string_view slot, const core::Json& saved, bool recovered);

    // Throws `std::invalid_argument` for data or a summary that JSON text cannot hold.
    static void requireStorable(const core::Json& data, const core::Json& summary);
    Info store(std::string_view slot, const core::Json& data, const core::Json& summary);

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

    UserStorage& userStorage;
    std::string directory;
    Clock clock;
    mutable std::mutex mutex;

    // Writes, imports and removals of slots run one at a time, so each one reads the revision that the one before it wrote.
    std::mutex writing;
    int version = 1;
    std::map<int, Migration> migrations;
};

} // namespace haylen::storage

namespace haylen::core {

template <> struct EnumNames<haylen::storage::SaveSlots::ImportPolicy> : EnumTable<haylen::storage::SaveSlots::ImportPolicy> {
    static constexpr std::array<Entry, 2> kNames{{{"replace", Value::Replace}, {"keepNewer", Value::KeepNewer}}};
};

} // namespace haylen::core
