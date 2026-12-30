#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/core/Application.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/storage/SharedContainerProvider.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "haylen/test/FakeStorageSharedContainer.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::storage {

// The files of an app, of its app groups and of its storage as scripts reach them.
class StorageTest : public ::testing::Test {
  protected:
    // Keeps every app group from the app as a Mac does while no development team signs it.
    class Keeper final : public haylen::core::Plugin {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("test.keeper");
            definition.wrap<haylen::storage::SharedContainerProvider>(container);
            // clang-format off
            container.answers.getAccess = [this](std::string_view) {
                access = {.state = haylen::platform::SystemAnswer::State::Unsupported, .missing = {{.kind = "entitlement", .name = "groups", .file = "haylen.json", .snippet = "{}"}}, .message = "No team signs the app."};
                return haylen::platform::ContractAnswers::write(access, missing);
            };
            // clang-format on
        }

      private:
        test::FakeStorageSharedContainer container;

        // The answer with what its list points to.
        haylen::platform::SystemAnswer access;
        std::vector<HaylenPlatformAnswerRequirement> missing;
    };

    class KeeperApplication final : public haylen::core::Application {
      public:
        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::make_unique<Keeper>());
        }

        void configure(haylen::core::AppConfig& config) override {
            application.configure(config);
        }

        void start(haylen::core::Engine& engine) override {
            application.start(engine);
        }

        void stop(haylen::core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        lua::Application application;
    };
};

TEST_F(StorageTest, ReadsAndWritesUserFiles) {
    test::LuaFixture fixture;
    fixture.runLua("storage = require('haylen.storage')");

    fixture.runLua("storage.writeText('notes.txt', 'hello') storage.writeJson('saves/slot.json', {day = 4, inventory = {'wood', 'stone'}})");
    EXPECT_EQ(fixture.lua("return storage.readText('notes.txt')"), "hello");
    EXPECT_EQ(fixture.lua("local save = storage.readJson('saves/slot.json') return save.day .. save.inventory[2]"), "4stone");
    EXPECT_EQ(fixture.lua("return table.concat(storage.list(), ',')"), "notes.txt,saves/slot.json");
    EXPECT_EQ(fixture.lua("return table.concat(storage.list('saves'), ',')"), "saves/slot.json");
    EXPECT_EQ(fixture.lua("return storage.exists('notes.txt')"), "true");
    EXPECT_EQ(fixture.lua("return storage.remove('notes.txt')"), "true");
    EXPECT_EQ(fixture.lua("return storage.exists('notes.txt')"), "false");

    const int before = fixture.device().getPersistCount();
    fixture.runLua("storage.flush()");
    EXPECT_EQ(fixture.device().getPersistCount(), before + 1);
    EXPECT_NE(fixture.lua("return storage.readText('missing.txt')").find("The storage file \"missing.txt\" was not found."), std::string::npos);
    EXPECT_EQ(fixture.lua("return select(2, pcall(storage.readText, 'missing.txt')).code"), "notFound");
    EXPECT_NE(fixture.lua("storage.writeText('../escape.txt', 'x')").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("storage.writeJson('bad.json', {callback = print})").find("cannot be converted to JSON"), std::string::npos);
}

// A game tells a full device or a missing folder from any other failure by the code, whichever way it writes.
TEST_F(StorageTest, TellsWhyAWriteFailedByItsCode) {
    test::LuaFixture fixture;
    std::filesystem::create_directories(fixture.engine().getStorage().getRoot());
    // clang-format off
    fixture.runLua(R"(
        local storage, preferences = require('haylen.storage'), require('haylen.preferences')
        storage.writeText('notes', 'a file')
        storage.writeText('saves', 'a file where the slots need a folder')
        codes = {}
        for _, write in ipairs({function() storage.writeText('notes/deeper', 'lost') end, function() storage.writeJson('notes/deeper', {}) end, function() storage.writeSlot('hero', {}) end}) do
            local _, failure = pcall(write)
            codes[#codes + 1] = type(failure) == 'table' and failure.code or tostring(failure)
        end
        require('async').spawn(function()
            local _, _, failure = storage.writeSlotAsync('hero', {}):await()
            codes[#codes + 1] = failure.code
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat(codes, ' ')"), "folderNotFound folderNotFound folderNotFound folderNotFound");
}

TEST_F(StorageTest, ReadsAndWritesTheFilesOfAnAppGroup) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Haylen Notes", "identifier": "com.haylen.app.notes", "storage": {"appGroups": ["group.com.haylen.app.notes"]}})"}});
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        shared = storage.shared('group.com.haylen.app.notes')
        shared:writeText('today.txt', 'Buy bread.')
        shared:writeJson('widget/state.json', {count = 2})
        results = {}
        require('async').spawn(function()
            results[#results + 1] = shared:readTextAsync('today.txt'):await()
            results[#results + 1] = tostring(shared:writeTextAsync('later.txt', 'Call home.'):await())
            results[#results + 1] = table.concat(shared:listAsync():await(), ',')
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat(results, ' | ')"), "Buy bread. | true | later.txt,today.txt,widget/state.json");
    EXPECT_EQ(fixture.lua("return shared.group .. ' ' .. shared:readJson('widget/state.json').count .. ' ' .. tostring(storage.exists('today.txt'))"), "group.com.haylen.app.notes 2 false");
    EXPECT_NE(fixture.lua("return shared:root()"), fixture.lua("return storage.root()"));
    EXPECT_NE(fixture.lua("storage.shared('group.com.haylen.app.other')").find("The app group \"group.com.haylen.app.other\" is not in \"storage.appGroups\" of \"haylen.json\"."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.shared('../outside')").find("The app group \"../outside\" is not a valid identifier."), std::string::npos);
}

TEST_F(StorageTest, TellsAScriptWhatTheAppLacksForAnAppGroup) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Haylen Notes", "identifier": "com.haylen.app.notes", "storage": {"appGroups": ["group.com.haylen.app.notes"]}})"}}, std::make_unique<KeeperApplication>());
    fixture.runLua("opened, failure = pcall(require('haylen.storage').shared, 'group.com.haylen.app.notes')");
    EXPECT_EQ(fixture.lua("return tostring(opened) .. ' ' .. failure.code .. ' ' .. failure.message"), "false unsupported No team signs the app.");
    EXPECT_EQ(fixture.lua("local missing = failure.data.missing[1] return missing.kind .. ' ' .. missing.name .. ' ' .. missing.file .. ' ' .. missing.snippet"), "entitlement groups haylen.json {}");
}

TEST_F(StorageTest, SharesTheFolderWithVarnFs) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        fs = require('fs')
        async = require('async')
        storage.writeText('notes/today.txt', 'from storage')
        async.spawn(function()
            local root = storage.root()
            local text = fs.readFile(root .. '/notes/today.txt'):await()
            fs.mkdir(root .. '/cache/maps'):await()
            fs.writeFile(root .. '/cache/maps/island.json', '{"size": 3}'):await()
            local names = fs.readdir(root .. '/notes'):await()
            fs.removeRecursive(root .. '/notes'):await()
            result = text .. ' ' .. names[1]
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return result") != "nil"; }));
    EXPECT_EQ(fixture.lua("return result"), "from storage today.txt");
    EXPECT_EQ(fixture.lua("return storage.readJson('cache/maps/island.json').size .. ' ' .. tostring(storage.exists('notes/today.txt')) .. ' ' .. table.concat(storage.list(), ',')"), "3 false cache/maps/island.json");
    EXPECT_EQ(fixture.lua("return storage.root()"), fixture.engine().getStorage().getRoot().generic_string());
}

TEST_F(StorageTest, SavesSlotsPreferencesAndEngineState) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        preferences = require('haylen.preferences')
        audio = require('haylen.audio')
        input = require('haylen.input')
        window = require('haylen.window')
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("storage.writeSlot('island', {day = 4, trees = {1, 2}}, {summary = {day = 4}}) local data = storage.readSlot('island') return data.day .. ' ' .. #data.trees"), "4 2");
    EXPECT_EQ(fixture.lua("local info = storage.slotInfo('island') return info.slot .. ' ' .. info.summary.day .. ' ' .. tostring(info.savedAt > 0)"), "island 4 true");
    EXPECT_EQ(fixture.lua("storage.writeSlot('second', {}) return #storage.listSlots() .. ' ' .. tostring(storage.slotExists('second'))"), "2 true");
    EXPECT_EQ(fixture.lua("return tostring(storage.removeSlot('second')) .. tostring(storage.readSlot('second')) .. tostring(storage.slotInfo('second'))"), "truenilnil");
    EXPECT_NE(fixture.lua("storage.writeSlot('bad name', {})").find("save slot name"), std::string::npos);

    EXPECT_EQ(fixture.lua("preferences.set('game.difficulty', 'hard') return preferences.get('game.difficulty') .. ' ' .. preferences.get('game.speed', 2) .. ' ' .. tostring(preferences.dirty())"), "hard 2 true");
    EXPECT_EQ(fixture.lua("preferences.save() return tostring(preferences.dirty()) .. ' ' .. tostring(preferences.has('game')) .. ' ' .. preferences.values().game.difficulty"), "false true hard");

    // Suspending writes pending changes on the I/O pool, so they survive a load from disk.
    fixture.runLua("preferences.set('game.difficulty', 'easy')");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    ASSERT_EQ(fixture.engine().getStorage().drain(), nullptr);
    EXPECT_EQ(fixture.lua("preferences.set('game.difficulty', 'lost') preferences.load() return preferences.get('game.difficulty')"), "easy");
    EXPECT_EQ(fixture.lua("return tostring(preferences.remove('game.difficulty')) .. tostring(preferences.has('game.difficulty'))"), "truefalse");
    EXPECT_EQ(fixture.lua("preferences.set('game.speed', 3) preferences.set('game.speed', nil) return tostring(preferences.has('game.speed')) .. ' ' .. preferences.get('game.speed', 5)"), "false 5");
    EXPECT_EQ(fixture.lua("preferences.clear() return next(preferences.values()) == nil"), "true");

    // clang-format off
    fixture.runLua(R"(
        input.loadActions({actions = {{name = 'jump', type = 'button', bindings = {'key:space'}}}})
        audio.setBusVolume('music', 0.6)
        audio.setBusMuted('sfx', true)
        window.setFullscreenAsync(true)
        preferences.capture()
        preferences.save()
        audio.setBusVolume('music', 1)
        audio.setBusMuted('sfx', false)
        window.setFullscreenAsync(false)
        input.loadActions({actions = {{name = 'left', type = 'button', bindings = {'key:a'}}, {name = 'right', type = 'button', bindings = {'key:d'}}}})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return preferences.get('haylen.audio.volume.music') .. ' ' .. tostring(preferences.get('haylen.audio.muted.sfx')) .. ' ' .. tostring(preferences.get('haylen.window.fullscreen'))"), "0.6 true true");
    const std::string saved = fixture.engine().getStorage().readText("preferences.json");
    EXPECT_NE(saved.find("\"music\": 0.6"), std::string::npos);
    EXPECT_EQ(saved.find("0.60000"), std::string::npos) << "Captured floats keep their shortest decimal form.";
    EXPECT_EQ(fixture.lua("preferences.apply() return string.format('%.6f', audio.busVolume('music')) .. ' ' .. tostring(audio.busMuted('sfx')) .. ' ' .. tostring(window.fullscreen()) .. ' ' .. table.concat(input.actionNames(), ',')"), "0.600000 true true jump");
    EXPECT_NE(fixture.lua("preferences.set('haylen.window.fullscreen', 'yes') preferences.apply()").find("The preference \"haylen.window.fullscreen\" has a value of the wrong type."), std::string::npos);

    fixture.engine().getStorage().writeText("preferences.json", "{");
    EXPECT_NE(fixture.lua("preferences.load()").find("The preferences file \"preferences.json\" is damaged."), std::string::npos);
}

// An app whose platform keeps the user data from it, such as on a web page whose user data another tab holds, starts and runs as in its first run and reads why nothing is kept, while every write fails with the code and the sentence of the platform and nothing reaches the folder.
TEST_F(StorageTest, GoesOnWithoutTheUserDataThatThePlatformKeepsFromTheApp) {
    const std::string refusal = "Another tab of this site uses its user data, so this page keeps no user data. Close the other tab and load this page again.";
    test::LuaFixture fixture;
    const std::filesystem::path folder = fixture.engine().getStorage().getRoot();
    std::filesystem::remove_all(folder);
    fixture.device().setUserDataRefusal(refusal);
    fixture.restart();
    fixture.runLua("storage = require('haylen.storage') preferences = require('haylen.preferences')");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_FALSE(fixture.engine().getStorage().isAvailable());

    EXPECT_EQ(fixture.lua("local refusal = storage.refusal() return refusal.code .. ' ' .. refusal.message"), "unavailable " + refusal);
    EXPECT_EQ(fixture.lua("return tostring(storage.exists('note.txt')) .. #storage.list() .. tostring(storage.slotExists('one')) .. tostring(storage.readSlot('one')) .. #storage.listSlots()"), "false0falsenil0");

    for (const std::string call : {"storage.writeText('note.txt', 'kept')", "storage.readText('note.txt')", "storage.readJson('note.json')", "storage.remove('note.txt')", "storage.flush()", "storage.root()", "storage.writeSlot('one', {day = 1})", "storage.removeSlot('one')", "preferences.save()"}) {
        SCOPED_TRACE(call);
        EXPECT_EQ(fixture.lua("local ok, failure = pcall(function() return " + call + " end) return tostring(ok) .. ' ' .. failure.code .. ' ' .. failure.message"), "false unavailable " + refusal);
    }

    fixture.runLua("preferences.set('volume', 0.5)");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_FALSE(std::filesystem::exists(folder));
}

TEST_F(StorageTest, SavesWhatTheListenersOfTheBackgroundChange) {
    test::LuaFixture fixture;
    fixture.runLua("local preferences = require('haylen.preferences') require('haylen.events').on('appBackground', function() preferences.set('session.screen', 'map') end)");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    ASSERT_EQ(fixture.engine().getStorage().drain(), nullptr);
    ASSERT_TRUE(fixture.engine().getStorage().exists("preferences.json"));
    EXPECT_NE(fixture.engine().getStorage().readText("preferences.json").find("\"screen\": \"map\""), std::string::npos);
}

TEST_F(StorageTest, KeepsTheResumeStateForALaunchAfterTheBackground) {
    test::LuaFixture fixture;
    fixture.runLua("storage = require('haylen.storage') storage.setResumeState({screen = 'shop', items = {3, 5}})");
    EXPECT_EQ(fixture.lua("return select('#', storage.resumeState())"), "0");

    // The state reaches the disk on the I/O pool in the background and leaves it when the app comes back.
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    ASSERT_EQ(fixture.engine().getStorage().drain(), nullptr);
    EXPECT_NE(fixture.engine().getStorage().readText("resume/app.json").find("\"shop\""), std::string::npos);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_EQ(fixture.engine().getStorage().drain(), nullptr);
    EXPECT_FALSE(fixture.engine().getStorage().exists("resume/app.json"));

    // A file the system left when it ended the app reaches the next launch, which consumes it.
    fixture.engine().getStorage().writeText("resume/app.json", R"({"savedAt": 0, "value": {"screen": "map"}})");
    fixture.restart();
    EXPECT_EQ(fixture.lua("local value, age = require('haylen.storage').resumeState() return value.screen .. ' ' .. tostring(age > 1000000)"), "map true");
    EXPECT_FALSE(fixture.engine().getStorage().exists("resume/app.json"));

    // A restart, such as one after a change of the code, keeps the state for the app that starts again.
    fixture.runLua("require('haylen.storage').setResumeState({screen = 'bag'})");
    fixture.engine().requestRestart();
    fixture.restart();
    EXPECT_EQ(fixture.lua("return require('haylen.storage').resumeState().screen"), "bag");
    EXPECT_NE(fixture.lua("require('haylen.storage').setResumeState(function() end)").find("error: "), std::string::npos);
    EXPECT_EQ(fixture.lua("require('haylen.storage').setResumeState(nil) return 'ok'"), "ok");
}

TEST_F(StorageTest, RefusesValuesThatJsonCannotHold) {
    test::LuaFixture fixture;
    fixture.runLua("storage = require('haylen.storage') preferences = require('haylen.preferences') invalid = string.char(255)");
    EXPECT_EQ(fixture.lua("preferences.set('name', invalid)"), "error: test:1: A string that is not valid UTF-8 cannot be converted to JSON.");
    EXPECT_EQ(fixture.lua("preferences.set('ratio', 0 / 0)"), "error: test:1: A number that is not finite cannot be converted to JSON.");
    EXPECT_EQ(fixture.lua("preferences.set('volume', 0.5) preferences.save() return tostring(preferences.has('ratio')) .. ' ' .. preferences.get('volume')"), "false 0.5");
    EXPECT_NE(fixture.engine().getStorage().readText("preferences.json").find("\"volume\": 0.5"), std::string::npos);

    EXPECT_EQ(fixture.lua("storage.writeJson('bad.json', {name = invalid})"), "error: test:1: A string that is not valid UTF-8 cannot be converted to JSON.");
    EXPECT_EQ(fixture.lua("storage.writeJson('bad.json', {[invalid] = true})"), "error: test:1: A key that is not valid UTF-8 cannot be converted to JSON.");
    EXPECT_EQ(fixture.lua("storage.writeJsonAsync('bad.json', {math.huge})"), "error: test:1: A number that is not finite cannot be converted to JSON.");
    EXPECT_EQ(fixture.lua("storage.writeSlot('slot', {x = 0 / 0})"), "error: test:1: A number that is not finite cannot be converted to JSON.");
    EXPECT_EQ(fixture.lua("storage.writeSlotAsync('slot', {}, {summary = {title = invalid}})"), "error: test:1: A string that is not valid UTF-8 cannot be converted to JSON.");
    EXPECT_FALSE(fixture.engine().getStorage().exists("bad.json"));
    EXPECT_FALSE(fixture.engine().getStorage().exists("saves/slot.json"));
}

TEST_F(StorageTest, KeepsBusesWhoseNamesHoldDotsApart) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        preferences = require('haylen.preferences')
        audio = require('haylen.audio')
        audio.addBus('voice')
        audio.addBus('voice.lines')
        audio.setBusVolume('voice', 0.5)
        audio.setBusVolume('voice.lines', 0.25)
        audio.setBusMuted('voice.lines', true)
        preferences.capture()
        audio.setBusVolume('voice', 1)
        audio.setBusVolume('voice.lines', 1)
        audio.setBusMuted('voice.lines', false)
        preferences.apply()
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return audio.busVolume('voice') .. ' ' .. audio.busVolume('voice.lines') .. ' ' .. tostring(audio.busMuted('voice.lines'))"), "0.5 0.25 true");
    EXPECT_EQ(fixture.lua("return preferences.get('haylen.audio.volume')['voice.lines']"), "0.25");
    EXPECT_NE(fixture.lua("preferences.set('haylen.audio.muted', {voice = 'yes'}) preferences.apply()").find("The preference \"haylen.audio.muted.voice\" has a value of the wrong type."), std::string::npos);
}

// A scene adds the bus of its voices long after the settings applied at the start, and leaving the scene takes the bus away again.
TEST_F(StorageTest, ABusThatTheAppAddsLaterTakesItsStoredValues) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        preferences = require('haylen.preferences')
        audio = require('haylen.audio')
        preferences.set('haylen.audio', {volume = {voice = 0.25}, muted = {voice = true}})
        preferences.apply()
        audio.addBus('voice')
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return audio.busVolume('voice') .. ' ' .. tostring(audio.busMuted('voice'))"), "0.25 true");
    EXPECT_EQ(fixture.lua("preferences.capture() return preferences.get('haylen.audio.volume.voice')"), "0.25");

    // What the person chose last comes back with the bus, and a bus that stays away keeps its stored values.
    EXPECT_EQ(fixture.lua("audio.setBusVolume('voice', 0.5) preferences.capture() audio.removeBus('voice') preferences.capture() return preferences.get('haylen.audio.volume.voice')"), "0.5");
    EXPECT_EQ(fixture.lua("audio.addBus('voice') return audio.busVolume('voice')"), "0.5");
}

TEST_F(StorageTest, MigratesSlotsAndMovesThemBetweenDevices) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        written = {}
        require('haylen.events').on('saveSlotWritten', function(info) written[#written + 1] = info.slot .. ':' .. info.version end)
        storage.writeSlot('slot-1', {items = {'axe'}})
        storage.setSaveVersion(3)
        renamed = storage.addMigration(1, function(data) data.inventory = data.items data.items = nil return data end)
        storage.addMigration(2, function(data) data.stamina = 100 return data end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local data = storage.readSlot('slot-1') return data.inventory[1] .. ' ' .. data.stamina .. ' ' .. tostring(data.items) .. ' ' .. storage.saveVersion()"), "axe 100 nil 3");
    EXPECT_EQ(fixture.lua("local info = storage.slotInfo('slot-1') return info.version .. ' ' .. #info.id .. ' ' .. tostring(info.recovered) .. ' ' .. table.concat(written, ',')"), "1 32 false slot-1:1");
    EXPECT_NE(fixture.lua("local over = storage.addMigration(1, function(data) data.inventory = {'rope'} return data end) assert(storage.readSlot('slot-1').inventory[1] == 'rope') over:disconnect() assert(storage.readSlot('slot-1').inventory[1] == 'axe') renamed:disconnect() local ok, message = pcall(storage.readSlot, 'slot-1') local scene = {} storage.addMigration(1, function(data) return data end, {owner = scene}) assert(storage.readSlot('slot-1').stamina == 100) return message").find("has version 1 and no migration reaches version 3."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            asyncStamina = storage.readSlotAsync('slot-1'):await().stamina
            storage.writeSlotAsync('slot-1', {stamina = 7}):await()
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") == "true"; }));
    EXPECT_EQ(fixture.lua("return asyncStamina .. ' ' .. table.concat(written, ',')"), "100 slot-1:1,slot-1:3");

    EXPECT_EQ(fixture.lua("local bytes = storage.exportSlot('slot-1') local first, again = storage.importSlot('copy', bytes), storage.importSlot('copy', bytes) storage.removeSlot('copy') storage.writeSlot('copy', {stamina = 1}) return first .. ' ' .. again .. ' ' .. storage.importSlot('copy', bytes) .. ' ' .. storage.importSlot('copy', bytes, {policy = 'replace'}) .. ' ' .. storage.readSlot('copy').stamina"), "replaced unchanged conflict replaced 7");
    EXPECT_EQ(fixture.lua("return storage.exportSlot('none')"), "nil");
    EXPECT_EQ(fixture.lua("storage.writeText('saves/broken.json', '{') local slots = storage.listSlots() local last = table.remove(slots) return #slots .. ' ' .. last.slot .. ' ' .. tostring(last.damaged) .. ' ' .. tostring(last.savedAt) .. ' ' .. tostring(slots[1].damaged)"), "2 broken true nil nil");
    EXPECT_NE(fixture.lua("storage.importSlot('copy', 'nonsense')").find("The imported save slot \"copy\" is damaged or another version of Haylen saved it"), std::string::npos);
    EXPECT_NE(fixture.lua("storage.importSlot('copy', storage.exportSlot('slot-1'), {policy = 'newest'})").find("The policy of an imported save slot must be \"refuse\", \"replace\" or \"keep\"."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.importSlot('copy', storage.exportSlot('slot-1'), {mode = 1})").find("Unknown option \"mode\"."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.setSaveVersion(4) return storage.readSlot('slot-1')").find("The save slot \"slot-1\" has version 3 and no migration reaches version 4."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.setSaveVersion(2) return storage.readSlot('slot-1')").find("has version 3, which is newer than the version 2 this app reads."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.setSaveVersion(0)").find("A save version is a whole number from 1."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.setSaveVersion(2^32 + 3)").find("bad argument #1 to 'setSaveVersion' (integer out of range)"), std::string::npos);
    EXPECT_EQ(fixture.lua("return storage.saveVersion()"), "2");
    EXPECT_NE(fixture.lua("storage.addMigration(2, function(data) data.stamina = 100 end) storage.setSaveVersion(2) storage.writeSlot('mage', {}) storage.setSaveVersion(3) return storage.readSlot('mage')").find("The migration from version 2 returned nothing for the save slot \"mage\". Return the data of version 3 from its function."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.addMigration(0, print)").find("A save migration needs a version from 1 and a function."), std::string::npos);
}

TEST_F(StorageTest, RejectsAnAsynchronousReadWhoseVersionOrMigrationFails) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        storage.writeSlot('old', {gold = 5})
        storage.setSaveVersion(3)
        storage.writeSlot('newer', {gold = 9})
        storage.setSaveVersion(2)
        storage.addMigration(1, function(data) error('The gold of the old save cannot be read.', 0) end)
        results = {}
        require('async').spawn(function()
            local data, message = storage.readSlotAsync('old'):await()
            results[#results + 1] = tostring(data) .. ' ' .. message
            local newer
            data, message, newer = storage.readSlotAsync('newer'):await()
            results[#results + 1] = tostring(data) .. ' ' .. message
            local _, read = pcall(storage.readSlot, 'newer')
            local _, write = pcall(storage.writeSlot, 'newer', {gold = 0})
            results[#results + 1] = newer.code .. ' ' .. read.code .. ' ' .. write.code
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") == "true"; })) << "The coroutine that awaits the failed reads goes on.";
    EXPECT_EQ(fixture.lua("return results[1]"), "nil The gold of the old save cannot be read.");
    EXPECT_NE(fixture.lua("return results[2]").find("nil The save slot \"newer\" has version 3, which is newer than the version 2 this app reads."), std::string::npos);
    EXPECT_EQ(fixture.lua("return results[3]"), "newerVersion newerVersion newerVersion");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(StorageTest, RunsAsynchronousOperationsInOrderOnTheIoPool) {
    test::LuaFixture fixture;
    const int persisted = fixture.device().getPersistCount();
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        results = {}
        storage.writeTextAsync('notes.txt', 'first')
        storage.writeTextAsync('notes.txt', 'second')
        require('async').spawn(function()
            results[#results + 1] = storage.readTextAsync('notes.txt'):await()
            results[#results + 1] = tostring(storage.writeJsonAsync('cache/world.json', {seed = 42}):await())
            results[#results + 1] = storage.readJsonAsync('cache/world.json'):await().seed
            results[#results + 1] = table.concat(storage.listAsync():await(), ',')
            results[#results + 1] = tostring(storage.removeAsync('notes.txt'):await())
            results[#results + 1] = select(2, storage.readTextAsync('notes.txt'):await())
            results[#results + 1] = select(2, storage.readTextAsync('../outside.txt'):await())
            results[#results + 1] = tostring(storage.writeSlotAsync('slot-1', {day = 3}, {summary = {day = 3}}):await())
            results[#results + 1] = storage.readSlotAsync('slot-1'):await().day
            results[#results + 1] = storage.slotInfoAsync('slot-1'):await().summary.day
            results[#results + 1] = tostring(storage.readSlotAsync('none'):await()) .. ' ' .. tostring(storage.slotInfoAsync('none'):await())
            results[#results + 1] = #storage.listSlotsAsync():await()
            results[#results + 1] = select(2, storage.writeSlotAsync('bad name', {}):await())
            results[#results + 1] = tostring(storage.removeSlotAsync('slot-1'):await()) .. ' ' .. tostring(storage.removeSlotAsync('slot-1'):await())
            done = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") == "true"; }));
    // clang-format off
    EXPECT_EQ(fixture.lua("return table.concat(results, ' | ')"), "second | true | 42 | cache/world.json,notes.txt | true | The storage file \"notes.txt\" was not found. | The path \"../outside.txt\" must stay inside its root folder. | "
        "true | 3 | 3 | nil nil | 1 | The save slot name \"bad name\" must use 1 to 64 letters, digits, dashes or underscores. | true false");
    // clang-format on
    EXPECT_EQ(fixture.device().getPersistCount(), persisted + 3) << "The slot write and both removals flush before they settle.";

    // Values become JSON on the frame thread, so a value that cannot raises at once.
    EXPECT_NE(fixture.lua("storage.writeJsonAsync('bad.json', {callback = print})").find("A function cannot be converted to JSON."), std::string::npos);
    EXPECT_NE(fixture.lua("storage.writeSlotAsync('slot', {}, {summary = {print}})").find("cannot be converted to JSON"), std::string::npos);
    EXPECT_NE(fixture.lua("storage.readTextAsync()").find("error: "), std::string::npos);
}

// An operation that its owner or its cancellation gives up rejects as cancelled, while one that reached the queue still runs, so a write still lands, and a cancellation that was cancelled before starts nothing.
TEST_F(StorageTest, TheOwnerOrTheCancellationGivesUpAQueuedOperation) {
    test::LuaFixture fixture;
    std::promise<void> gate;
    std::shared_future<void> opened = gate.get_future().share();
    // clang-format off
    std::ignore = fixture.engine().getStorage().queue([opened] {
        static_cast<void>(opened.wait_for(std::chrono::seconds(10)));
    }, [](const haylen::core::Result<void>&) {}, haylen::storage::UserStorage::Durability::Atomic, {});
    fixture.runLua(R"(
        storage, async, haylen = require('haylen.storage'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('written', storage.writeTextAsync('notes.txt', 'kept', {owner = owner}))
        watch('read', storage.readTextAsync('notes.txt', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
        watch('late', storage.writeTextAsync('late.txt', 'never', {cancel = cancellation}))
    )");
    // clang-format on
    gate.set_value();
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.written ~= nil and failures.read ~= nil and failures.late ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return failures.written"), "cancelled The call \"storage.writeTextAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return failures.read"), "cancelled The call \"storage.readTextAsync\" was cancelled.");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return storage.exists('notes.txt')") == "true"; }));
    EXPECT_EQ(fixture.lua("return storage.readText('notes.txt')"), "kept");
    EXPECT_EQ(fixture.lua("return failures.late .. ' ' .. tostring(storage.exists('late.txt'))"), "cancelled The call \"storage.writeTextAsync\" was cancelled. false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("storage.readTextAsync('notes.txt', {timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

// The event tells what the write stored, even when an operation queued after it changed the slot before the frame thread heard of it.
TEST_F(StorageTest, ReportsWhatAnAsynchronousWriteStored) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        storage = require('haylen.storage')
        require('haylen.events').on('saveSlotWritten', function(info) written = info.slot .. ':' .. info.version end)
        require('async').spawn(function()
            local wrote = storage.writeSlotAsync('a', {day = 1})
            local removed = storage.removeSlotAsync('a')
            results = tostring(wrote:await()) .. ' ' .. tostring(removed:await())
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(results)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return results .. ' ' .. written"), "true true a:1");
}

TEST_F(StorageTest, FinishesQueuedOperationsWhenTheAppStops) {
    test::LuaFixture fixture;
    fixture.runLua("local storage = require('haylen.storage') for index = 1, 10 do storage.writeSlotAsync('slot-' .. index, {index = index}) end");
    haylen::storage::StoragePlugin& plugin = fixture.engine().getService<haylen::storage::StoragePlugin>();
    plugin.stop(fixture.engine());
    EXPECT_EQ(plugin.getSaveSlots().list().size(), 10U);
    EXPECT_EQ(plugin.getSaveSlots().read("slot-10"), (haylen::core::Json{{"index", 10}}));
}

TEST(StoragePluginTest, StartsWithDefaultPreferencesWhenTheFileIsDamaged) {
    test::LuaFixture fixture;
    fixture.engine().getStorage().writeText("preferences.json", "{");
    std::vector<std::string> warnings;
    std::mutex logMutex;
    // clang-format off
    test::LogListener listener([&](haylen::core::Log::Level level, std::string_view line) {
        const std::scoped_lock lock(logMutex);
        if (level == haylen::core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on
    fixture.restart();
    listener.stop();

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.engine().getService<haylen::storage::StoragePlugin>().getPreferences().getValues(), haylen::core::Json::object());
    EXPECT_TRUE(std::ranges::any_of(warnings, [](const std::string& line) { return line.find("The preferences file \"preferences.json\" is damaged. The app starts with default preferences, and the next save replaces the file.") != std::string::npos; }));
    fixture.runLua("local preferences = require('haylen.preferences') preferences.set('volume', 0.5) preferences.save()");
    EXPECT_EQ(fixture.engine().getStorage().readText("preferences.json"), "{\n  \"volume\": 0.5\n}");
}

// Saving on suspension never stops the app, so a file that cannot be written leaves the changes unsaved for the next save.
TEST(StoragePluginTest, LogsPreferencesThatCannotBeSaved) {
    test::LuaFixture fixture;
    std::filesystem::create_directories(fixture.engine().getStorage().getRoot() / "preferences.json" / "blocked");
    std::vector<std::string> errors;
    std::mutex logMutex;
    // clang-format off
    test::LogListener listener([&](haylen::core::Log::Level level, std::string_view line) {
        const std::scoped_lock lock(logMutex);
        if (level == haylen::core::Log::Level::Error) {
            errors.emplace_back(line);
        }
    });
    // clang-format on
    fixture.runLua("require('haylen.preferences').set('volume', 0.5)");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        const std::scoped_lock lock(logMutex);
        return !errors.empty();
    }));
    // clang-format on
    listener.stop();

    EXPECT_TRUE(std::ranges::any_of(errors, [](const std::string& line) { return line.find("The storage could not write what the app keeps in the background: The storage file \"preferences.json\" could not be written.") != std::string::npos; }));
    EXPECT_TRUE(fixture.engine().getService<haylen::storage::StoragePlugin>().getPreferences().isDirty());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::storage
