#pragma once

#include <array>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/storage/CloudSaves.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"

struct lua_State;

namespace haylen::lua::storage {
// Installs `haylen.storage`, which reads and writes the private files of the user and the save slots kept among them, on the frame thread or, with the functions whose names end in `Async`, on the I/O pool, and the class `SharedStorage` of the files of an app group, whose methods are the file functions of the module.
class StorageBinding final {
  public:
    // A save slot that the app wrote, valid while the event is delivered.
    struct SaveSlotWritten {
        std::string_view slot;
        int version = 1;

        static void describe(haylen::core::TypeBuilder<SaveSlotWritten>& type) {
            type.name("SaveSlotWritten").category(haylen::core::TypeDescriptor::Category::Event).field<&SaveSlotWritten::slot>("slot").field<&SaveSlotWritten::version>("version");
        }
    };

    // The files of an app group, which the storage plugin opens by the name of the group.
    struct SharedStorage {
        std::string group;
    };

    static void addEvents(haylen::core::TypeRegistry& types);

    static void install(lua_State* L);

  private:
    // Which storage a file function reads and writes: the storage of the app, whose module functions take the path first, or the storage of an app group, whose methods take the `SharedStorage` first.
    enum class Target : std::uint8_t {
        App,
        Group,
    };

    // The storage of a call and the index of its first argument after the storage.
    struct Located {
        haylen::storage::UserStorage& storage;
        int first = 1;
    };

    // The section of the resume store that the scripts of the app keep.
    static constexpr std::string_view kResumeSection = "app";

    [[nodiscard]] static haylen::storage::UserStorage& getUserStorage(lua_State* L);
    [[nodiscard]] static haylen::storage::SaveSlots& getSaveSlots(lua_State* L);
    [[nodiscard]] static haylen::storage::CloudSaves& getCloudSaves(lua_State* L);
    // Reads the `policy` of the option table at the index, which accepts the names of `accepted`, and returns `refuse` without it.
    [[nodiscard]] static haylen::storage::SaveSlots::ImportPolicy readImportPolicy(lua_State* L, int index, std::initializer_list<lua::Table::FieldNames> accepted);
    [[nodiscard]] static Located locate(lua_State* L, Target target);

    // The name of a file function in the errors of its promise, such as `storage.readTextAsync` or `SharedStorage:readTextAsync`.
    [[nodiscard]] static const char* describe(Target target, const char* module, const char* method);

    // Converts the Lua value at index to JSON that user storage can write, raising at once for what JSON text cannot hold.
    [[nodiscard]] static haylen::core::Json readStorable(lua_State* L, int index);
    static void pushInfo(lua_State* L, const haylen::storage::SaveSlots::Info& info);
    static void pushInfoList(lua_State* L, const std::vector<haylen::storage::SaveSlots::Info>& infos);
    static void pushText(lua_State* L, const std::string& text);
    static void pushBoolean(lua_State* L, const bool& value);
    static void pushFiles(lua_State* L, const std::vector<std::string>& files);
    static void pushJson(lua_State* L, const haylen::core::Json& value);
    static void pushOptionalInfo(lua_State* L, const std::optional<haylen::storage::SaveSlots::Info>& info);
    static void pushWritten(lua_State* L, const haylen::storage::SaveSlots::Info& info);
    static void pushSynced(lua_State* L, const haylen::storage::CloudSaves::Synced& synced);

    // Reads the id of the copy `side` of the answer whose conflict the player settled.
    [[nodiscard]] static std::string readCopyId(lua_State* L, int answer, const char* side);
    [[nodiscard]] static haylen::storage::CloudSaves::Resolution readResolution(lua_State* L, int answer, int choice);

    // Returns the answer of a storage operation, which settles the promise on the frame thread with what `push` pushes for the value, or rejects it with the failure of the operation.
    template <typename Value, typename Push> [[nodiscard]] static haylen::storage::UserStorage::Done<Value> answer(lua_State* L, const lua::Promise& promise, Push push) {
        lua_State* main = lua::Runtime::getMainThread(L);
        // clang-format off
        return [promise, main, push = std::move(push)](haylen::core::Result<Value> result) {
            if (!result.isOk()) {
                promise.reject(std::move(result).getFailure());
                return;
            }

            settle(main, promise, push, result.getValue());
        };
        // clang-format on
    }

    // Returns the answer of an operation without a value, which resolves the promise with `true`.
    [[nodiscard]] static haylen::storage::UserStorage::Done<void> answer(const lua::Promise& promise);

    // Pushes the value on the main thread `L` in a protected call and resolves the promise with it, or rejects the promise with the error that the push raised, such as a migration that fails or JSON that Lua cannot hold.
    template <typename Value, typename Push> static void settle(lua_State* L, const lua::Promise& promise, const Push& push, const Value& value) {
        std::shared_ptr<lua::Reference> pushed;
        try {
            // clang-format off
            lua::Runtime::protectedRun(L, [&push, &value, &pushed](lua_State* state) {
                push(state, value);
                pushed = std::make_shared<lua::Reference>(state, -1);
            });
            // clang-format on
        } catch (const std::exception& error) {
            promise.reject(haylen::core::Failure::from(error));
            return;
        }

        promise.resolveWith([pushed](lua_State* state) { pushed->push(state); });
    }

    // The registry key of the table of Lua migrations, from the version each one upgrades.
    static constexpr const char* kMigrations = "haylen.storage.migrations";
    static constexpr std::array<std::string_view, 1> kImportOptions{"policy"};
    static constexpr std::array<std::string_view, 1> kWriteOptions{"summary"};
    static constexpr std::array<std::string_view, 2> kMergeOptions{"data", "summary"};

    // Pushes the data of a slot, which the migrations of the app bring to its version, or `nil` for a slot that is not there.
    static void pushStored(lua_State* L, const std::string& slot, const std::optional<haylen::storage::SaveSlots::Stored>& stored);

    // Runs the Lua migrations of the slot from its version to the version of the app on the data at the top of the stack, which the migrated data replaces. The migrations are plain functions that may not yield.
    static void migrate(lua_State* L, const std::string& slot, int fromVersion);
    static void publishWrite(lua_State* L, const haylen::storage::SaveSlots::Info& info);

    template <Target Where> static int readText(lua_State* L);
    template <Target Where> static int writeText(lua_State* L);
    template <Target Where> static int readJson(lua_State* L);
    template <Target Where> static int writeJson(lua_State* L);
    template <Target Where> static int exists(lua_State* L);
    template <Target Where> static int remove(lua_State* L);
    template <Target Where> static int list(lua_State* L);
    template <Target Where> static int flush(lua_State* L);
    template <Target Where> static int root(lua_State* L);
    static int setSaveVersion(lua_State* L);
    static int saveVersion(lua_State* L);
    static int addMigration(lua_State* L);
    static int clearMigrations(lua_State* L);
    static int exportSlot(lua_State* L);
    static int importSlot(lua_State* L);
    // The summary that the options at index name, or an empty one.
    [[nodiscard]] static haylen::core::Json readSummary(lua_State* L, int index);
    static int writeSlot(lua_State* L);
    static int readSlot(lua_State* L);
    static int slotInfo(lua_State* L);
    static int slotExists(lua_State* L);
    static int removeSlot(lua_State* L);
    static int listSlots(lua_State* L);
    template <Target Where> static int readTextAsync(lua_State* L);
    template <Target Where> static int writeTextAsync(lua_State* L);
    template <Target Where> static int readJsonAsync(lua_State* L);
    template <Target Where> static int writeJsonAsync(lua_State* L);
    template <Target Where> static int removeAsync(lua_State* L);
    template <Target Where> static int listAsync(lua_State* L);
    static int writeSlotAsync(lua_State* L);
    static int readSlotAsync(lua_State* L);
    static int slotInfoAsync(lua_State* L);
    static int removeSlotAsync(lua_State* L);
    static int listSlotsAsync(lua_State* L);
    static int pushSlotAsync(lua_State* L);
    static int pullSlotAsync(lua_State* L);
    static int resolveSlotAsync(lua_State* L);
    static int readRemoteSlotAsync(lua_State* L);
    static int listRemoteSlotsAsync(lua_State* L);
    static int removeRemoteSlotAsync(lua_State* L);
    static int setResumeState(lua_State* L);
    static int resumeState(lua_State* L);
    static int refusal(lua_State* L);
    static int shared(lua_State* L);
    static int group(lua_State* L);
    static void installSharedStorage(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::storage

namespace haylen::lua {

template <> struct Type<haylen::lua::storage::StorageBinding::SharedStorage> {
    static constexpr const char* kName = "haylen.SharedStorage";
    using Storage = haylen::lua::storage::StorageBinding::SharedStorage;
};

} // namespace haylen::lua
