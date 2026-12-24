#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::assets {

class AssetsTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> getAssetFiles() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(8, 4, 0xFFFFFFFFU);
        const std::span<const std::uint8_t> font = haylen::core::EmbeddedFiles::getDefaultFont();
        return {
            {"content/images/hero.png", std::string(image.begin(), image.end())}, {"content/images/tree.png", std::string(image.begin(), image.end())}, {"content/fonts/ui.ttf", std::string(font.begin(), font.end())}, {"content/data/level.json", R"({"trees": [1, 2, 3]})"}, {"content/data/notes.txt", "notes"}, {"content/preload.json", R"({"groups": {"world": ["images/"], "broken": ["images/missing.png"]}})"}, {"content/levels/one.level", "3 trees"}, {"plugins/ocean-kit/plugin.json", "{}"}, {"plugins/ocean-kit/content/tides.json", R"({"tides": [2, 4]})"}, {"haylen-asset-ids.json", R"({"ids": {"hero": "images/hero.png", "ocean.tides": "@ocean-kit/tides.json"}})"},
        };
    }

    void SetUp() override {
        fixture.runLua("assets = require('haylen.assets') async = require('async')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Waits until the Lua expression becomes true while frames keep the asynchronous work moving.
    bool waitFor(const std::string& expression) {
        return fixture.frameUntil([&] { return lua("return " + expression) == "true"; });
    }

    test::LuaFixture fixture{getAssetFiles()};
};

TEST_F(AssetsTest, LoadsAssetsSynchronously) {
    EXPECT_EQ(lua("return assets.texture('images/hero.png', {filter = 'linear'}).width"), "8");
    EXPECT_EQ(lua("return assets.font('fonts/ui.ttf', {bakeSize = 32}):lineHeight(16) > 0"), "true");
    EXPECT_EQ(lua("return #assets.json('data/level.json').trees"), "3");
    EXPECT_EQ(lua("return assets.text('data/notes.txt')"), "notes");
    EXPECT_EQ(lua("return assets.exists('data/notes.txt') and not assets.exists('data/missing.txt')"), "true");
    EXPECT_EQ(lua("return table.concat(assets.list('images'), ',')"), "images/hero.png,images/tree.png");
    EXPECT_EQ(lua("return #assets.list()"), "7");
    EXPECT_EQ(lua("return assets.load('images/hero.png').height .. ' ' .. #assets.load('data/level.json', 'json').trees"), "4 3");
    EXPECT_NE(lua("return assets.load('data/notes.txt')").find("No asset type handles the file \"data/notes.txt\"."), std::string::npos);
    EXPECT_NE(lua("return assets.texture('images/missing.png')").find("The package file \"test/content/images/missing.png\" was not found."), std::string::npos);
    EXPECT_EQ(lua("return type(assets.releaseUnused())"), "number");
}

TEST_F(AssetsTest, ReachesTheContentOfAPluginThroughItsPrefix) {
    EXPECT_EQ(lua("return #assets.json('@ocean-kit/tides.json').tides"), "2");
    EXPECT_EQ(lua("return table.concat(assets.list('@ocean-kit'), ',')"), "@ocean-kit/tides.json");
    EXPECT_EQ(lua("return assets.exists('@ocean-kit/tides.json') and not assets.exists('@ocean-kit/waves.json')"), "true");
    EXPECT_NE(lua("return select(2, pcall(assets.json, '@sky-kit/clouds.json'))").find("The asset \"@sky-kit/clouds.json\" is in the content of the plugin \"sky-kit\", which the app does not list."), std::string::npos);
}

TEST_F(AssetsTest, LoadsAssetsByTheirIds) {
    EXPECT_EQ(lua("return assets.texture('id:hero').width"), "8");
    EXPECT_EQ(lua("return #assets.json('id:ocean.tides').tides"), "2");
    EXPECT_EQ(lua("return assets.locate('id:hero') .. ',' .. assets.locate('images/tree.png')"), "images/hero.png,images/tree.png");
    EXPECT_EQ(lua("return assets.findId('images/hero.png') .. ',' .. assets.findId('id:ocean.tides') .. ',' .. tostring(assets.findId('images/tree.png'))"), "hero,ocean.tides,nil");
    EXPECT_EQ(lua("return assets.findPath('ocean.tides') .. ',' .. tostring(assets.findPath('ship'))"), "@ocean-kit/tides.json,nil");
    EXPECT_EQ(lua("return assets.exists('id:hero') and not assets.exists('id:ship')"), "true");
    EXPECT_NE(lua("return select(2, pcall(assets.text, 'id:ship'))").find("No asset of the app has the id \"ship\"."), std::string::npos);
}

TEST_F(AssetsTest, MountsAFolderOfTheDiskUntilItsOwnerOrItsConnectionEnds) {
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        storage.writeText('mods/castle/content/data/notes.txt', 'castle')
        storage.writeText('mods/island/content/data/notes.txt', 'island')
        root = storage.root()
        castle = {}
        assets.addPackage(root .. '/mods/castle', {owner = castle})
        island = assets.addPackage(root .. '/mods/island')
    )");
    // clang-format on
    EXPECT_EQ(lua("return assets.text('data/notes.txt')"), "island");
    EXPECT_EQ(lua("island:disconnect() return assets.text('data/notes.txt')"), "castle");
    lua("castle = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(lua("return assets.text('data/notes.txt')"), "notes");
    EXPECT_NE(lua("assets.addPackage('mods/castle')").find("is not absolute"), std::string::npos);
    EXPECT_NE(lua("assets.addPackage(root .. '/mods/harbor')").find("No package is at"), std::string::npos);
}

// A source of Lua answers on every load whether a file is on the device and brings the others through its done function, while a failure fails the load, and every file is on the device once its connection ends.
TEST_F(AssetsTest, BringsAssetsThroughASourceOfLua) {
    // clang-format off
    lua(R"(
        owner = {}
        brought, asked, shares, requests = {}, {}, {}, {}
        source = assets.addSource({
            isLocal = function(path) return path ~= 'images/tree.png' or brought[path] == true end,
            acquire = function(paths, progress, done)
                asked[#asked + 1] = table.concat(paths, ',')
                progress(0.5)
                requests[#requests + 1] = function(reason) if not reason then brought[paths[1]] = true end done(reason) end
            end,
        }, {owner = owner})
    )");
    // clang-format on
    EXPECT_NE(lua("assets.load('images/tree.png')").find("The asset \"images/tree.png\" is not on the device yet"), std::string::npos);
    EXPECT_NE(lua("assets.requireLocal('./images/tree.png')").find("The asset \"images/tree.png\" is not on the device yet"), std::string::npos);

    lua("async.spawn(function() local tree = assets.loadAsync('images/tree.png'):await() width = tree.width end)");
    ASSERT_TRUE(waitFor("#requests == 1"));
    EXPECT_EQ(lua("return asked[1]"), "images/tree.png");
    lua("requests[1]()");
    ASSERT_TRUE(waitFor("width ~= nil"));
    EXPECT_EQ(lua("return width .. ' ' .. assets.texture('images/tree.png').height"), "8 4");
    EXPECT_NE(lua("requests[1]()").find("The function \"done\" of an asset source answers its request once."), std::string::npos);

    lua("width = nil collectgarbage() collectgarbage() assets.releaseUnused() brought = {} async.spawn(function() local _, failure = assets.loadAsync('images/tree.png'):await() refused = failure end)");
    ASSERT_TRUE(waitFor("#requests == 2"));
    lua("requests[2]('The server is down.')");
    ASSERT_TRUE(waitFor("refused ~= nil"));
    EXPECT_NE(lua("return tostring(refused)").find("The server is down."), std::string::npos);

    lua("async.spawn(function() local _, message, failure = assets.acquireAsync({'images/tree.png', 'images/hero.png'}):await() acquired = failure.code .. ' ' .. message end)");
    ASSERT_TRUE(waitFor("#requests == 3"));
    EXPECT_EQ(lua("return asked[3]"), "images/tree.png");
    lua("requests[3]('The network is off.')");
    ASSERT_TRUE(waitFor("acquired ~= nil"));
    EXPECT_NE(lua("return acquired").find("download The network is off."), std::string::npos);
    lua("async.spawn(function() local value, message = assets.acquireAsync({'images/tree.png'}):await() acquired = tostring(value) .. ' ' .. tostring(message) end)");
    ASSERT_TRUE(waitFor("#requests == 4"));
    lua("requests[4]()");
    ASSERT_TRUE(waitFor("acquired == 'true nil'"));
    EXPECT_EQ(lua("assets.requireLocal('images/tree.png') return 'local'"), "local");

    EXPECT_NE(lua("assets.addSource({isLocal = function() return true end})").find("An asset source needs the function \"acquire\""), std::string::npos);
    EXPECT_NE(lua("assets.addSource({isLocal = function() end, acquire = function() end, extra = 1})").find("Unknown option \"extra\"."), std::string::npos);

    lua("source:disconnect()");
    EXPECT_EQ(lua("return assets.texture('images/tree.png').width"), "8");
}

// An asset type of the scripts makes its assets through its function, changes them in place when their file changes and leaves the cache once nothing holds them, and it ends with its owner.
TEST_F(AssetsTest, LoadsReloadsAndUnloadsAnAssetTypeOfLua) {
    // clang-format off
    lua(R"(
        heard = {}
        require('haylen.events').on('assetUnloaded', function(event) heard[#heard + 1] = event.type .. ' ' .. event.path end)
        owner, loads = {}, 0
        levels = assets.addType({
            name = 'level',
            extensions = {'.level'},
            options = {'scale'},
            load = function(bytes, path, options)
                loads = loads + 1
                return {text = bytes, scale = options.scale or 1}
            end,
            reload = function(level, bytes)
                level.text = bytes
                return level
            end,
        }, {owner = owner})
        base = assets.cachedCount()
        level = assets.load('levels/one.level', nil, {scale = 2})
    )");
    // clang-format on
    EXPECT_EQ(lua("return level.value.text .. ' ' .. level.value.scale .. ' ' .. level.type .. ' ' .. level.path"), "3 trees 2 level levels/one.level");
    EXPECT_EQ(lua("return tostring(assets.load('levels/one.level', 'level', {scale = 2}) == level) .. ' ' .. loads"), "true 1");
    EXPECT_EQ(lua("return assets.normalizeOptions('level', {scale = 2}).scale"), "2");

    fixture.package().setFile("content/levels/one.level", test::TestFiles::bytes("5 trees"));
    EXPECT_EQ(lua("local reloaded = assets.reload('levels/one.level') return reloaded.inPlace .. ' ' .. reloaded.stale .. ' ' .. level.value.text"), "1 0 5 trees");

    lua("level = nil collectgarbage() collectgarbage() assets.releaseUnused()");
    fixture.frames(1);
    EXPECT_EQ(lua("return assets.cachedCount() - base .. ' ' .. table.concat(heard, ',')"), "0 level levels/one.level");

    lua("doubled = assets.replaceType({name = 'level', load = function(bytes) return {text = bytes .. ' twice'} end}, {owner = owner})");
    EXPECT_EQ(lua("return assets.load('levels/one.level').value.text"), "5 trees twice");
    lua("doubled:disconnect() collectgarbage() collectgarbage() assets.releaseUnused()");
    EXPECT_EQ(lua("return assets.load('levels/one.level').value.text"), "5 trees");

    lua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(lua("return assets.hasType('level')"), "false");
}

// A developer saves a file again while the scene that uses it still loads, and the scene shows what was saved last. An app in the background keeps the asset waiting, so the file changes after the load read it.
TEST_F(AssetsTest, LoadsAFileThatChangedWhileItLoadedAsItIsNow) {
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    lua("assets.addType({name = 'level', extensions = {'.level'}, load = function(bytes) return bytes end}) level = nil");
    lua("async.spawn(function() level = assets.loadAsync('levels/one.level'):await() end)");
    ASSERT_TRUE(waitFor("assets.uploadCount() == 1"));

    fixture.package().setFile("content/levels/one.level", test::TestFiles::bytes("5 trees"));
    lua("assets.reload('levels/one.level')");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_TRUE(waitFor("level ~= nil"));
    EXPECT_EQ(lua("return level.value"), "5 trees");
    EXPECT_EQ(lua("return assets.pendingCount()"), "0");
}

TEST_F(AssetsTest, ExplainsAssetTypesOfLuaThatCannotLoad) {
    EXPECT_NE(lua("assets.addType({name = 'texture', load = function() end})").find("The asset type \"texture\" belongs to the engine or to a plugin, so an asset type of Lua takes another name."), std::string::npos);
    EXPECT_NE(lua("assets.addType({name = 'note'})").find("The asset type \"note\" needs the function \"load\""), std::string::npos);
    EXPECT_NE(lua("assets.addType({load = function() end})").find("An asset type of Lua needs its \"name\""), std::string::npos);
    EXPECT_NE(lua("assets.addType({name = 'note', load = function() end, reload = 1})").find("The \"reload\" of the asset type \"note\" must be a function"), std::string::npos);
    EXPECT_EQ(lua("return select(2, pcall(assets.addType, {name = 'note', load = function() end, decode = 1}))"), "Unknown option \"decode\".");

    EXPECT_NE(lua("assets.addType({name = 'note', extensions = {'txt'}, load = function() end})").find("The extension \"txt\" of the asset type \"note\" is not the end of a file name."), std::string::npos);

    lua("notes = assets.addType({name = 'note', extensions = {'.txt'}, load = function() end})");
    EXPECT_NE(lua("return assets.load('data/notes.txt')").find("The function \"load\" of the asset type \"note\" returned nothing for \"data/notes.txt\". Return the value of the asset."), std::string::npos);
    EXPECT_NE(lua("return assets.normalizeOptions('note', {scale = 2})").find("Unknown option \"scale\"."), std::string::npos);
}

TEST_F(AssetsTest, InspectsTypesFilesAndTheCache) {
    EXPECT_EQ(lua("return assets.typeForPath('images/hero.png') .. ' ' .. assets.typeForPath('DATA/LEVEL.JSON')"), "texture json");
    EXPECT_NE(lua("return assets.typeForPath('data/notes.txt')").find("No asset type handles the file \"data/notes.txt\"."), std::string::npos);
    EXPECT_EQ(lua("return tostring(assets.hasType('texture')) .. ' ' .. tostring(assets.hasType('mesh'))"), "true false");

    EXPECT_EQ(lua("local data = assets.bytes('images/hero.png') return #data .. ' ' .. data:sub(2, 4)"), std::to_string(test::TestFiles::pngImage(8, 4, 0xFFFFFFFFU).size()) + " PNG");
    EXPECT_EQ(lua("return assets.bytes('data/notes.txt')"), "notes");
    EXPECT_NE(lua("return assets.bytes('data/missing.bin')").find("error: "), std::string::npos);

    EXPECT_EQ(lua("return tostring(assets.loaded('images/hero.png'))"), "false");
    lua("base = assets.cachedCount() hero = assets.texture('images/hero.png') tree = assets.texture('images/tree.png')");
    EXPECT_EQ(lua("return assets.cachedCount() - base .. ' ' .. assets.pendingCount() .. ' ' .. tostring(assets.loaded('images/hero.png')) .. ' ' .. tostring(assets.loaded('images/hero.png', 'texture', {filter = 'linear'}))"), "2 0 true false");
    lua("pending = assets.loadAsync('data/level.json')");
    EXPECT_EQ(lua("return assets.pendingCount()"), "1");
    ASSERT_TRUE(waitFor("assets.pendingCount() == 0"));
    lua("hero = nil tree = nil pending = nil collectgarbage() collectgarbage() assets.releaseUnused()");
    EXPECT_EQ(lua("return assets.cachedCount() - base .. ' ' .. tostring(assets.loaded('images/hero.png'))"), "0 false");
}

// Extensions that a script adds load as their type until the connection or the owner ends, and the type added last loads an extension that another type names too.
TEST_F(AssetsTest, LoadsTheExtensionsThatAScriptAddsAsTheirType) {
    lua("owner = {} notes = assets.addExtensions('json', {'.TXT'}, {owner = owner})");
    EXPECT_EQ(lua("return assets.typeForPath('data/notes.txt')"), "json");
    lua("notes:disconnect()");
    EXPECT_NE(lua("return assets.typeForPath('data/notes.txt')").find("No asset type handles the file \"data/notes.txt\"."), std::string::npos);

    lua("balance = assets.addType({name = 'balance', extensions = {'.json'}, load = function(bytes) return bytes end})");
    EXPECT_EQ(lua("return assets.typeForPath('data/level.json')"), "balance");
    lua("balance:disconnect()");
    EXPECT_EQ(lua("return assets.typeForPath('data/level.json')"), "json");

    EXPECT_NE(lua("assets.addExtensions('melody', {'.txt'})").find("No asset type is named \"melody\", so no extension can load as it."), std::string::npos);
    EXPECT_NE(lua("assets.addExtensions('json', {'txt'})").find("The extension \"txt\" of the asset type \"json\" is not the end of a file name. Name it with its one dot, such as \".opus\"."), std::string::npos);
    EXPECT_NE(lua("assets.addExtensions('json', {'.txt'}, {name = 'notes'})").find("Unknown option \"name\"."), std::string::npos);
}

TEST_F(AssetsTest, LoadsAssetsWithPromises) {
    // clang-format off
    lua(R"(
        done = false
        async.spawn(function()
            local texture = assets.loadAsync('images/hero.png'):await()
            local level = assets.loadAsync('data/level.json', 'json'):await()
            local missing, message, failure = assets.loadAsync('images/missing.png'):await()
            result = texture.width .. ' ' .. #level.trees .. ' ' .. tostring(missing)
            rejected = table.concat({failure.code, failure.data.path, tostring(message == failure.message)}, ' ')
            reason = failure.message
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(waitFor("done"));
    EXPECT_EQ(lua("return result"), "8 3 nil");
    EXPECT_EQ(lua("return rejected"), "missing images/missing.png true");
    EXPECT_NE(lua("return reason").find("images/missing.png"), std::string::npos);
}

// Bytes that the app holds make assets of every type, by the extension of their name or by the type given, at once or with a promise.
TEST_F(AssetsTest, MakesAssetsFromBytes) {
    lua("picture = assets.bytes('images/hero.png')");
    EXPECT_EQ(lua("return assets.decode('downloads/hero.png', picture).width"), "8");
    EXPECT_EQ(lua("return #assets.decode('downloads/level', '{\"trees\": [1, 2]}', 'json').trees"), "2");
    EXPECT_EQ(lua("return assets.decode('downloads/ui.ttf', assets.bytes('fonts/ui.ttf'), nil, {bakeSize = 32}):lineHeight(16) > 0"), "true");
    EXPECT_NE(lua("return assets.decode('downloads/notes.txt', 'notes')").find("No asset type handles the file \"downloads/notes.txt\"."), std::string::npos);
    EXPECT_NE(lua("return assets.decode('downloads/level.json', '{')").find("The asset \"downloads/level.json\" is not valid JSON"), std::string::npos);
    EXPECT_EQ(lua("return assets.cachedCount()"), "0");

    lua("async.spawn(function() local hero = assets.decodeAsync('downloads/hero.png', picture, nil, {filter = 'linear'}):await() decoded = hero.width .. ' ' .. hero.height end)");
    ASSERT_TRUE(waitFor("decoded ~= nil"));
    EXPECT_EQ(lua("return decoded"), "8 4");
    lua("async.spawn(function() local _, message, failure = assets.decodeAsync('downloads/broken.png', 'no picture'):await() refused = failure.code .. ' ' .. failure.data.path end)");
    ASSERT_TRUE(waitFor("refused ~= nil"));
    EXPECT_EQ(lua("return refused"), "unreadable downloads/broken.png");
}

TEST_F(AssetsTest, PreloadsGroupsWithProgress) {
    // clang-format off
    lua(R"(
        assets.defineGroups('preload.json')
        assets.defineGroup('level', {'data/level.json', {path = 'fonts/ui.ttf', options = {bakeSize = 24}}})
        progress = {}
        async.spawn(function()
            local failures = assets.preloadAsync('world', function(fraction) progress[#progress + 1] = fraction end):await()
            local levelFailures = assets.preloadAsync('level'):await()
            local brokenFailures = assets.preloadAsync('broken'):await()
            summary = #failures .. ' ' .. #levelFailures .. ' ' .. #brokenFailures
        end)
    )");
    // clang-format on
    ASSERT_TRUE(waitFor("summary ~= nil"));
    EXPECT_EQ(lua("return summary"), "0 0 1");
    EXPECT_EQ(lua("return #progress .. ' ' .. progress[#progress]"), "2 1.0");
    EXPECT_EQ(lua("return table.concat(assets.groups(), ',')"), "broken,level,world");
    EXPECT_EQ(lua("return table.concat(assets.groupPaths('level'), ',')"), "data/level.json,fonts/ui.ttf");
    EXPECT_NE(lua("assets.groupPaths('unknown')").find("The asset group \"unknown\" is not defined."), std::string::npos);
    EXPECT_EQ(lua("return assets.groupLoaded('world') and assets.groupProgress('world') == 1"), "true");

    lua("assets.unloadGroup('world')");
    EXPECT_EQ(lua("return assets.groupLoaded('world') or assets.groupProgress('world') ~= 0"), "false");
    EXPECT_NE(lua("assets.preloadAsync('unknown')").find("The asset group \"unknown\" is not defined."), std::string::npos);
    EXPECT_NE(lua("assets.unloadGroup('unknown')").find("The asset group \"unknown\" is not defined."), std::string::npos);
}

// A progress function that refers to its owner never keeps the owner alive, and the preload gives up its progress and its promise once the owner is gone, while the group goes on loading.
TEST_F(AssetsTest, GivesUpAPreloadAndItsProgressFunctionWithItsOwner) {
    // clang-format off
    lua(R"(
        tracker = setmetatable({}, {__mode = 'k'})
        calls = 0
        assets.defineGroup('world', {'images/'})
        do
            local level = {}
            tracker[level] = true
            pending = assets.preloadAsync('world', function() calls = calls + 1 level.seen = true end, {owner = level})
        end
        collectgarbage() collectgarbage()
        async.spawn(function()
            local _, message, failure = pending:await()
            given = failure.code .. ' ' .. message
        end)
    )");
    // clang-format on
    ASSERT_TRUE(waitFor("given ~= nil and assets.groupLoaded('world')"));
    EXPECT_EQ(lua("return given"), "cancelled The call \"assets.preloadAsync\" was cancelled.");
    EXPECT_EQ(lua("return calls .. ' ' .. tostring(next(tracker))"), "0 nil");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(lua("return select(2, pcall(assets.preloadAsync, 'world', nil, {ownr = {}}))"), "Unknown option \"ownr\".");
    EXPECT_NE(lua("assets.preloadAsync('world', 'progress')").find("bad argument #2 to 'preloadAsync' (function expected, got string)"), std::string::npos);
    EXPECT_NE(lua("assets.preloadAsync('world', nil, {owner = 3})").find("An owner must be a table or a userdata, not number."), std::string::npos);
}

// A load, a preload or a read that its owner or its cancellation gives up rejects as cancelled, and what still comes in never reaches the app.
TEST_F(AssetsTest, TheOwnerOrTheCancellationGivesUpLoadsPreloadsAndReads) {
    // clang-format off
    lua(R"(
        haylen = require('haylen')
        assets.defineGroup('level', {'images/tree.png'})
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('loaded', assets.loadAsync('data/level.json', nil, {owner = owner}))
        watch('preloaded', assets.preloadAsync('level', nil, {cancel = cancellation}))
        watch('read', assets.bytesAsync('data/notes.txt', {owner = owner}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(waitFor("failures.loaded ~= nil and failures.preloaded ~= nil and failures.read ~= nil"));
    EXPECT_EQ(lua("return failures.loaded"), "cancelled The call \"assets.loadAsync\" was cancelled.");
    EXPECT_EQ(lua("return failures.preloaded"), "cancelled The call \"assets.preloadAsync\" was cancelled.");
    EXPECT_EQ(lua("return failures.read"), "cancelled The call \"assets.bytesAsync\" was cancelled.");
    ASSERT_TRUE(waitFor("assets.groupLoaded('level')"));
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(lua("return select(2, pcall(assets.loadAsync, 'data/level.json', nil, {strict = true}))"), "Unknown option \"strict\".");
    EXPECT_EQ(lua("return select(2, pcall(assets.bytesAsync, 'data/notes.txt', {timeout = 2}))"), "Unknown option \"timeout\".");
}

// A scene that defines its groups each time it loads keeps what is loaded, and a group whose entries change loads the new ones, for the preload that waits for it too.
TEST_F(AssetsTest, LoadsTheNewEntriesOfAGroupThatIsDefinedAgain) {
    // clang-format off
    lua(R"(
        assets.defineGroup('level', {'data/level.json'})
        async.spawn(function()
            assets.preloadAsync('level'):await()
            assets.defineGroup('level', {'data/level.json'})
            same = assets.groupLoaded('level')

            assets.defineGroup('level', {'data/level.json', 'images/hero.png'})
            changed = assets.groupLoaded('level') or assets.groupProgress('level') ~= 0
            local pending = assets.preloadAsync('level')
            assets.defineGroup('level', {'data/level.json', 'images/tree.png'})
            failures = pending:await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(waitFor("failures ~= nil"));
    EXPECT_EQ(lua("return tostring(same) .. ' ' .. tostring(changed) .. ' ' .. #failures"), "true false 0");
    EXPECT_EQ(lua("return tostring(assets.groupLoaded('level')) .. ' ' .. tostring(assets.loaded('images/tree.png'))"), "true true");
}

TEST_F(AssetsTest, SettlesPreloadsOfAGroupThatUnloads) {
    // clang-format off
    lua(R"(
        assets.defineGroup('level', {'images/hero.png', 'data/level.json'})
        async.spawn(function()
            failures = assets.preloadAsync('level'):await()
        end)
        assets.unloadGroup('level')
    )");
    // clang-format on
    ASSERT_TRUE(waitFor("failures ~= nil"));
    EXPECT_EQ(lua("return #failures .. ' ' .. failures[1]"), "1 The asset group \"level\" was unloaded before it finished loading.");
    EXPECT_EQ(lua("return assets.groupLoaded('level')"), "false");
}

TEST_F(AssetsTest, ExplainsInvalidOptionsAndGroups) {
    EXPECT_NE(lua("return assets.texture('images/hero.png', {filter = 3})").find("The texture option \"filter\" must be \"nearest\", \"linear\" or \"pixelArt\", not 3."), std::string::npos);
    EXPECT_NE(lua("return assets.texture('images/hero.png', {wrap = 'diagonal'})").find("The texture option \"wrap\" must be \"clamp\", \"repeat\", \"mirror\" or \"border\", not \"diagonal\"."), std::string::npos);
    EXPECT_NE(lua("return assets.font('fonts/ui.ttf', {bakeSize = 'large'})").find("The key \"bakeSize\" of the options of a font needs a number, not \"large\"."), std::string::npos);
    EXPECT_NE(lua("return assets.font('fonts/ui.ttf', {atlasSize = 3000000000})").find("The key \"atlasSize\" of the options of a font needs a whole number from -2147483648 to 2147483647, not 3000000000."), std::string::npos);
    EXPECT_NE(lua("return assets.font('fonts/ui.ttf', {face = 1.5})").find("The key \"face\" of the options of a font needs a whole number, not 1.5."), std::string::npos);
    EXPECT_NE(lua("return assets.font('fonts/ui.ttf', {bakeSize = 1e300})").find("The key \"bakeSize\" of the options of a font needs a number of the range of a float, not 1e+300."), std::string::npos);
    EXPECT_EQ(lua("return select(2, pcall(assets.texture, 'images/hero.png', {filtr = 'linear'}))"), "Unknown option \"filtr\".");
    EXPECT_EQ(lua("return select(2, pcall(assets.font, 'fonts/ui.ttf', {size = 32}))"), "Unknown option \"size\".");
    EXPECT_EQ(lua("return select(2, pcall(assets.load, 'data/level.json', nil, {strict = true}))"), "Unknown option \"strict\".");
    EXPECT_NE(lua("return assets.texture('images/hero.png', 'linear')").find("bad argument #2 to 'texture' (table expected, got string)"), std::string::npos);
    EXPECT_NE(lua("assets.defineGroups({})").find("The table of \"assets.defineGroups\" lacks the key \"groups\"."), std::string::npos);
    EXPECT_NE(lua("assets.defineGroups({groups = {level = {{path = 'images/hero.png', kind = 'texture'}}}})").find("The key \"groups.level[0]\" of the table of \"assets.defineGroups\" has the unknown key \"kind\". It takes \"path\", \"type\" or \"options\"."), std::string::npos);
    EXPECT_NE(lua("assets.defineGroup('level', 'images/')").find("The table of \"assets.defineGroup\" needs a list, not \"images/\"."), std::string::npos);
    EXPECT_NE(lua("assets.defineGroup('level', {{type = 'texture'}})").find("The table of \"assets.defineGroup\" lacks the key \"[0].path\"."), std::string::npos);
    EXPECT_EQ(lua("assets.defineGroup('level', {}) return #assets.groups()"), "1");
}

TEST_F(AssetsTest, SetsTheUploadBudgetAndCountsWaitingUploads) {
    EXPECT_EQ(lua("return assets.uploadBudget()"), "0.004");
    lua("assets.setUploadBudget(0.008)");
    EXPECT_EQ(lua("return assets.uploadBudget()"), "0.008");
    EXPECT_NE(lua("assets.setUploadBudget(-1)").find("The upload budget must be a number of seconds from 0."), std::string::npos);
    EXPECT_EQ(lua("return assets.uploadBudget()"), "0.008");

    // An app in the background keeps its decoded assets waiting for the frame thread until it comes back.
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    lua("pending = assets.loadAsync('images/hero.png')");
    ASSERT_TRUE(waitFor("assets.uploadCount() == 1"));
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_TRUE(waitFor("assets.uploadCount() == 0 and assets.pendingCount() == 0"));
}

TEST_F(AssetsTest, ReportsFailingProgressCallbacks) {
    lua("assets.defineGroup('world', {'images/'}) assets.preloadAsync('world', function() error('progress failed') end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("progress failed"), std::string::npos);
}

} // namespace haylen::lua::assets
