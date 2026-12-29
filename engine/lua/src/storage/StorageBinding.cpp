#include "storage/StorageBinding.hpp"

#include <lua.hpp>

#include <array>
#include <exception>
#include <format>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "haylen/storage/UnavailableError.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/StorageFailures.hpp"

namespace haylen::lua::storage {

haylen::storage::UserStorage& StorageBinding::getUserStorage(lua_State* L) {
    return lua::Runtime::getEngine(L).getStorage();
}

haylen::storage::SaveSlots& StorageBinding::getSaveSlots(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::storage::StoragePlugin>().getSaveSlots();
}

haylen::storage::SaveSlots::ImportPolicy StorageBinding::readImportPolicy(lua_State* L, int index, std::initializer_list<lua::Table::FieldNames> accepted) {
    if (lua_isnoneornil(L, index)) {
        return haylen::storage::SaveSlots::ImportPolicy::Refuse;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, accepted);
    std::string name;
    fields.read("policy", name);
    if (name.empty()) {
        return haylen::storage::SaveSlots::ImportPolicy::Refuse;
    }

    const std::optional<haylen::storage::SaveSlots::ImportPolicy> found = haylen::core::EnumNames<haylen::storage::SaveSlots::ImportPolicy>::fromName(name);
    if (!found) {
        throw std::invalid_argument("The policy of an imported save slot must be \"refuse\", \"replace\" or \"keep\".");
    }

    return *found;
}

haylen::storage::CloudSaves& StorageBinding::getCloudSaves(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::storage::StoragePlugin>().getCloudSaves();
}

haylen::core::Json StorageBinding::readStorable(lua_State* L, int index) {
    haylen::core::Json value = lua::JsonConverter::read(L, index);
    haylen::core::JsonValidator::requireWritable(value);
    return value;
}

void StorageBinding::pushInfo(lua_State* L, const haylen::storage::SaveSlots::Info& info) {
    lua_createtable(L, 0, info.damaged ? 2 : 6);
    lua::Stack::push(L, info.slot);
    lua_setfield(L, -2, "slot");
    if (info.damaged) {
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, "damaged");
        return;
    }

    lua_pushinteger(L, info.version);
    lua_setfield(L, -2, "version");
    lua::Stack::push(L, info.id);
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, info.recovered);
    lua_setfield(L, -2, "recovered");
    lua::Stack::push(L, info.savedAt);
    lua_setfield(L, -2, "savedAt");
    lua::JsonConverter::push(L, info.summary);
    lua_setfield(L, -2, "summary");
}

StorageBinding::Located StorageBinding::locate(lua_State* L, Target target) {
    if (target == Target::App) {
        return {.storage = getUserStorage(L), .first = 1};
    }

    const SharedStorage& shared = lua::Userdata::check<SharedStorage>(L, 1);
    return {.storage = lua::Runtime::getEngine(L).getService<haylen::storage::StoragePlugin>().getSharedStorage(shared.group), .first = 2};
}

const char* StorageBinding::describe(Target target, const char* module, const char* method) {
    return target == Target::App ? module : method;
}

template <StorageBinding::Target Where> int StorageBinding::readText(lua_State* L) {
    const Located located = locate(L, Where);
    const auto path = lua::Stack::read<std::string_view>(L, located.first);
    lua::Stack::push(L, StorageFailures::run([&] { return located.storage.readText(path); }));
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::writeText(lua_State* L) {
    const Located located = locate(L, Where);
    const auto path = lua::Stack::read<std::string_view>(L, located.first);
    const auto text = lua::Stack::read<std::string_view>(L, located.first + 1);
    StorageFailures::run([&] { located.storage.writeText(path, text); });
    return 0;
}

template <StorageBinding::Target Where> int StorageBinding::readJson(lua_State* L) {
    const Located located = locate(L, Where);
    const auto path = lua::Stack::read<std::string_view>(L, located.first);
    lua::JsonConverter::push(L, haylen::core::JsonValidator::parse(StorageFailures::run([&] { return located.storage.readText(path); }), path));
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::writeJson(lua_State* L) {
    const Located located = locate(L, Where);
    const std::string_view path = lua::Stack::read<std::string_view>(L, located.first);
    const std::string text = readStorable(L, located.first + 1).dump(2);
    StorageFailures::run([&] { located.storage.writeText(path, text); });
    return 0;
}

template <StorageBinding::Target Where> int StorageBinding::exists(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Stack::push(L, located.storage.exists(lua::Stack::read<std::string_view>(L, located.first)));
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::remove(lua_State* L) {
    const Located located = locate(L, Where);
    const auto path = lua::Stack::read<std::string_view>(L, located.first);
    lua::Stack::push(L, StorageFailures::run([&] { return located.storage.remove(path); }));
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::list(lua_State* L) {
    const Located located = locate(L, Where);
    const std::string_view directory = lua_isnoneornil(L, located.first) ? std::string_view{} : lua::Stack::read<std::string_view>(L, located.first);
    lua::Stack::push(L, located.storage.list(directory));
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::flush(lua_State* L) {
    const Located located = locate(L, Where);
    StorageFailures::run([&] { located.storage.flush(); });
    return 0;
}

// Returns the absolute path of the storage folder, where Varn's `fs` module reads and writes asynchronously.
template <StorageBinding::Target Where> int StorageBinding::root(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Stack::push(L, StorageFailures::run([&] { return located.storage.getRoot().generic_string(); }));
    return 1;
}

// Returns the failure that every write of the app meets while the platform keeps the user data from it, or `nil` while the storage keeps what the app writes.
int StorageBinding::refusal(lua_State* L) {
    const haylen::storage::UserStorage& storage = getUserStorage(L);
    if (storage.isAvailable()) {
        lua_pushnil(L);
        return 1;
    }

    lua::CodedError::push(L, haylen::storage::UnavailableError::kCode, storage.getRefusal(), {});
    return 1;
}

// Opens the storage of the group at once, so a group that `storage.appGroups` leaves out or that the platform keeps from the app fails here.
int StorageBinding::shared(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::ignore = lua::Runtime::getEngine(L).getService<haylen::storage::StoragePlugin>().getSharedStorage(name);
    lua::Userdata::emplace<SharedStorage>(L, SharedStorage{.group = std::move(name)});
    return 1;
}

int StorageBinding::group(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<SharedStorage>(L, 1).group);
    return 1;
}

void StorageBinding::migrate(lua_State* L, const std::string& slot, int fromVersion) {
    const int target = getSaveSlots(L).getVersion();
    StorageFailures::run([&] { haylen::storage::SaveSlots::requireKnownVersion(slot, fromVersion, target); });
    lua_getfield(L, LUA_REGISTRYINDEX, kMigrations);
    const int migrations = lua_gettop(L);
    for (int current = fromVersion; current < target; ++current) {
        if (!lua_istable(L, migrations) || lua_rawgeti(L, migrations, current) != LUA_TFUNCTION) {
            throw std::runtime_error(std::format("The save slot \"{}\" has version {} and no migration reaches version {}.", slot, fromVersion, target));
        }

        lua_pushvalue(L, migrations - 1);
        lua_call(L, 1, 1);

        // A slot that reads as nothing looks like one that was never saved, which the app would write over.
        if (lua_isnil(L, -1) && !lua_isnil(L, migrations - 1)) {
            throw std::runtime_error(std::format("The migration from version {} returned nothing for the save slot \"{}\". Return the data of version {} from its function.", current, slot, current + 1));
        }

        lua_replace(L, migrations - 1);
    }

    lua_settop(L, migrations - 1);
}

void StorageBinding::addEvents(haylen::core::TypeRegistry& types) {
    types.add<SaveSlotWritten>();
}

void StorageBinding::publishWrite(lua_State* L, const haylen::storage::SaveSlots::Info& info) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    engine.getEvents().emit(SaveSlotWritten{.slot = info.slot, .version = info.version});
}

int StorageBinding::setSaveVersion(lua_State* L) {
    getSaveSlots(L).setVersion(lua::Stack::read<int>(L, 1));
    return 0;
}

int StorageBinding::saveVersion(lua_State* L) {
    lua_pushinteger(L, getSaveSlots(L).getVersion());
    return 1;
}

// Registers a migration with `addMigration(fromVersion, function(data) return data end)`, which turns the data of a version into the data of the next one when a slot of that version is read.
int StorageBinding::addMigration(lua_State* L) {
    const lua_Integer from = luaL_checkinteger(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    if (from < 1) {
        throw std::runtime_error("A save migration needs a version from 1 and a function.");
    }

    if (lua_getfield(L, LUA_REGISTRYINDEX, kMigrations) != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, kMigrations);
    }

    lua_pushvalue(L, 2);
    lua_rawseti(L, -2, from);
    return 0;
}

// Removes every migration with `clearMigrations()`, so a slot of an older version no longer reads until migrations come back.
int StorageBinding::clearMigrations(lua_State* L) {
    lua_pushnil(L);
    lua_setfield(L, LUA_REGISTRYINDEX, kMigrations);
    return 0;
}

int StorageBinding::exportSlot(lua_State* L) {
    const auto slot = lua::Stack::read<std::string_view>(L, 1);
    const std::optional<std::string> bytes = StorageFailures::run([&] { return getSaveSlots(L).exportSlot(slot); });
    StorageFailures::run([L] { getUserStorage(L).flush(); });
    if (!bytes) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushlstring(L, bytes->data(), bytes->size());
    return 1;
}

// Takes the bytes of `exportSlot` with `importSlot(slot, bytes[, {policy = 'refuse'}])` and returns what became of them, such as `conflict`.
int StorageBinding::importSlot(lua_State* L) {
    const haylen::storage::SaveSlots::ImportPolicy policy = readImportPolicy(L, 3, {kImportOptions});
    const auto slot = lua::Stack::read<std::string_view>(L, 1);
    const auto bytes = lua::Stack::read<std::string_view>(L, 2);
    const haylen::storage::SaveSlots::SyncState state = StorageFailures::run([&] { return getSaveSlots(L).importSlot(slot, bytes, policy); });
    getUserStorage(L).flush();
    lua::Stack::push(L, haylen::core::EnumNames<haylen::storage::SaveSlots::SyncState>::name(state));
    return 1;
}

haylen::core::Json StorageBinding::readSummary(lua_State* L, int index) {
    if (!lua_istable(L, index) || !lua::Options::unchecked(L, index).push("summary")) {
        return haylen::core::Json::object();
    }

    haylen::core::Json summary = lua::JsonConverter::read(L, -1);
    lua_pop(L, 1);
    return summary;
}

// Saves a slot with `writeSlot(slot, data, {summary})`, where the summary is a small table shown by load menus, and makes it durable at once.
int StorageBinding::writeSlot(lua_State* L) {
    static_cast<void>(lua::Options::find(L, 3, {kWriteOptions}));
    const haylen::core::Json summary = readSummary(L, 3);
    const auto slot = lua::Stack::read<std::string_view>(L, 1);
    const haylen::core::Json data = lua::JsonConverter::read(L, 2);
    const haylen::storage::SaveSlots::Info written = StorageFailures::run([&] { return getSaveSlots(L).write(slot, data, summary); });
    getUserStorage(L).flush();
    publishWrite(L, written);
    return 0;
}

int StorageBinding::readSlot(lua_State* L) {
    const std::string slot = lua::Stack::read<std::string>(L, 1);
    pushStored(L, slot, getSaveSlots(L).readStored(slot));
    return 1;
}

void StorageBinding::pushStored(lua_State* L, const std::string& slot, const std::optional<haylen::storage::SaveSlots::Stored>& stored) {
    if (!stored) {
        lua_pushnil(L);
        return;
    }

    lua::JsonConverter::push(L, stored->data);
    migrate(L, slot, stored->info.version);
}

int StorageBinding::slotInfo(lua_State* L) {
    const std::optional<haylen::storage::SaveSlots::Info> info = getSaveSlots(L).getInfo(lua::Stack::read<std::string_view>(L, 1));
    if (!info) {
        lua_pushnil(L);
        return 1;
    }

    pushInfo(L, *info);
    return 1;
}

int StorageBinding::slotExists(lua_State* L) {
    lua::Stack::push(L, getSaveSlots(L).exists(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int StorageBinding::removeSlot(lua_State* L) {
    const auto slot = lua::Stack::read<std::string_view>(L, 1);
    const bool removed = StorageFailures::run([&] { return getSaveSlots(L).remove(slot); });
    if (removed) {
        getUserStorage(L).flush();
    }

    lua::Stack::push(L, removed);
    return 1;
}

int StorageBinding::listSlots(lua_State* L) {
    pushInfoList(L, getSaveSlots(L).list());
    return 1;
}

void StorageBinding::pushInfoList(lua_State* L, const std::vector<haylen::storage::SaveSlots::Info>& infos) {
    lua_createtable(L, static_cast<int>(infos.size()), 0);
    for (std::size_t index = 0; index < infos.size(); ++index) {
        pushInfo(L, infos[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void StorageBinding::pushText(lua_State* L, const std::string& text) {
    lua_pushlstring(L, text.data(), text.size());
}

haylen::storage::UserStorage::Done<void> StorageBinding::answer(const lua::Promise& promise) {
    return [promise](haylen::core::Result<void> result) { promise.settle(std::move(result)); };
}

void StorageBinding::pushBoolean(lua_State* L, const bool& value) {
    lua_pushboolean(L, value ? 1 : 0);
}

void StorageBinding::pushFiles(lua_State* L, const std::vector<std::string>& files) {
    lua::Stack::push(L, files);
}

void StorageBinding::pushJson(lua_State* L, const haylen::core::Json& value) {
    lua::JsonConverter::push(L, value);
}

void StorageBinding::pushOptionalInfo(lua_State* L, const std::optional<haylen::storage::SaveSlots::Info>& info) {
    if (!info) {
        lua_pushnil(L);
        return;
    }

    pushInfo(L, *info);
}

void StorageBinding::pushWritten(lua_State* L, const haylen::storage::SaveSlots::Info& info) {
    publishWrite(L, info);
    lua_pushboolean(L, 1);
}

template <StorageBinding::Target Where> int StorageBinding::readTextAsync(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Promise::checkOptions(L, located.first + 1);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, located.first + 1, describe(Where, "storage.readTextAsync", "SharedStorage:readTextAsync"))) {
        std::ignore = located.storage.readTextAsync(lua::Stack::read<std::string>(L, located.first), answer<std::string>(L, promise, &pushText));
    }

    promise.push(L);
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::writeTextAsync(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Promise::checkOptions(L, located.first + 2);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, located.first + 2, describe(Where, "storage.writeTextAsync", "SharedStorage:writeTextAsync"))) {
        std::ignore = located.storage.writeTextAsync(lua::Stack::read<std::string>(L, located.first), lua::Stack::read<std::string>(L, located.first + 1), answer(promise));
    }

    promise.push(L);
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::readJsonAsync(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Promise::checkOptions(L, located.first + 1);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, located.first + 1, describe(Where, "storage.readJsonAsync", "SharedStorage:readJsonAsync"))) {
        std::ignore = located.storage.readJsonAsync(lua::Stack::read<std::string>(L, located.first), answer<haylen::core::Json>(L, promise, &pushJson));
    }

    promise.push(L);
    return 1;
}

// The value becomes JSON on the frame thread, which owns the Lua state, and its text reaches the disk on the I/O pool.
template <StorageBinding::Target Where> int StorageBinding::writeJsonAsync(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Promise::checkOptions(L, located.first + 2);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, located.first + 2, describe(Where, "storage.writeJsonAsync", "SharedStorage:writeJsonAsync"))) {
        std::ignore = located.storage.writeJsonAsync(lua::Stack::read<std::string>(L, located.first), lua::JsonConverter::read(L, located.first + 1), answer(promise));
    }

    promise.push(L);
    return 1;
}

template <StorageBinding::Target Where> int StorageBinding::removeAsync(lua_State* L) {
    const Located located = locate(L, Where);
    lua::Promise::checkOptions(L, located.first + 1);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, located.first + 1, describe(Where, "storage.removeAsync", "SharedStorage:removeAsync"))) {
        std::ignore = located.storage.removeAsync(lua::Stack::read<std::string>(L, located.first), answer<bool>(L, promise, &pushBoolean));
    }

    promise.push(L);
    return 1;
}

// Takes `listAsync([directory][, options])`, so a table in the place of the directory is the options.
template <StorageBinding::Target Where> int StorageBinding::listAsync(lua_State* L) {
    const Located located = locate(L, Where);
    const int options = lua_istable(L, located.first) ? located.first : located.first + 1;
    lua::Promise::checkOptions(L, options);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    std::string directory = options == located.first || lua_isnoneornil(L, located.first) ? std::string() : lua::Stack::read<std::string>(L, located.first);
    if (promise.begin(L, options, describe(Where, "storage.listAsync", "SharedStorage:listAsync"))) {
        std::ignore = located.storage.listAsync(std::move(directory), answer<std::vector<std::string>>(L, promise, &pushFiles));
    }

    promise.push(L);
    return 1;
}

int StorageBinding::writeSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 3, kWriteOptions);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    haylen::core::Json summary = readSummary(L, 3);
    if (promise.begin(L, 3, "storage.writeSlotAsync")) {
        std::ignore = getSaveSlots(L).writeAsync(lua::Stack::read<std::string>(L, 1), lua::JsonConverter::read(L, 2), std::move(summary), answer<haylen::storage::SaveSlots::Info>(L, promise, &pushWritten));
    }

    promise.push(L);
    return 1;
}

// The slot reads as it is stored on the I/O pool, and its Lua migrations run on the frame thread as it settles.
int StorageBinding::readSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    std::string slot = lua::Stack::read<std::string>(L, 1);
    const auto pushSlot = [slot](lua_State* state, const std::optional<haylen::storage::SaveSlots::Stored>& stored) { pushStored(state, slot, stored); };
    if (promise.begin(L, 2, "storage.readSlotAsync")) {
        // The version is checked here, since a failure inside the push of the value keeps its sentence and not its code.
        // clang-format off
        const auto checked = [&saves = getSaveSlots(L), slot, done = answer<std::optional<haylen::storage::SaveSlots::Stored>>(L, promise, pushSlot)](haylen::core::Result<std::optional<haylen::storage::SaveSlots::Stored>> result) {
            if (result.isOk() && result.getValue()) {
                const int version = result.getValue()->info.version;
                const auto known = haylen::core::Result<void>::attempt([&] { haylen::storage::SaveSlots::requireKnownVersion(slot, version, saves.getVersion()); });
                if (!known.isOk()) {
                    done(known.getFailure());
                    return;
                }
            }

            done(std::move(result));
        };
        // clang-format on
        std::ignore = getSaveSlots(L).readStoredAsync(slot, checked);
    }

    promise.push(L);
    return 1;
}

int StorageBinding::slotInfoAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 2, "storage.slotInfoAsync")) {
        std::ignore = getSaveSlots(L).getInfoAsync(lua::Stack::read<std::string>(L, 1), answer<std::optional<haylen::storage::SaveSlots::Info>>(L, promise, &pushOptionalInfo));
    }

    promise.push(L);
    return 1;
}

int StorageBinding::removeSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 2, "storage.removeSlotAsync")) {
        std::ignore = getSaveSlots(L).removeAsync(lua::Stack::read<std::string>(L, 1), answer<bool>(L, promise, &pushBoolean));
    }

    promise.push(L);
    return 1;
}

int StorageBinding::listSlotsAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 1);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 1, "storage.listSlotsAsync")) {
        std::ignore = getSaveSlots(L).listAsync(answer<std::vector<haylen::storage::SaveSlots::Info>>(L, promise, &pushInfoList));
    }

    promise.push(L);
    return 1;
}

void StorageBinding::pushSynced(lua_State* L, const haylen::storage::CloudSaves::Synced& synced) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, haylen::core::EnumNames<haylen::storage::SaveSlots::SyncState>::name(synced.state));
    lua_setfield(L, -2, "state");
    pushOptionalInfo(L, synced.device);
    lua_setfield(L, -2, "device");
    pushOptionalInfo(L, synced.cloud);
    lua_setfield(L, -2, "cloud");
}

// Uploads the slot of the device to the save backend that a plugin added with `pushSlotAsync(backend, slot[, {owner, cancel}])`, whose promise answers how the two copies stand.
int StorageBinding::pushSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 3, "storage.pushSlotAsync")) {
        getCloudSaves(L).push(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<std::string>(L, 2), answer<haylen::storage::CloudSaves::Synced>(L, promise, &pushSynced));
    }

    promise.push(L);
    return 1;
}

// Takes the slot of a save backend that goes on from the one of the device with `pullSlotAsync(backend, slot[, {owner, cancel}])`, whose promise answers how the two copies stand.
int StorageBinding::pullSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 3, "storage.pullSlotAsync")) {
        getCloudSaves(L).pull(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<std::string>(L, 2), answer<haylen::storage::CloudSaves::Synced>(L, promise, &pushSynced));
    }

    promise.push(L);
    return 1;
}

std::string StorageBinding::readCopyId(lua_State* L, int answer, const char* side) {
    const int top = lua_gettop(L);
    std::string id;
    if (lua_istable(L, answer) && lua_getfield(L, answer, side) == LUA_TTABLE) {
        if (lua_getfield(L, -1, "id") == LUA_TSTRING) {
            id = lua::Stack::read<std::string>(L, -1);
        }
    }

    lua_settop(L, top);
    if (id.empty()) {
        throw std::invalid_argument("The conflict to settle is the answer of \"storage.pushSlotAsync\" or \"storage.pullSlotAsync\" with the state \"conflict\", which holds the slot of the device in \"device\" and the one of the save backend in \"cloud\".");
    }

    return id;
}

haylen::storage::CloudSaves::Resolution StorageBinding::readResolution(lua_State* L, int answer, int choice) {
    using Choice = haylen::storage::CloudSaves::Choice;
    haylen::storage::CloudSaves::Resolution resolution{.device = readCopyId(L, answer, "device"), .cloud = readCopyId(L, answer, "cloud")};
    if (lua_istable(L, choice)) {
        const lua::Options fields(L, choice, {kMergeOptions});
        resolution.choice = Choice::Merge;
        lua_getfield(L, choice, "data");
        resolution.data = readStorable(L, -1);
        lua_getfield(L, choice, "summary");
        resolution.summary = lua_isnil(L, -1) ? haylen::core::Json::object() : readStorable(L, -1);
        lua_pop(L, 2);
        return resolution;
    }

    const std::optional<Choice> named = lua_type(L, choice) == LUA_TSTRING ? haylen::core::EnumNames<Choice>::fromName(lua::Stack::read<std::string_view>(L, choice)) : std::nullopt;
    if (!named || *named == Choice::Merge) {
        throw std::invalid_argument("The choice of a conflict must be \"keep\" for the slot of the device, \"replace\" for the one of the save backend, or a table with the merged \"data\" and its \"summary\".");
    }

    resolution.choice = *named;
    return resolution;
}

// Settles a conflict with `resolveSlotAsync(backend, slot, answer, choice[, {owner, cancel}])`, where the answer is the one that told the conflict and the choice is `keep`, `replace` or the table `{data, summary}` of a merge.
int StorageBinding::resolveSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 5);
    haylen::storage::CloudSaves::Resolution resolution = readResolution(L, 3, 4);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 5, "storage.resolveSlotAsync")) {
        getCloudSaves(L).resolve(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<std::string>(L, 2), std::move(resolution), answer<haylen::storage::CloudSaves::Synced>(L, promise, &pushSynced));
    }

    promise.push(L);
    return 1;
}

// Reads the data of a slot in a save backend with `readRemoteSlotAsync(backend, slot[, {owner, cancel}])`, which leaves the slot of the device as it is.
int StorageBinding::readRemoteSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 3, "storage.readRemoteSlotAsync")) {
        std::string slot = lua::Stack::read<std::string>(L, 2);
        // clang-format off
        const auto pushSlot = [slot](lua_State* state, const std::optional<haylen::storage::SaveSlots::Stored>& stored) { pushStored(state, slot, stored); };
        // clang-format on
        getCloudSaves(L).readRemote(lua::Stack::read<std::string_view>(L, 1), std::move(slot), answer<std::optional<haylen::storage::SaveSlots::Stored>>(L, promise, pushSlot));
    }

    promise.push(L);
    return 1;
}

// Lists the slots that a save backend holds with `listRemoteSlotsAsync(backend[, {owner, cancel}])`.
int StorageBinding::listRemoteSlotsAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 2, "storage.listRemoteSlotsAsync")) {
        getCloudSaves(L).listRemote(lua::Stack::read<std::string_view>(L, 1), answer<std::vector<haylen::storage::SaveSlots::Info>>(L, promise, &pushInfoList));
    }

    promise.push(L);
    return 1;
}

// Removes a slot from a save backend with `removeRemoteSlotAsync(backend, slot[, {owner, cancel}])` and keeps the slot of the device.
int StorageBinding::removeRemoteSlotAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (promise.begin(L, 3, "storage.removeRemoteSlotAsync")) {
        getCloudSaves(L).removeRemote(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<std::string>(L, 2), answer(promise));
    }

    promise.push(L);
    return 1;
}

// Keeps a value that only a launch after the system ended the app in the background, or a restart, reads, or nothing for `nil`. The value is the section `app` of the resume store, whichever plugin provides it.
int StorageBinding::setResumeState(lua_State* L) {
    luaL_checkany(L, 1);
    const std::string value = lua_isnil(L, 1) ? std::string() : readStorable(L, 1).dump();
    lua::Runtime::getEngine(L).getClient<haylen::storage::ResumeStoreClient>().keep(kResumeSection, value);
    return 0;
}

// Returns the value the run before kept and how many seconds ago the app went to the background with it, or nothing when that run ended normally or never reached the background.
int StorageBinding::resumeState(lua_State* L) {
    const auto store = lua::Runtime::getEngine(L).getClient<haylen::storage::ResumeStoreClient>();
    const haylen::storage::ResumeStoreClient::Restored restored = store.getRestored(kResumeSection);
    if (restored.value.empty()) {
        return 0;
    }

    lua::JsonConverter::push(L, haylen::storage::StoredJson::parse(restored.value, "The resume state that the resume store restored"));
    lua_pushnumber(L, restored.age);
    return 2;
}

void StorageBinding::installSharedStorage(lua_State* L) {
    constexpr Target target = Target::Group;
    lua::ClassBuilder<SharedStorage>(L).property("group", &lua::Binding::native<&StorageBinding::group>).function("readText", &lua::Binding::native<&readText<target>>).function("writeText", &lua::Binding::native<&writeText<target>>).function("readJson", &lua::Binding::native<&readJson<target>>).function("writeJson", &lua::Binding::native<&writeJson<target>>).function("exists", &lua::Binding::native<&exists<target>>).function("remove", &lua::Binding::native<&remove<target>>).function("list", &lua::Binding::native<&list<target>>).function("flush", &lua::Binding::native<&flush<target>>).function("root", &lua::Binding::native<&root<target>>).function("readTextAsync", &lua::Binding::native<&readTextAsync<target>>).function("writeTextAsync", &lua::Binding::native<&writeTextAsync<target>>).function("readJsonAsync", &lua::Binding::native<&readJsonAsync<target>>).function("writeJsonAsync", &lua::Binding::native<&writeJsonAsync<target>>).function("removeAsync", &lua::Binding::native<&removeAsync<target>>).function("listAsync", &lua::Binding::native<&listAsync<target>>).install();
}

int StorageBinding::open(lua_State* L) {
    constexpr Target target = Target::App;
    installSharedStorage(L);
    const auto functions = std::to_array<luaL_Reg>({
        {"readText", &lua::Binding::native<&readText<target>>}, {"writeText", &lua::Binding::native<&writeText<target>>}, {"readJson", &lua::Binding::native<&readJson<target>>}, {"writeJson", &lua::Binding::native<&writeJson<target>>}, {"exists", &lua::Binding::native<&exists<target>>}, {"remove", &lua::Binding::native<&remove<target>>}, {"list", &lua::Binding::native<&list<target>>}, {"flush", &lua::Binding::native<&flush<target>>}, {"root", &lua::Binding::native<&root<target>>}, {"refusal", &lua::Binding::native<&refusal>}, {"shared", &lua::Binding::native<&shared>}, {"setSaveVersion", &lua::Binding::native<&setSaveVersion>}, {"saveVersion", &lua::Binding::native<&saveVersion>}, {"addMigration", &lua::Binding::native<&addMigration>}, {"clearMigrations", &lua::Binding::native<&clearMigrations>}, {"exportSlot", &lua::Binding::native<&exportSlot>}, {"importSlot", &lua::Binding::native<&importSlot>}, {"writeSlot", &lua::Binding::native<&writeSlot>}, {"readSlot", &lua::Binding::native<&readSlot>}, {"slotInfo", &lua::Binding::native<&slotInfo>}, {"slotExists", &lua::Binding::native<&slotExists>}, {"removeSlot", &lua::Binding::native<&removeSlot>}, {"listSlots", &lua::Binding::native<&listSlots>}, {"readTextAsync", &lua::Binding::native<&readTextAsync<target>>}, {"writeTextAsync", &lua::Binding::native<&writeTextAsync<target>>}, {"readJsonAsync", &lua::Binding::native<&readJsonAsync<target>>}, {"writeJsonAsync", &lua::Binding::native<&writeJsonAsync<target>>}, {"removeAsync", &lua::Binding::native<&removeAsync<target>>}, {"listAsync", &lua::Binding::native<&listAsync<target>>}, {"writeSlotAsync", &lua::Binding::native<&writeSlotAsync>}, {"readSlotAsync", &lua::Binding::native<&readSlotAsync>}, {"slotInfoAsync", &lua::Binding::native<&slotInfoAsync>}, {"removeSlotAsync", &lua::Binding::native<&removeSlotAsync>}, {"listSlotsAsync", &lua::Binding::native<&listSlotsAsync>}, {"pushSlotAsync", &lua::Binding::native<&pushSlotAsync>}, {"pullSlotAsync", &lua::Binding::native<&pullSlotAsync>}, {"resolveSlotAsync", &lua::Binding::native<&resolveSlotAsync>}, {"readRemoteSlotAsync", &lua::Binding::native<&readRemoteSlotAsync>}, {"listRemoteSlotsAsync", &lua::Binding::native<&listRemoteSlotsAsync>}, {"removeRemoteSlotAsync", &lua::Binding::native<&removeRemoteSlotAsync>}, {"setResumeState", &lua::Binding::native<&setResumeState>}, {"resumeState", &lua::Binding::native<&resumeState>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void StorageBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.storage", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::storage
