# 💾 Storage

This guide explains how an app keeps data between sessions with the context `haylen::storage` and its Lua module `haylen.storage`. It covers the private folder of each app, plain files and when to read them on the I/O pool, save slots with their backups, versions and migrations, copies of slots that move between devices, the moments when data becomes durable, the app groups that apps share with their extensions, and the resume state that brings the player back after the system ended the app. The [`haylen.storage` reference](../lua-api/storage.md) lists every function, rule and error.

## What goes where

An app holds data in a few places, and each one has its own job. The package of the app is read only, and the storage folder is where the app writes.

| Data | Where it lives | Read it with |
| --- | --- | --- |
| Art, sounds, levels and scripts that ship with the app. | The package. | [`haylen.assets`](../lua-api/assets.md) |
| Choices of the player, such as the volume, the controls or the language. | The preferences file of the storage folder. | [`haylen.preferences`](../lua-api/preferences.md) |
| The progress of a game or the documents of an app. | Save slots of the storage folder. | [Save slots](../lua-api/storage.md#save-slots) of `haylen.storage` |
| Caches, logs, replays and exported data. | Plain files of the storage folder. | [Files](../lua-api/storage.md#files) of `haylen.storage`, or the `fs` module of Varn |
| The screen the player was on when the system ended the app. | The resume state of the storage folder. | [Resume state](../lua-api/storage.md#resume-state) of `haylen.storage` |
| What other apps of the developer and the extensions of the app read, such as the text of a widget. | The folder of an app group. | [`storage.shared`](../lua-api/storage.md#storagesharedgroup) |

Every app has a storage folder of its own, named after the `identifier` of its `haylen.json`, in the place that each platform gives apps for their data. The [storage folder](../lua-api/storage.md#the-storage-folder) section lists that place on every platform. Two apps never share a folder, and an app without an identifier gets one that the tooling or the engine makes from where the app runs, so its files stay apart too.

## Files

The file functions take paths relative to the storage folder, such as `'cache/map.json'`, and refuse a path that would leave it. A write never changes a file in place. It writes a temporary file beside it and then moves that file over the old one, so a crash in the middle of a write leaves the old content and never half of the new one. Missing folders appear on their own.

Text and JSON are the two forms. A text is any Lua string, binary bytes included. A JSON file holds a Lua value that the module converts on the way in and out, by the rules of [JSON values](../lua-api/storage.md#json-values). Those rules raise an error at the moment of the write for a value that JSON cannot hold, such as a function or a `Vec2`, so a broken value never reaches the disk and spoils a later read.

```lua
local storage = require('haylen.storage')

local stats = {runs = 0, bestTime = nil}
if storage.exists('stats.json') then
    stats = storage.readJson('stats.json')
end

stats.runs = stats.runs + 1
storage.writeJson('stats.json', stats)
storage.writeText('logs/last-run.txt', 'Run ' .. stats.runs .. ' finished.')
print(#storage.list('logs') .. ' log files.')
```

### Files as assets

The address `storage://` with the path of a file names that file wherever the engine takes the path of an asset. So a photo that the app downloaded loads with `assets.loadAsync('storage://photos/7.png')`, and a podcast streams with `assets.loadAsync('storage://podcasts/12.mp3', 'sound', {stream = true})`. A file that names others beside it, such as a level that the app downloaded with its tilesets, finds them in the same folder of the storage. The engine reads such a file in ranges, so a file of any size plays in little memory. Plugins of every language read the same addresses through `haylen.io.Files`.

What reads a file keeps the file that it opened:

- **The app writes the file again.** The write puts a whole new file in its place, and the old bytes stay for whoever reads them. A sound plays its old file to the end, and the next load reads the new one, once nothing holds the old sound.
- **The app removes the file.** The sound that streams from it still plays to its end, and the disk frees the room after that.
- **Something else writes into the file itself**, such as `fs.writeFile` of the module `fs`. The reader then meets the new bytes, and a file that became shorter ends the voice with the error `The storage file "<path>" became shorter while it was read. Write it through "haylen.storage", which puts a whole new file in its place and leaves the one that is read as it was.`.

Two cases bring the whole file into memory. A page keeps every file of its storage in memory while it runs and copies the changes to the database of the browser, so a read in ranges there never waits, and a large library belongs on the server of the app instead. And a storage with a [codec](#encoding-the-files) decodes a file whole, since only the codec knows how its bytes lie, so the sound or the video then streams from memory.

### Frame thread or I/O pool

Every file and slot function comes in two forms. The plain form, such as `storage.readJson`, works on the frame thread and returns when the disk is done. It suits small files read at a calm moment, such as the start of a scene. The form with the suffix `Async`, such as `storage.readJsonAsync`, does the same work on the I/O pool, a set of threads for slow input and output, and returns a promise at once. Use it for large files and for saves in the middle of play, so the frame never waits for the disk.

The calls on the I/O pool run one at a time in the order they started, so a read that starts after a write always sees it. The [calls on the I/O pool](../lua-api/storage.md#calls-on-the-io-pool) section says how their failures reach the app, and the [Lua guide](lua.md#asynchronous-code) explains tasks and promises.

```lua
local async = require('async')
local storage = require('haylen.storage')

local level = {seed = 9, tiles = {}}
for index = 1, 4096 do
    level.tiles[index] = index % 7
end

async.spawn(function()
    local written, failure = storage.writeJsonAsync('cache/level-9.json', level):await()
    if not written then
        print('The cache was not written: ' .. failure)
        return
    end
    local copy = storage.readJsonAsync('cache/level-9.json'):await()
    print(#copy.tiles) -- 4096
end)
```

For streaming, for folders of their own and for very large files, the `fs` module of Varn reads and writes the same folder from the path that [`storage.root`](../lua-api/storage.md#storageroot) returns. The [disk access](lua.md#disk-access) section of the Lua guide compares the two modules.

## Save slots

A save slot keeps one save of the player under a name, such as `'slot-1'` or `'autosave'`. It holds the data, which is any JSON value, and a small summary, such as the day, the place or the play time. A load menu reads only the summaries through [`storage.listSlots`](../lua-api/storage.md#storagelistslots), newest first, and reads the data of one slot only when the player picks it.

```lua
local storage = require('haylen.storage')

local game = {day = 12, place = 'Lighthouse', inventory = {'lamp', 'rope'}}
storage.writeSlot('slot-2', game, {summary = {day = game.day, place = game.place}})

for _, info in ipairs(storage.listSlots()) do
    if info.damaged then
        print(info.slot .. ': this save is damaged.')
    else
        local date = os.date('%Y-%m-%d %H:%M', info.savedAt)
        print(string.format('%s: day %d at the %s, saved %s.', info.slot, info.summary.day, info.summary.place, date))
    end
end

local loaded = storage.readSlot('slot-2')
print(loaded and loaded.inventory[1]) -- lamp
```

A slot is safer than a plain file in three ways. Each write reaches the disk before and after the new file replaces the old one, so a crash, a forced quit or a dead battery leaves the old save or the new one. Each write keeps the file before it as a backup, so when a damaged disk spoils a slot, a read takes the backup and [`storage.slotInfo`](../lua-api/storage.md#storageslotinfoslot) reports `recovered`. And each slot carries a checksum, so damage is found instead of read as data. A slot whose backup is damaged too stays in the list with its name and `damaged`, and only reading it raises an error. The section [how a slot is kept](../lua-api/storage.md#how-a-slot-is-kept) tells the details.

An autosave usually writes on the I/O pool at intervals and at the moments that matter, such as the end of a level or the event `appBackground`. Give its timer an `owner`, so it stops with the scene that runs the game.

```lua
local events = require('haylen.events')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')

local game = storage.readSlot('autosave') or {day = 1, coins = 0}

local function save()
    storage.writeSlotAsync('autosave', game, {summary = {day = game.day}})
end

scene.push({
    enter = function(self)
        timer.every(120, save, {owner = self})
        events.on('appBackground', save, {owner = self})
    end,
    finishDay = function(self)
        game.day = game.day + 1
        save()
    end,
})
```

## Versions and migrations

An update of the app often changes the shape of its saves, such as a field that splits in two or a list that becomes a table. The save version tells which shape a slot holds. The app declares its version with [`storage.setSaveVersion`](../lua-api/storage.md#storagesetsaveversionversion), every write stamps it, and a read of an older slot runs the migrations from its version up to the current one before it returns the data.

A migration turns the data of one version into the data of the next one, so each update adds one small step and never rewrites the steps before it. A slot saved three versions ago passes through the three steps in order. Register the migrations once, before the first read, such as in an autoload.

```lua
local storage = require('haylen.storage')

storage.setSaveVersion(3)

-- Version 2 keeps the coins in a wallet.
storage.addMigration(1, function(data)
    data.wallet = {coins = data.coins or 0, gems = 0}
    data.coins = nil
    return data
end)

-- Version 3 counts the days from 1 instead of 0.
storage.addMigration(2, function(data)
    data.day = data.day + 1
    return data
end)

local game = storage.readSlot('autosave')
if game then
    print('Day ' .. game.day .. ' with ' .. game.wallet.coins .. ' coins.')
end
```

A slot that a newer version of the app wrote fails every read, write and import with the code `newerVersion` instead of losing what the newer version knows, which matters when a player keeps an old version on one device. The app tells the player to update it, and only `removeSlot` frees such a slot. A version with no migration that leads on raises an error too, so a forgotten step shows in the first test instead of in the hands of players.

## Copies on other devices

A player who plays on a phone and a tablet expects one progress. The engine does not upload anything itself, because every store and service has its own cloud. A plugin adds a save backend instead, a store of slots outside the device, to the service `haylen.storage.SaveBackends` of the [plugin contract](../tools/contract.md) under a name with its id in front, such as `game-services.saves`. The backend is an object of the interface `haylen.storage.SaveBackend`, which uploads, downloads, removes and lists slots by their names and answers each call once through its callback. A call that fails answers its sentence in `message` and, for a failure that apps tell apart, a code of the plugin or of the contract in `code`, such as `denied` for a player who is not signed in, which the app receives as the code of the failure. The app then moves its slots by that name, without knowing which cloud keeps them.

| Lua | C++ | What it does |
| --- | --- | --- |
| [`storage.pushSlotAsync`](../lua-api/storage.md#storagepushslotasyncbackend-slot-options) | `CloudSaves::push` | Uploads the slot of the device when it goes on from the copy of the backend, and answers how the two copies stand. |
| [`storage.pullSlotAsync`](../lua-api/storage.md#storagepullslotasyncbackend-slot-options) | `CloudSaves::pull` | Downloads the slot, takes it when it goes on from the slot of the device, and answers how the two copies stand. |
| [`storage.resolveSlotAsync`](../lua-api/storage.md#storageresolveslotasyncbackend-slot-answer-choice-options) | `CloudSaves::resolve` | Settles a conflict by the choice of the player. |
| [`storage.readRemoteSlotAsync`](../lua-api/storage.md#storagereadremoteslotasyncbackend-slot-options) | `CloudSaves::readRemote` | Reads the data of the slot in the backend and changes nothing. |
| [`storage.listRemoteSlotsAsync`](../lua-api/storage.md#storagelistremoteslotsasyncbackend-options) | `CloudSaves::listRemote` | Answers the slots of the backend with their summaries. |
| [`storage.removeRemoteSlotAsync`](../lua-api/storage.md#storageremoveremoteslotasyncbackend-slot-options) | `CloudSaves::removeRemote` | Removes the slot from the backend and keeps the slot of the device. |

The bytes that travel are the slot as it is stored, with its checksum, which [`storage.exportSlot`](../lua-api/storage.md#storageexportslotslot) returns and [`storage.importSlot`](../lua-api/storage.md#storageimportslotslot-bytes-options) takes, so a plugin that offers no backend still carries a slot through them. The event `saveSlotWritten` of the [events](../lua-api/storage.md#events) section tells the app when a slot changed and should go up. A copy that a newer version of the app wrote fails every call with the code `newerVersion` and stays where it is, since this version could not read it, and only `removeRemoteSlotAsync` takes it away. A backend that leaves its registry before it answers fails the call, and every answer reaches the frame thread.

### Two devices that both played

A phone and a tablet are both offline, and the player plays on both. Now there are two saves, and neither is the right one for the engine to throw away. The number of writes or the time of a save says nothing about it, since a short visit may write more often than a long evening.

So the engine looks at where a slot comes from. Each write gets a random id. When a copy leaves a device, or comes to one, the slot notes the id of that copy, and every later write keeps the notes. A copy that knows the id of the other one goes on from it and takes its place without asking. When neither knows the other, both devices played, and the answer is the state `conflict`. The slot keeps the last 64 ids. A device that missed more copies than that gets a question instead of a guess.

| State | What happened | What the game does |
| --- | --- | --- |
| `stored` | The backend took the slot of the device. | Nothing. |
| `replaced` | The device took the slot of the backend. | Loads the slot again. |
| `unchanged` | The two copies are the same, or the device is ahead in a pull. | Nothing. |
| `behind` | A push found a slot that goes on from the one of the device. | Pulls. |
| `conflict` | Both devices played. | Asks the player. |

A conflict changes nothing on either side and is no failure, so a game that does nothing loses nothing, and the log reminds the developer once for each slot. The answer holds both copies with their summaries, so the game shows them side by side, and the choice of the player settles the conflict: the slot of the device stays, the one of the cloud replaces it, or merged data replaces both. The result is a write of its own with a new id. It goes on from both copies, so the other device takes it with its next pull and asks nothing. When the player chooses on both devices before they meet again, and chooses differently, the two results know nothing of each other, so the game asks once more and nothing is lost. The reference of [`storage.resolveSlotAsync`](../lua-api/storage.md#storageresolveslotasyncbackend-slot-answer-choice-options) has an example of each choice.

### Choosing a backend

The best backend compares and stores in one step. It names each content of a slot, such as with the ETag of a web store, and takes an upload only while it still holds the content that the engine compared. Then two devices that push in the same moment never write over each other: the later one gets a conflict.

Some stores cannot do that. The engine then downloads the copy, compares it and uploads in a second step. When another device pushes between these two steps, its copy in the cloud is gone. No progress is lost as long as that device still has its own slot, because its next push or pull tells the conflict. It is lost when the player removes the app or loses the device before that. So prefer a backend that compares in one step for a game whose player changes devices often. The documentation of the plugin that adds the backend says which kind it is.

```lua
local async = require('async')
local events = require('haylen.events')
local storage = require('haylen.storage')

events.on('saveSlotWritten', function(info)
    async.spawn(function()
        local answer = storage.pushSlotAsync('game-services.saves', info.slot):await()
        if answer and answer.state == 'conflict' then
            print('Another device saved ' .. info.slot .. ' too. Ask the player which one to keep.')
        end
    end)
end)

async.spawn(function()
    local answer = storage.pullSlotAsync('game-services.saves', 'autosave'):await()
    if answer and answer.state == 'replaced' then
        print('The autosave came from another device.')
    end
end)
```

A C++ app reaches the same calls through `StoragePlugin::getCloudSaves`, whose answers come as a [`core::Result`](architecture.md#results-and-failures) on the frame thread.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/StoragePlugin.hpp"

void pullAutosave(haylen::core::Engine& engine) {
    haylen::storage::CloudSaves& cloud = engine.getService<haylen::storage::StoragePlugin>().getCloudSaves();
    cloud.pull("game-services.saves", "autosave", [](const haylen::core::Result<haylen::storage::CloudSaves::Synced>& pulled) {
        if (!pulled.isOk()) {
            haylen::core::Log::warning("{}", pulled.getFailure().message);
        } else if (pulled.getValue().state == haylen::storage::SaveSlots::SyncState::Conflict) {
            haylen::core::Log::info("Both devices played. Ask the player which save to keep.");
        }
    });
}
```

A plugin of any language moves the slots of the app through the service `haylen.storage.CloudSaves` of the plugin contract, whose functions `push`, `pull`, `resolve`, `readRemote`, `list` and `remove` answer through their callbacks. So a plugin with a button that syncs works with whatever backend the app has.

```cpp
const auto cloud = engine.getClient<haylen::storage::CloudSavesClient>();
// clang-format off
cloud.pull("game-services.saves", "autosave", owner, haylen::core::ContractCallback::make<haylen::storage::CloudSavesClient::Synced>([](const haylen::storage::CloudSavesClient::Synced& answer) {
    if (!answer.code.empty()) {
        haylen::core::Log::warning("{}", answer.message);
    }
}));
// clang-format on
```

## When data is durable

A write on most platforms is on the disk when it returns. A browser is different: the files of a page live in memory and reach IndexedDB only when the engine copies them there. [`storage.flush`](../lua-api/storage.md#storageflush) makes that copy, and every write of a save slot does it by itself. On the other platforms a flush returns at once, so calling it after an important save costs nothing where it is not needed.

A write that the system refuses keeps the previous content of the file and says why: `diskFull`, `permissionDenied` or `folderNotFound`. A script reads the reason from the `code` of the failure, as [failures of a write](../lua-api/storage.md#failures-of-a-write) describes, and C++ code from `getReason` of `haylen::storage::WriteError`, which every write of `UserStorage`, `SaveSlots` and `Preferences` throws. A plugin finds it in the code of the answer.

On macOS, Linux, iOS and Android only the user of the app reads and writes the files that the storage writes, with the mode `0600`, since saves and preferences are private and other people may use the same computer. A file that a program of another user reads, such as the log of a [dedicated server](../network/dedicated-server.md) that a monitor collects, is a file of the module `fs`, which writes it with the usual rights of the system.

When the app goes to the background, after the listeners of `appBackground` ran, the engine queues the write of the changed preferences and of the resume state on the I/O pool, behind what the app queued there, and commits them, so what those listeners save is durable too and the frame thread never waits for the disk. A mobile system may end an app in the background without a word, which makes `appBackground` the last safe moment to save. iOS and the other platforms that suspend apps in the background give an app a short time to finish its work, which the engine asks for through the service `haylen.platform.BackgroundHolds` while those writes run. On iOS, iPadOS, tvOS, visionOS and Mac Catalyst, that time is one background task of `UIApplication`, which lasts while any hold lasts, and when UIKit ends that time first, every hold hears it before the task ends. On Android, from Android 12 on, that time is one expedited job of the engine, which lasts while any hold lasts, and the end of that job is the end of the time, as the [lifecycle guide](lifecycle.md#frames-while-the-app-is-away) describes. A Mac and the desktops keep every app running in the background, so their writes need no hold. When the system ends that time first, the log names the writes that had not finished, which finish when the app runs again. The [lifecycle guide](lifecycle.md#app-states) describes what happens on each platform, and how a page that the browser hides or freezes saves.

On the web, the user data of a site belongs to one tab at a time. A second tab still runs the app as if it had no saves yet, but every write fails with the code `unavailable`, as [a tab without its user data](../lua-api/storage.md#a-tab-without-its-user-data) describes, so no lost save looks kept. An app asks `storage.refusal()` as it starts, tells the player that nothing is saved there and goes on without writing. C++ code asks `isAvailable` and `getRefusal` of `UserStorage`, whose writes throw `haylen::storage::UnavailableError`.

## App groups

An app group is a folder that several apps of one developer and their extensions share, such as a notes app and the widget that shows its last note. Each app lists the groups it shares in `storage.appGroups` of its [`haylen.json`](../reference/haylen-json.md#storage), and `storage.shared(group)` returns an object with the file functions of the module for the folder of the group. A group that the list leaves out fails on every platform, so a mistake shows on the desktop before it reaches a device.

```json
{
    "identifier": "com.example.notes",
    "storage": {"appGroups": ["group.com.example.notes"]}
}
```

```lua
local storage = require('haylen.storage')

local shared = storage.shared('group.com.example.notes')
shared:writeJson('widget/today.json', {title = 'Buy bread', done = false})
```

macOS keeps the app groups from an app that no development team signed. The call then fails with the code `unsupported`, whose `data.missing` lists what the project lacks, as the [requirements](../platform/plugins.md#requirements) of plugins do. So an app that also runs without a team asks before it relies on the group:

```lua
local storage = require('haylen.storage')

local opened, shared = pcall(storage.shared, 'group.com.example.notes')
if not opened and shared.code == 'unsupported' then
    print(shared.message, shared.data.missing[1].name)
end
```

In C++, the same failure is a `storage::SharedStorageError` of `StoragePlugin::getSharedStorage`.

Each platform keeps the files of a group in its own place, which the service `haylen.storage.SharedContainer` of the runtime answers.

| Platform | Folder of a group | Who shares it |
| --- | --- | --- |
| Apple platforms | The container of the application group, or its folder `Library/Caches` on tvOS, which the system answers for a group of `com.apple.security.application-groups` of the entitlements. The Apple backend adds the groups of `storage.appGroups` there, and an app extension of a plugin lists the same groups in its own entitlements. | The apps and the extensions whose entitlements and signing profiles hold the group. A Mac app needs the [signature of a team](../tools/distribution.md#signing-on-this-mac) for a group. |
| Android | The folder `app_groups/<group>` beside the files of the app, the folder of `Context.getDir("groups")`. | The app with its own widgets, services and other components, since Android shares no private files between apps. |
| Windows | The folder `AppGroups\<group>` of `%LOCALAPPDATA%`. | Every app of the user that lists the group. |
| Linux | The folder `app-groups/<group>` of the data folder of the user, `$XDG_DATA_HOME` or `~/.local/share`. | Every app of the user that lists the group. |
| Web | A database of IndexedDB in the folder `/groups/<group>`, which the page loads before the app starts under a lock of the Web Locks API, as it loads the user data. | The apps of the site that list the group, one tab at a time. |

An Apple TV lets an app write only into the caches of a group, and the simulator of tvOS, which allows every folder, shows nothing of it. The system may delete those files while no app of the group runs, as it may delete the [user data](../lua-api/storage.md) of an app of tvOS. So keep there only what the app writes again by itself, such as the titles that an extension shows, write it at every start, and keep what the person made on a server or in the saves that a plugin of the cloud carries. An extension of tvOS reads the same folder, `Library/Caches` of what `containerURLForSecurityApplicationGroupIdentifier` answers.

A group writes and commits its files like the storage folder of the app, and the storage plugin commits them too when the app goes to the background and when it stops. In C++, `StoragePlugin::getSharedStorage(group)` returns the `storage::UserStorage` of a group, and plugins of every language read the folder of a group through `haylen.storage.SharedContainer`.

```cpp
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/storage/StoragePlugin.hpp"

namespace haylen::app {

class Widget final {
  public:
    static void publish(core::Engine& engine, const std::string& title) {
        storage::UserStorage& shared = engine.getService<storage::StoragePlugin>().getSharedStorage("group.com.example.notes");
        shared.writeText("widget/title.txt", title);
    }
};

}
```

## The resume state

Phones and tablets end apps in the background to free memory. The player who comes back sees the app start from scratch, unless the app brings back what they saw. The resume state does that. The app keeps a small value with [`storage.setResumeState`](../lua-api/storage.md#storagesetresumestatevalue) whenever what the player would want back changes, such as the screen, the tab or the open item. The engine writes it only when the app goes to the background and removes it when the app comes back or quits normally, and a restart, such as one after a change of the code in development, keeps it.

So at the next start, [`storage.resumeState`](../lua-api/storage.md#storageresumestate) returns a value only when the system ended the app, and nothing after a normal quit. It also returns how long ago the app went to the background, and the app decides whether the state is still worth bringing back. A player who left a shop open a week ago probably wants the menu instead.

```lua
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local Inventory = require('scenes.inventory')
local Title = require('scenes.title')

local function openInventory(page)
    scene.replace(Inventory(page))
    storage.setResumeState({screen = 'inventory', page = page})
end

local saved, age = storage.resumeState()
if saved and saved.screen == 'inventory' and age < 1800 then
    openInventory(saved.page)
else
    scene.push(Title())
    storage.setResumeState({screen = 'title'})
end
```

The resume state is not a save. It brings back a place, never progress, so the progress still goes into a slot. An app whose screens live in the navigation of `haylen.ui` gets this for its screens from the router, which keeps the locations of the navigation in the same way, as the [navigation guide](../ui/navigation.md) explains. The [lifecycle guide](lifecycle.md) lists `appStarted` with the resume state among the moments of the app.

## From C++

The context `haylen::storage` holds the same parts for C++ apps and plugins. `storage::UserStorage` is the storage folder with atomic reads and writes, which `core::Engine::getStorage` returns. The storage plugin, `storage::StoragePlugin`, owns the `storage::SaveSlots`, the `storage::Preferences`, the sections of the settings and the resume store of the app, which keeps each of its sections in a `storage::ResumeState`. The Lua module is a thin layer over these classes, so a C++ app and a Lua app read and write the same files.

Every operation of the user storage and of the save slots has a form with the suffix `Async`, such as `UserStorage::writeJsonAsync` and `SaveSlots::writeAsync`, and `Preferences` and `ResumeState` have `saveAsync`. It runs on the I/O pool, one operation at a time in the order they were queued, and hands its answer to a function on the frame thread: a [`core::Result`](architecture.md#results-and-failures) with the value or the failure. A durable operation, such as the write of a slot, commits the user storage on the I/O pool before it answers. The last argument is an owner, whose end drops the answer that did not arrive. The operation still runs, so a save that a scene asks for in its `exit` reaches the disk. Every Lua function with the suffix `Async` is this C++ call with a promise around it.

```cpp
#include <tuple>

#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/StoragePlugin.hpp"

namespace haylen::app {

class Progress final {
  public:
    void saveDay(core::Engine& engine, int day) {
        storage::SaveSlots& slots = engine.getService<storage::StoragePlugin>().getSaveSlots();
        // clang-format off
        std::ignore = slots.writeAsync("autosave", {{"day", day}}, {{"day", day}}, [](const core::Result<storage::SaveSlots::Info>& result) {
            if (!result.isOk()) {
                core::Log::error("The autosave failed: {}", result.getFailure().message);
            }
        }, lifetimes.getLifetime());
        // clang-format on
    }

  private:
    core::LifetimeSource lifetimes;
};

}
```

### Settings of the subsystems

The settings that the person changes in the engine, such as the volume of each audio bus, the fullscreen of the window and the bindings of the actions, live in the preferences under the one key `haylen`, which no app uses for a value of its own, with one section for each subsystem: `haylen.audio`, `haylen.window` and `haylen.input`. Each subsystem adds its section to the service `haylen.storage.SettingsSections` and turns its state into JSON and back itself, so the storage knows none of them, and a plugin of any language adds its own settings the same way, under a key named after its id, such as `haylen.maps`. A section of C++ is a `storage::JsonSettingsSection`, whose capture and apply work on JSON values, and a plugin of another language implements the interface `haylen.storage.SettingsSection` with JSON text. The sections reach the preferences through the service `haylen.storage.Preferences` that the app resolves, so a plugin that provides or wraps it, such as a store in the cloud, keeps these settings too. [`preferences.capture`](../lua-api/preferences.md) and [`preferences.apply`](../lua-api/preferences.md) run every section.

```cpp
#include <optional>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"

namespace haylen::app {

class CameraPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("camera-settings");
        definition.setName("Camera settings");
        definition.require(storage::SettingsSectionsClient::kName, sectionsObject);
    }

    void start(core::Engine&) override {
        // clang-format off
        settings.emplace("camera", [this](core::Json stored) {
            stored["fieldOfView"] = fieldOfView;
            return stored;
        }, [this](const core::Json& stored) {
            const core::Json value = storage::JsonSettingsSection::readField(stored, "camera", "fieldOfView", core::Json::value_t::number_float);
            if (!value.is_null()) {
                fieldOfView = value.get<double>();
            }
        });
        // clang-format on
        settings->add(storage::SettingsSectionsClient(sectionsObject), getOwner());
    }

    void stop(core::Engine&) override {
        settings.reset();
    }

  private:
    HaylenObject sectionsObject{};
    std::optional<storage::JsonSettingsSection> settings;
    double fieldOfView = 60.0;
};

}
```

### Services of the contract

Plugins of every language reach the storage through the services of the [plugin contract](../tools/contract.md), whose C++ clients the engine generates. A C++ plugin or app takes a client with `core::Engine::getClient`, which throws when no plugin provides the service.

| Service | What it does |
| --- | --- |
| `haylen.storage.Files` | Reads, writes, removes and lists the files of the storage folder as bytes. Each call runs on the I/O pool in the order of the calls and answers through its callback on the frame thread, unless its owner ended first. A write with `durable` reaches the disk before it answers, as [When data is durable](#when-data-is-durable) describes. |
| `haylen.storage.SaveSlots` | Writes, reads, removes and lists the [save slots](#save-slots) that the scripts use too, with the data and the summary as JSON text. A read answers with the data brought to the save version of the app by its migrations. The functions `exportSlot` and `importSlot` hand a slot over as bytes, for a plugin that shares a save or moves it. |
| `haylen.storage.CloudSaves` | Pushes, pulls, reads, lists and removes the save slots and settles their conflicts in the backends of `haylen.storage.SaveBackends`, as [Copies on other devices](#copies-on-other-devices) describes. |
| `haylen.storage.FileCodec` | Changes how the bytes of every file of the storage folder reach the disk, as [Encoding the files](#encoding-the-files) describes. No plugin of the engine provides it. |
| `haylen.storage.Preferences` | Reads, writes, finds and removes a preference by its key, with the value as JSON text, returns every preference, clears them, tells whether changes wait for the disk and saves or loads them at once. A preference that is missing reads as `null`, and text that is not JSON fails with `invalid`. The module `haylen.preferences` reads and writes every preference through this service, so a plugin that provides it, and that the app chooses, keeps every preference of the scripts. |
| `haylen.storage.SettingsSections` | Adds a section of the settings, an object of the interface `haylen.storage.SettingsSection` with its `capture` and `apply`, under a key of the preferences and an owner, and captures or applies every section. The section ends with its owner or with `remove`, and it runs with the sections of the subsystems of the engine. |
| `haylen.storage.ResumeStore` | Keeps the resume state of a named section, such as `app`, which `storage.setResumeState` keeps, and `navigation`, which the router of `haylen.ui` keeps, and returns what the run before left with its age. The built-in store writes each section to `resume/<section>.json` of the storage folder. |
| `haylen.storage.SaveBackends` | Adds a save backend, an object of the interface `haylen.storage.SaveBackend`, under a name with the id of its plugin in front and an owner, and finds one by its name, as [Copies on other devices](#copies-on-other-devices) describes. |
| `haylen.storage.SharedContainer` | Answers the folder of an app group, which the runtime of every platform provides as [App groups](#app-groups) describes, or `denied` with the sentence of what the app lacks. Its `getAccess` tells beforehand whether the project of the app has what the platform asks for a group, with the list of what is missing. |

A plugin replaces the resume store when it provides `haylen.storage.ResumeStore` and the app chooses it, such as one that keeps the state in the storage of a platform. The scripts and the navigation then keep their state there, and the storage folder holds no file of it.

```cpp
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Application.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"

namespace haylen::app {

class CloudResume final : public storage::ResumeStoreProvider, public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("cloud-resume");
        definition.setName("Cloud resume");
        definition.provide(storage::ResumeStoreClient::kName, getObject());
    }

    void keep(std::string_view section, std::string_view value) override {
        // The platform keeps the text of the section.
    }

    [[nodiscard]] storage::ResumeStoreClient::Restored getRestored(std::string_view section) override {
        return {.value = restored, .age = 0.0};
    }

  private:
    std::string restored;
};

class Game final : public core::Application {
  public:
    void configurePlugins(core::PluginSet& plugins) override {
        plugins.add(std::make_unique<CloudResume>());
        plugins.choose(storage::ResumeStoreClient::kName, "cloud-resume");
    }

    void start(core::Engine& engine) override;
};

}
```

### Encoding the files

A plugin that provides `haylen.storage.FileCodec` changes how the files of the app reach the disk, such as one that encrypts the saves of a competitive game. The storage hands `encode` the bytes of every file that it writes, the save slots, the preferences and the resume state among them, and hands `decode` the bytes of every file that it reads. Both write their answer into a sink in one or more chunks and run on any thread, also for several files at once. The file is replaced only once `encode` succeeded, and a read fails with the sentence of `decode`, such as for a file that somebody changed. The error of `decode` decides what the storage makes of the file:

- The error `invalid` says that the bytes are damaged, such as a file that somebody changed. A [save slot](#save-slots) then takes its backup, the preferences start empty, and the log shows the sentence of `decode`.
- Every other error, such as `failed`, says that the codec cannot read now, such as before the first unlock of the device hands it its key. The read fails, a write of the slot fails too, and the file stays as it is. Preferences that could not be read as the app started begin with defaults, and a save reads their file again first and adds what changed to it.

The codec also keeps these rules:

- An app that starts to use a codec finds the files of before, so the codec puts a mark in front of what it writes and `decode` returns the files without it as they came.
- The files of an [app group](#app-groups) stay as they are, since other apps read them, and so do the files that a script writes itself through the module `fs`.
- A save slot that goes to a [save backend](#copies-on-other-devices) travels decoded, so another device reads it with a key of its own.

<!-- example
struct Cipher {
    std::vector<std::byte> seal(std::string_view path, std::span<const std::byte> bytes);
    std::vector<std::byte> open(std::string_view path, std::span<const std::byte> bytes);
    bool isSealed(std::span<const std::byte> bytes);
    bool isIntact(std::string_view path, std::span<const std::byte> bytes);
};
-->
```cpp
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/storage/FileCodecClient.hpp"
#include "haylen/storage/FileCodecProvider.hpp"

namespace studio_vault_plugin {

class Vault final : public haylen::core::Plugin, public haylen::storage::FileCodecProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("studio-vault");
        definition.provide(haylen::storage::FileCodecClient::kName, FileCodecProvider::getObject());
    }

    void encode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) override {
        write(cipher.seal(path, bytes), output);
    }

    void decode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) override {
        if (!cipher.isSealed(bytes)) {
            write(bytes, output);
            return;
        }

        if (!cipher.isIntact(path, bytes)) {
            throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "Somebody changed the file.");
        }

        write(cipher.open(path, bytes), output);
    }

  private:
    static void write(std::span<const std::byte> bytes, HaylenSink output) {
        const HaylenStorageFileCodecChunk chunk = haylen::storage::FileCodecClient::Chunk::toC({.bytes = bytes});
        output.write(output.user, &chunk);
    }

    Cipher cipher;
};

} // namespace studio_vault_plugin
```
