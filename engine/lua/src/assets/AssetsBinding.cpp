#include "assets/AssetsBinding.hpp"

#include <array>
#include <lua.hpp>
#include <optional>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/Asset.hpp"
#include "assets/ScriptedAsset.hpp"
#include "assets/ScriptedSource.hpp"
#include "assets/ScriptedType.hpp"
#include "haylen/assets/GroupManifest.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "haylen/text/Font.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::assets {

haylen::assets::Manager& AssetsBinding::getAssets(lua_State* L) {
    return lua::Runtime::getEngine(L).getAssets();
}

lua::modules::AssetsModule& AssetsBinding::getForms(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<lua::modules::AssetsModule>();
}

haylen::core::Json AssetsBinding::readOptions(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return haylen::core::Json::object();
    }

    luaL_checktype(L, index, LUA_TTABLE);
    return lua::JsonConverter::read(L, index);
}

// Copies the table without the options of the load, so the type reads only its own.
haylen::core::Json AssetsBinding::readTypeOptions(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    lua_newtable(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        const bool own = lua_type(L, -2) == LUA_TSTRING && std::ranges::find(lua::Promise::kTieOptions, lua::Stack::read<std::string_view>(L, -2)) != lua::Promise::kTieOptions.end();
        if (own) {
            lua_pop(L, 1);
            continue;
        }

        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_rawset(L, -4);
    }

    haylen::core::Json options = lua::JsonConverter::read(L, -1);
    lua_pop(L, 1);
    return options;
}

std::string AssetsBinding::readType(lua_State* L, int typeIndex, std::string_view path) {
    return lua_isnoneornil(L, typeIndex) ? getAssets(L).getTypeForPath(path) : lua::Stack::read<std::string>(L, typeIndex);
}

int AssetsBinding::texture(lua_State* L) {
    lua::Stack::push(L, getAssets(L).load<haylen::graphics::Texture>("texture", lua::Stack::read<std::string_view>(L, 1), readOptions(L, 2)));
    return 1;
}

// Loads a TrueType or OpenType font, or a BMFont from a `.fnt` file, by the extension of the path.
int AssetsBinding::font(lua_State* L) {
    const std::string_view path = lua::Stack::read<std::string_view>(L, 1);
    const std::string type = getAssets(L).getTypeForPath(path);
    luaL_argcheck(L, type == "font" || type == "bitmapFont", 1, "expected a .ttf, .otf, .ttc or .fnt file");
    lua::Stack::push(L, getAssets(L).load<std::shared_ptr<haylen::text::Font>>(type, path, readOptions(L, 2)));
    return 1;
}

int AssetsBinding::shader(lua_State* L) {
    lua::Stack::push(L, getAssets(L).load<haylen::graphics::Shader>("shader", lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::vectorImage(lua_State* L) {
    lua::Stack::push(L, getAssets(L).load<haylen::graphics::VectorImage>("vectorImage", lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::json(lua_State* L) {
    lua::JsonConverter::push(L, *getAssets(L).load<std::shared_ptr<const haylen::core::Json>>("json", lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::text(lua_State* L) {
    lua::Stack::push(L, getAssets(L).text(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

std::optional<std::pair<std::uint64_t, std::size_t>> AssetsBinding::readRange(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return std::nullopt;
    }

    const lua::Options fields = lua::Options::unchecked(L, index);
    std::optional<std::uint64_t> offset;
    std::optional<std::size_t> size;
    fields.read("offset", offset);
    fields.read("size", size);
    if (!offset && !size) {
        return std::nullopt;
    }

    return std::pair(offset.value_or(0), size.value_or(std::numeric_limits<std::size_t>::max()));
}

int AssetsBinding::bytes(lua_State* L) {
    const std::string_view path = lua::Stack::read<std::string_view>(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kRangeOptions});
    }

    const std::optional<std::pair<std::uint64_t, std::size_t>> range = readRange(L, 2);
    const std::vector<std::uint8_t> data = range ? getAssets(L).bytes(path, range->first, range->second) : getAssets(L).bytes(path);
    lua_pushlstring(L, reinterpret_cast<const char*>(data.data()), data.size());
    return 1;
}

// Reads a file, or a range of it, off the frame thread and returns a promise of its bytes as a string, which rejects with the reason of a file that is missing or does not come down. A read that the owner or the cancellation gives up still runs to its end on the I/O pool, and its bytes never reach the app.
int AssetsBinding::bytesAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::string path = lua::Stack::read<std::string>(L, 1);
    lua::Promise::checkOptions(L, 2, kRangeOptions);
    const std::optional<std::pair<std::uint64_t, std::size_t>> range = readRange(L, 2);

    const lua::Promise promise(engine);
    // clang-format off
    auto settle = [promise](haylen::core::Result<std::vector<std::uint8_t>, haylen::assets::LoadError> bytes) {
        promise.settle(std::move(bytes), &pushBytes);
    };
    // clang-format on
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    if (range) {
        engine.getAssets().bytesAsync(path, range->first, range->second, std::move(settle), cancellation->getLifetime());
    } else {
        engine.getAssets().bytesAsync(path, std::move(settle), cancellation->getLifetime());
    }

    promise.tie(L, 2, "assets.bytesAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

void AssetsBinding::pushBytes(lua_State* L, const std::vector<std::uint8_t>& data) {
    lua_pushlstring(L, reinterpret_cast<const char*>(data.data()), data.size());
}

int AssetsBinding::fileSize(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getFileSize(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::exists(lua_State* L) {
    lua::Stack::push(L, getAssets(L).exists(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// Returns the asset path that a path or a reference `id:<id>` names with `locate(path)`.
int AssetsBinding::locate(lua_State* L) {
    lua::Stack::push(L, getAssets(L).locate(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// Returns the id of the asset at a path with `findId(path)`, or nil for an asset without one.
int AssetsBinding::findId(lua_State* L) {
    const haylen::assets::AssetIds& ids = getAssets(L).getIds();
    const std::optional<std::string_view> id = ids.findId(getAssets(L).locate(lua::Stack::read<std::string_view>(L, 1)));
    if (!id) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *id);
    return 1;
}

// Returns the path of the asset that has an id with `findPath(id)`, or nil for an id that no asset has.
int AssetsBinding::findPath(lua_State* L) {
    const std::optional<std::string_view> path = getAssets(L).getIds().findPath(lua::Stack::read<std::string_view>(L, 1));
    if (!path) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *path);
    return 1;
}

int AssetsBinding::typeForPath(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getTypeForPath(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::hasType(lua_State* L) {
    lua::Stack::push(L, getAssets(L).hasType(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::list(lua_State* L) {
    lua::Stack::push(L, getAssets(L).list(lua_isnoneornil(L, 1) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::load(lua_State* L) {
    const std::string path = lua::Stack::read<std::string>(L, 1);
    const std::string type = readType(L, 2, path);
    getForms(L).load(L, type, {.path = path}, readOptions(L, 3));
    return 1;
}

// Returns a promise that resolves with the asset, for use with `:await()` inside `async.run` or `async.spawn`. The `owner` and the `cancel` of the options cancel the load when they end first, and without an owner the load takes the default owner, which in development is the module that loads at its top level.
int AssetsBinding::loadAsync(lua_State* L) {
    const std::string path = lua::Stack::read<std::string>(L, 1);
    const std::string type = readType(L, 2, path);
    haylen::core::Json options = haylen::core::Json::object();
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        options = readTypeOptions(L, 3);
    }

    getForms(L).loadAsync(L, type, {.path = path}, options, 3, "assets.loadAsync");
    return 1;
}

// Makes an asset from bytes that the app holds, such as a download or a file that the person picked, by the extension of the name unless the type is given.
int AssetsBinding::decode(lua_State* L) {
    lua::modules::AssetsModule::Source source = readSource(L);
    const std::string type = readType(L, 3, source.path);
    getForms(L).load(L, type, std::move(source), readOptions(L, 4));
    return 1;
}

// Returns a promise that resolves with the asset that the bytes make, which the `owner` and the `cancel` of the options give up as they do for `loadAsync`.
int AssetsBinding::decodeAsync(lua_State* L) {
    lua::modules::AssetsModule::Source source = readSource(L);
    const std::string type = readType(L, 3, source.path);
    haylen::core::Json options = haylen::core::Json::object();
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        options = readTypeOptions(L, 4);
    }

    getForms(L).loadAsync(L, type, std::move(source), options, 4, "assets.decodeAsync");
    return 1;
}

lua::modules::AssetsModule::Source AssetsBinding::readSource(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 2);
    return {.path = name, .bytes = std::vector<std::uint8_t>(bytes.begin(), bytes.end())};
}

int AssetsBinding::defineGroups(lua_State* L) {
    haylen::assets::Manager& manager = getAssets(L);
    if (lua_type(L, 1) == LUA_TSTRING) {
        const std::string path = lua::Stack::read<std::string>(L, 1);
        const std::shared_ptr<const haylen::core::Json> manifest = manager.load<std::shared_ptr<const haylen::core::Json>>("json", path);
        manager.defineGroups(haylen::core::JsonReader(*manifest, path));
        return 0;
    }

    const haylen::core::Json manifest = lua::JsonConverter::read(L, 1);
    manager.defineGroups(haylen::core::JsonReader::fromTable(manifest, "assets.defineGroups"));
    return 0;
}

int AssetsBinding::defineGroup(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const haylen::core::Json entries = lua::JsonConverter::read(L, 2);
    getAssets(L).defineGroup(name, haylen::assets::GroupManifest::readEntries(haylen::core::JsonReader::fromTable(entries, "assets.defineGroup")));
    return 0;
}

// Starts loading a group and returns a promise that resolves with the list of failures. The optional function receives progress from 0 to 1 while its owner lives, and without an `owner` it takes the default owner, which in development is the module that preloads at its top level. The owner and the cancellation give the call up with its progress, while the group goes on loading for the other preloads that wait for it.
void AssetsBinding::pushFailures(lua_State* L, const std::vector<haylen::assets::Manager::GroupFailure>& failures) {
    lua_createtable(L, static_cast<int>(failures.size()), 0);
    lua_Integer place = 0;
    for (const haylen::assets::Manager::GroupFailure& failure : failures) {
        const haylen::core::Failure reason = failure.error.getFailure();
        lua::CodedError::push(L, reason.code, reason.message, reason.data);
        if (!failure.path.empty()) {
            lua::Stack::push(L, failure.path);
            lua_setfield(L, -2, "path");
            lua::Stack::push(L, failure.type);
            lua_setfield(L, -2, "type");
        }

        lua_rawseti(L, -2, ++place);
    }
}

int AssetsBinding::preload(lua_State* L) {
    lua_settop(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::string name = lua::Stack::read<std::string>(L, 1);
    lua::Promise::checkOptions(L, 2, kPreloadOptions);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {lua::Promise::kTieOptions, kPreloadOptions});
    haylen::assets::Manager::GroupProgress onProgress;
    if (const std::shared_ptr<lua::Owners::Function> function = lua::Owners::readCallback(L, fields, "onProgress")) {
        lua_State* main = lua::Runtime::getMainThread(L);
        // clang-format off
        onProgress = [function, main](float fraction) {
            lua::Runtime::runReporting(main, [&] {
                if (function->push(main)) {
                    lua_pushnumber(main, fraction);
                    lua::Runtime::protectedCall(main, 1, 0);
                }
            });
        };
        // clang-format on
    }

    const lua::Promise promise(engine);
    const auto given = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getAssets().preload(name, std::move(onProgress), [promise](const std::vector<haylen::assets::Manager::GroupFailure>& failures) {
        promise.resolveWith([failures](lua_State* state) { pushFailures(state, failures); });
    }, given->getLifetime());
    // clang-format on
    promise.tie(L, 2, "assets.preloadAsync", [given] { given->end(); });
    promise.push(L);
    return 1;
}

int AssetsBinding::unloadGroup(lua_State* L) {
    getAssets(L).unloadGroup(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int AssetsBinding::groupProgress(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getGroupProgress(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::groupLoaded(lua_State* L) {
    lua::Stack::push(L, getAssets(L).isGroupLoaded(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int AssetsBinding::groups(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getGroups());
    return 1;
}

// Returns the paths of the assets of a group with `groupPaths(name)`, with its folders expanded, so an app shows or checks what a group holds.
int AssetsBinding::groupPaths(lua_State* L) {
    const std::vector<std::string> paths = getAssets(L).getGroupPaths(lua::Stack::read<std::string_view>(L, 1));
    lua::Stack::push(L, paths);
    return 1;
}

int AssetsBinding::cachedCount(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getCachedCount());
    return 1;
}

// Answers with `loaded(path, type, options)` whether something keeps the asset loaded that `load` hands out for the same arguments, so that load answers at once without reading its file.
int AssetsBinding::loaded(lua_State* L) {
    const std::string path = lua::Stack::read<std::string>(L, 1);
    const std::string type = readType(L, 2, path);
    lua::Stack::push(L, getAssets(L).isLoaded(type, path, readOptions(L, 3)));
    return 1;
}

int AssetsBinding::pendingCount(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getPendingCount());
    return 1;
}

// Mounts a folder or a zip file of the disk over the package of the app with `addPackage(path, {owner})`, until the owner ends or the connection is disconnected.
int AssetsBinding::addPackage(lua_State* L) {
    const auto path = lua::Stack::read<std::string>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);

    // The mount ends with an owner of the kernel, which the owner of scripts ends, and the connection that the script receives ends it as well.
    HaylenOwner owner = 0;
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, listener.owner, owner);
    try {
        lua::Runtime::getEngine(L).findClient<haylen::io::MountsClient>().addPath(path, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Owners::pushConnection(L, 0, std::move(connection));
    lua::Owners::hold(L, listener.owner);
    return 1;
}

// Adds a source of assets made of the functions `isLocal` and `acquire` of the table, which answers until its owner ends or its connection is disconnected.
int AssetsBinding::addSource(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kSourceFields});
    const int owner = pushOwner(L, 2);
    haylen::core::Connection connection = getAssets(L).addSource(std::make_shared<ScriptedSource>(L, 1, owner));
    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

// Makes the files of more extensions load as a type with `addExtensions(type, extensions, {owner})`, until the owner ends or the connection is disconnected.
int AssetsBinding::addExtensions(lua_State* L) {
    const auto type = lua::Stack::read<std::string>(L, 1);
    auto extensions = lua::Stack::read<std::vector<std::string>>(L, 2);
    const int owner = pushOwner(L, 3);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    haylen::core::Connection connection = getAssets(L).addExtensions(type, std::move(extensions), lifetime);
    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

// Adds an asset type of the scripts with `addType(type, {owner})`, until the owner ends or the connection is disconnected.
int AssetsBinding::addType(lua_State* L) {
    return addScriptedType(L, false);
}

// Puts an asset type of the scripts in the place of the type of its name with `replaceType(type, {owner})`, until the owner ends or the connection is disconnected, when the type it replaced loads again.
int AssetsBinding::replaceType(lua_State* L) {
    return addScriptedType(L, true);
}

int AssetsBinding::addScriptedType(lua_State* L, bool replacing) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {ScriptedType::kFields});
    const int owner = pushOwner(L, 2);
    lua::modules::AssetsModule& forms = getForms(L);
    const auto type = std::make_shared<ScriptedType>(L, 1, owner, forms.getLifetime());
    forms.addScriptedForm(type->getName());

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    haylen::assets::Manager& manager = getAssets(L);
    haylen::core::Connection connection = replacing ? manager.replaceType(type->describe(), lifetime) : manager.addType(type->describe(), lifetime);
    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int AssetsBinding::assetValue(lua_State* L) {
    lua::Userdata::check<Asset>(L, 1).pushValue(L);
    return 1;
}

int AssetsBinding::assetType(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Asset>(L, 1).getType());
    return 1;
}

int AssetsBinding::assetPath(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Asset>(L, 1).getPath());
    return 1;
}

int AssetsBinding::assetEqual(lua_State* L) {
    const Asset* first = lua::Userdata::test<Asset>(L, 1);
    const Asset* second = lua::Userdata::test<Asset>(L, 2);
    lua_pushboolean(L, first != nullptr && second != nullptr && first->getIdentity() == second->getIdentity() ? 1 : 0);
    return 1;
}

int AssetsBinding::normalizeOptions(lua_State* L) {
    const auto type = lua::Stack::read<std::string>(L, 1);
    lua::JsonConverter::push(L, getAssets(L).normalizeOptions(type, readOptions(L, 2)));
    return 1;
}

// Reloads the live assets of a changed file with `reload(path)` and returns how many changed in place and how many of types that cannot went stale.
int AssetsBinding::reload(lua_State* L) {
    const haylen::assets::Manager::Reload reloaded = getAssets(L).reload(lua::Stack::read<std::string_view>(L, 1));
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, reloaded.inPlace);
    lua_setfield(L, -2, "inPlace");
    lua::Stack::push(L, reloaded.stale);
    lua_setfield(L, -2, "stale");
    return 1;
}

// Lists what a loaded asset used with `dependencies(path, type, options)`, one table of its `path` and its `type` for each use, whose type is nil for a file that its decoder read beside its own, or returns nil for an asset that nothing holds loaded.
int AssetsBinding::dependencies(lua_State* L) {
    const std::string path = lua::Stack::read<std::string>(L, 1);
    const std::string type = readType(L, 2, path);
    const std::optional<std::vector<haylen::assets::Manager::Use>> uses = getAssets(L).getDependencies(type, path, readOptions(L, 3));
    if (!uses) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, static_cast<int>(uses->size()), 0);
    lua_Integer index = 0;
    for (const haylen::assets::Manager::Use& use : *uses) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, use.path);
        lua_setfield(L, -2, "path");
        if (!use.type.empty()) {
            lua::Stack::push(L, use.type);
            lua_setfield(L, -2, "type");
        }

        lua_rawseti(L, -2, ++index);
    }

    return 1;
}

// Brings the files of the list that are not on the device with `acquireAsync(paths, {owner, cancel})`, and returns a promise that resolves with `true` once every file is on the device and rejects with the code `download` and the reason of a file that did not come down.
int AssetsBinding::acquireAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto paths = lua::Stack::read<std::vector<std::string>>(L, 1);
    lua::Promise::checkOptions(L, 2);

    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    promise.tie(L, 2, "assets.acquireAsync", [cancellation] { cancellation->end(); });
    engine.getAssets().acquireAsync(std::move(paths), [promise](const haylen::core::Result<void, haylen::assets::LoadError>& brought) { promise.settle(brought); }, cancellation->getLifetime());
    promise.push(L);
    return 1;
}

int AssetsBinding::requireLocal(lua_State* L) {
    getAssets(L).requireLocal(getAssets(L).locate(lua::Stack::read<std::string_view>(L, 1)));
    return 0;
}

int AssetsBinding::pushOwner(lua_State* L, int index) {
    return lua::Owners::pushOwner(L, lua::Options::find(L, index, {kOwnerOptions}));
}

int AssetsBinding::releaseUnused(lua_State* L) {
    lua::Stack::push(L, getAssets(L).releaseUnused());
    return 1;
}

int AssetsBinding::setUploadBudget(lua_State* L) {
    getAssets(L).setUploadBudget(lua::Stack::read<double>(L, 1));
    return 0;
}

int AssetsBinding::uploadBudget(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getUploadBudget());
    return 1;
}

int AssetsBinding::uploadCount(lua_State* L) {
    lua::Stack::push(L, getAssets(L).getUploadCount());
    return 1;
}

int AssetsBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"texture", &lua::Binding::native<&texture>}, {"font", &lua::Binding::native<&font>}, {"shader", &lua::Binding::native<&shader>}, {"vectorImage", &lua::Binding::native<&vectorImage>}, {"json", &lua::Binding::native<&json>}, {"text", &lua::Binding::native<&text>}, {"bytes", &lua::Binding::native<&bytes>}, {"bytesAsync", &lua::Binding::native<&bytesAsync>}, {"fileSize", &lua::Binding::native<&fileSize>}, {"exists", &lua::Binding::native<&exists>}, {"locate", &lua::Binding::native<&locate>}, {"findId", &lua::Binding::native<&findId>}, {"findPath", &lua::Binding::native<&findPath>}, {"list", &lua::Binding::native<&list>}, {"typeForPath", &lua::Binding::native<&typeForPath>}, {"hasType", &lua::Binding::native<&hasType>}, {"load", &lua::Binding::native<&load>}, {"loadAsync", &lua::Binding::native<&loadAsync>}, {"decode", &lua::Binding::native<&decode>}, {"decodeAsync", &lua::Binding::native<&decodeAsync>}, {"defineGroups", &lua::Binding::native<&defineGroups>}, {"defineGroup", &lua::Binding::native<&defineGroup>}, {"preloadAsync", &lua::Binding::native<&preload>}, {"unloadGroup", &lua::Binding::native<&unloadGroup>}, {"groupProgress", &lua::Binding::native<&groupProgress>}, {"groupLoaded", &lua::Binding::native<&groupLoaded>}, {"groups", &lua::Binding::native<&groups>}, {"groupPaths", &lua::Binding::native<&groupPaths>}, {"cachedCount", &lua::Binding::native<&cachedCount>}, {"loaded", &lua::Binding::native<&loaded>}, {"pendingCount", &lua::Binding::native<&pendingCount>}, {"addPackage", &lua::Binding::native<&addPackage>}, {"addSource", &lua::Binding::native<&addSource>}, {"addExtensions", &lua::Binding::native<&addExtensions>}, {"addType", &lua::Binding::native<&addType>}, {"replaceType", &lua::Binding::native<&replaceType>}, {"normalizeOptions", &lua::Binding::native<&normalizeOptions>}, {"reload", &lua::Binding::native<&reload>}, {"dependencies", &lua::Binding::native<&dependencies>}, {"acquireAsync", &lua::Binding::native<&acquireAsync>}, {"requireLocal", &lua::Binding::native<&requireLocal>}, {"releaseUnused", &lua::Binding::native<&releaseUnused>}, {"setUploadBudget", &lua::Binding::native<&setUploadBudget>}, {"uploadBudget", &lua::Binding::native<&uploadBudget>}, {"uploadCount", &lua::Binding::native<&uploadCount>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void AssetsBinding::install(lua_State* L) {
    lua::ClassBuilder<Asset>(L).property("value", &lua::Binding::native<&assetValue>).property("type", &lua::Binding::native<&assetType>).property("path", &lua::Binding::native<&assetPath>).meta("__eq", &lua::Binding::native<&assetEqual>).install();
    lua::Binding::preload(L, "haylen.assets", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::assets
