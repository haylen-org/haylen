#pragma once

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/storage/SaveSlots.hpp"

struct lua_State;

namespace haylen::lua {
class Promise;
}

namespace haylen::storage {
class UserStorage;
}

namespace haylen::lua::storage {
// Installs `haylen.storage`, which reads and writes the private files of the user and the save slots kept among them, on the frame thread or, with the functions whose names end in `Async`, on the I/O pool.
class StorageBinding final {
  public:
    // A save slot that the app wrote, valid while the event is delivered.
    struct SaveSlotWritten {
        std::string_view slot;
        std::uint64_t revision = 0;
        int version = 1;

        static void describe(haylen::core::TypeBuilder<SaveSlotWritten>& type) {
            type.name("SaveSlotWritten").category(haylen::core::TypeDescriptor::Category::Event).field<&SaveSlotWritten::slot>("slot").field<&SaveSlotWritten::revision>("revision").field<&SaveSlotWritten::version>("version");
        }
    };

    static void registerEvents(haylen::core::TypeRegistry& types);

    static void install(lua_State* L);

  private:
    // Pushes the result of an operation on the frame thread.
    using Pusher = std::function<void(lua_State*)>;

    [[nodiscard]] static haylen::storage::UserStorage& getUserStorage(lua_State* L);
    [[nodiscard]] static haylen::storage::SaveSlots& getSaveSlots(lua_State* L);

    // Converts the Lua value at index to JSON that user storage can write, raising at once for what JSON text cannot hold.
    [[nodiscard]] static haylen::core::Json readStorable(lua_State* L, int index);
    static void pushInfo(lua_State* L, const haylen::storage::SaveSlots::Info& info);
    [[nodiscard]] static Pusher pushJson(haylen::core::Json value);
    [[nodiscard]] static Pusher pushInfos(std::vector<haylen::storage::SaveSlots::Info> infos);

    // Queues work with the other storage operations on the I/O pool and pushes a promise that settles on the frame thread with the value that the pusher returned by `work` pushes, or rejects with what `work` or the pusher threw. A durable operation flushes user storage before it settles. The `owner` and the `cancel` of the options at index give the call up, while the operation that reached the queue still runs to its end.
    static int queue(lua_State* L, int options, std::string_view function, bool durable, std::function<Pusher()> work);

    // Pushes the result on the main thread `L` and resolves the promise with it, or rejects the promise with the error the pusher raised.
    static void settle(lua_State* L, const lua::Promise& promise, const Pusher& pushResult);

    // The registry key of the table of Lua migrations, from the version each one upgrades.
    static constexpr const char* kMigrations = "haylen.storage.migrations";
    static constexpr std::array<std::string_view, 1> kImportOptions{"policy"};

    // Runs the Lua migrations of the slot from its version to the version of the app on the data at the top of the stack, which the migrated data replaces. The migrations are plain functions that may not yield.
    static void migrate(lua_State* L, const std::string& slot, int fromVersion);
    static void publishWrite(lua_State* L, const haylen::storage::SaveSlots::Info& info);

    static int readText(lua_State* L);
    static int writeText(lua_State* L);
    static int readJson(lua_State* L);
    static int writeJson(lua_State* L);
    static int exists(lua_State* L);
    static int remove(lua_State* L);
    static int list(lua_State* L);
    static int flush(lua_State* L);
    static int root(lua_State* L);
    static int setSaveVersion(lua_State* L);
    static int saveVersion(lua_State* L);
    static int addMigration(lua_State* L);
    static int exportSlot(lua_State* L);
    static int importSlot(lua_State* L);
    static int writeSlot(lua_State* L);
    static int readSlot(lua_State* L);
    static int slotInfo(lua_State* L);
    static int slotExists(lua_State* L);
    static int removeSlot(lua_State* L);
    static int listSlots(lua_State* L);
    static int readTextAsync(lua_State* L);
    static int writeTextAsync(lua_State* L);
    static int readJsonAsync(lua_State* L);
    static int writeJsonAsync(lua_State* L);
    static int removeAsync(lua_State* L);
    static int listAsync(lua_State* L);
    static int writeSlotAsync(lua_State* L);
    static int readSlotAsync(lua_State* L);
    static int slotInfoAsync(lua_State* L);
    static int removeSlotAsync(lua_State* L);
    static int listSlotsAsync(lua_State* L);
    static int setResumeState(lua_State* L);
    static int resumeState(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::storage
