# 📖 `haylen.storage`

The module `haylen.storage` reads and writes the private files of the player, such as caches, exported data and logs. It also keeps named save slots for the progress of the app. Its resume state brings the player back where they were after the system ended the app. Use it whenever the app keeps data between sessions. Choices of the player, such as the volume or the controls, belong in [`haylen.preferences`](preferences.md) instead. The [Lua guide](../core/lua.md#disk-access) explains when to use this module and when the `fs` module of Varn. The [storage guide](../core/storage.md) explains what goes where and how saves stay safe.

```lua
local storage = require('haylen.storage')
```

## Functions

### The storage folder

Every app gets its own folder, named after the `identifier` in `haylen.json`, so two apps never see each other's files.

| Platform | Folder |
| --- | --- |
| Windows | `%APPDATA%\<identifier>`, in the roaming application data of the user. |
| macOS, iOS, iPadOS and Mac Catalyst | `Application Support/<identifier>` in the user domain. |
| tvOS | `Caches/<identifier>`. tvOS gives apps no permanent local folder, so the system may clear this one. |
| Linux | `$XDG_DATA_HOME/<identifier>`, or `~/.local/share/<identifier>` when the variable is not set. |
| Android | `<identifier>` inside the internal data folder of the app. |
| Web | `/persistent/<identifier>/<identifier>` on a site that `haylen app build` makes, in the IndexedDB database `/persistent/<identifier>` of the app, so two apps of one domain keep theirs apart. A page of your own names the database with [`storageNamespace`](../tools/build.md#page-setup). |

#### Paths

Every path is relative to the storage folder, such as `'data/progress.json'`. Slashes and backslashes both separate folders, `.` segments are ignored and `..` may only go back inside the folder.

- An absolute path, such as `'/etc/hosts'` or `'C:/data'`, raises `The path "<path>" must be relative.`.
- A path that leaves the folder, such as `'../other.txt'`, raises `The path "<path>" must stay inside its root folder.`.
- An empty path raises `A storage path cannot be empty.`.
- A path with the `.tmp` extension raises `The storage path "<path>" ends with ".tmp", which the storage keeps for the temporary files of its writes.`.

#### Addresses

Every function that takes the path of an asset takes the address of a file of the storage too: `storage://` followed by its path, such as `'storage://photos/7.png'`. So images, sounds, videos, fonts and JSON files that the app keeps load through [`haylen.assets`](assets.md) like the files of its package, and a long sound or a video streams from the disk in small parts. The files that such a file names beside it, such as the tilesets of a map or the textures of a `.gltf` file, load from the storage too.

```lua
local assets = require('haylen.assets')
local async = require('async')
local audio = require('haylen.audio')

async.spawn(function()
    local episode = assets.loadAsync('storage://podcasts/12.mp3', 'sound', {stream = true}):await()
    if episode then
        audio.play(episode, {bus = 'music'})
    end
end)
```

- An address never leaves the storage folder. A `..` that leaves it or an absolute path raises `The address "<address>" leaves the storage of the app. Name a file by its path inside the storage, such as "storage://podcasts/12.mp3".`, and an escaped slash, such as `%2F`, raises `The address "<address>" holds an escaped slash. Write the path in the storage with plain slashes, such as "storage://podcasts/12.mp3".`.
- A missing file raises `The storage of the app holds no file at the address "<address>".`.
- A link that leads out of the folder raises `The address "<address>" names a link that leads out of the storage of the app. Copy the file into the storage.`.
- A write or a removal never disturbs what already reads the file, which goes on with the bytes it opened, as the [storage guide](../core/storage.md#files-as-assets) explains.
- The files of an [app group](#storagesharedgroup) have no address.

#### Temporary files

Every write goes to a temporary sibling file with the `.tmp` extension first. The storage removes the temporary files that a crash left behind when the app starts, once they are more than an hour old, since a younger one may belong to another app that writes the same folder.

### JSON values

Some functions take a Lua value and keep it as JSON: `storage.writeJson`, the save slots, the resume state and every value of [`haylen.preferences`](preferences.md). They all convert it the same way, and they raise at once for a value that JSON cannot hold. So a bad value never breaks a later save.

- Booleans, numbers and strings stay as they are, and `nil` becomes `null`.
- A table whose keys are exactly the integers from 1 to its length becomes a list.
- Any other table becomes an object. Its number keys become strings, so `{[1] = 'a', [3] = 'c'}` reads back as `{['1'] = 'a', ['3'] = 'c'}`.
- An empty table becomes an empty object, and it reads back as an empty table.
- Tables are read without their metatables, so an instance of a class keeps only its own fields.

These values raise an error:

- Functions, threads and userdata, such as a `Vec2`, raise `A <type> cannot be converted to JSON.`.
- A key that is not a string or a number raises `A <type> key cannot be converted to JSON.`.
- Tables nested deeper than 128 levels raise `Value is nested too deeply to convert to JSON.`. A table that contains itself raises it too.
- A string that is not valid UTF-8 raises `A string that is not valid UTF-8 cannot be converted to JSON.`.
- A key that is not valid UTF-8 raises `A key that is not valid UTF-8 cannot be converted to JSON.`.
- A number that is not finite, such as `0 / 0` or `math.huge`, raises `A number that is not finite cannot be converted to JSON.`.

JSON read back becomes plain Lua values. Objects become tables with string keys, arrays become sequences and `null` becomes `nil`. A document nested deeper than 128 levels raises `JSON value is nested too deeply to push to Lua.`.

### Failures of a write

A write that the system refuses for a reason that the app may act on raises a table `{code, message}`. Its `code` tells the reason, so a game shows `Your device is full.` in its own words. Every function that writes raises it: `storage.writeText`, `storage.writeJson`, `storage.writeSlot`, `storage.importSlot`, the methods of a [`SharedStorage`](#sharedstorage) and [`preferences.save`](preferences.md#preferencessave). The functions whose names end in `Async` reject with the same table as the third value of `await`.

| Code | Meaning |
| --- | --- |
| `diskFull` | The device has no room for the file, or the person has used up their share of it. |
| `permissionDenied` | The system does not let the app write there, such as in a folder without the right to it. On Windows it is also a file that another program holds open. |
| `folderNotFound` | The folder of the file is gone, or the path leads through a file. |
| `unavailable` | The app cannot use its user data, such as in a [tab without its user data](#a-tab-without-its-user-data). |

Every other failure, such as a write over a folder, raises the sentence `The storage file "<path>" could not be written.`, and rejects with the code `failed`. A page of the web learns nothing of a full browser storage from a write, since the browser copies the files after the call, and the console of the browser shows that failure.

```lua
local storage = require('haylen.storage')

local saved, failure = pcall(storage.writeSlot, 'slot-1', {day = 4})
if not saved and type(failure) == 'table' and failure.code == 'diskFull' then
    print('Your device is full. Free some space and save again.')
end
```

### Calls on the I/O pool

The functions without a suffix work on the frame thread. They return once the disk work is done. Small files on local storage take little time, so these functions suit settings, small saves and loads at the start of a scene. A large file or slow storage holds up the frame, and the player sees a hitch.

The functions whose names end in `Async` do the same work on the I/O pool. They return at once with a promise of the `async` module of Varn. Call `:await()` on it inside a task, such as one that `async.spawn` or [`haylen.spawn`](haylen.md#haylenspawnfn-options) starts. It returns the result, or `nil` and the error message. The [Lua guide](../core/lua.md#asynchronous-code) explains tasks and promises.

- Arguments of the wrong type and values that cannot become JSON raise at once.
- Every other failure rejects the promise with the message that the function without `Async` raises. That covers a path that leaves the folder, a bad slot name and a missing file.
- A promise that rejects while nothing awaits it shows the error screen.

The asynchronous calls run one at a time, in the order they started. So a read that starts after a write sees what the write stored. The functions without a suffix do not wait for them. A file that both kinds write at the same time ends up with one of the two contents, never a mix. When the app stops, the calls still waiting run before it quits, so a save started just before the app closes reaches the disk.

Every function whose name ends in `Async` takes an optional table `options` as its last argument, and an unknown option raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A call that its owner or its cancellation gives up rejects with the message `The call "<function>" was cancelled.`, such as `The call "storage.writeSlotAsync" was cancelled.`. A cancellation that was cancelled before the call starts no work. The work that reached the queue still runs to its end, so a write may still complete after the call gave up, and its events still come.

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    storage.writeJsonAsync('cache/world.json', {seed = 42, chunks = {1, 2, 3}})
    local world, failure = storage.readJsonAsync('cache/world.json'):await()
    print(world and #world.chunks or failure) -- 3
end)
```

### Files

#### storage.readText(path)

Returns the whole content of a file as a string. Lua strings hold any bytes, so binary files work too. A missing file raises a table `{code, message}` with the code `notFound` and the message `The storage file "<path>" was not found.`, and a file that cannot be read raises `The storage file "<path>" could not be read.`.

```lua
local storage = require('haylen.storage')

if storage.exists('notes.txt') then
    local notes = storage.readText('notes.txt')
    print('The notes take ' .. #notes .. ' bytes.')
end
```

#### storage.writeText(path, text)

Writes `text` to a file. It replaces any previous content and creates the missing folders. The text goes to a temporary sibling file first, which then replaces the file. So a crash of the app never leaves a half-written file.

A write fails when Windows refuses to replace a file that another program holds open, such as a virus scanner after the file changed. A write that fails leaves the previous content and no temporary file behind. It raises one of the [failures of a write](#failures-of-a-write).

```lua
local storage = require('haylen.storage')

storage.writeText('logs/last-run.txt', 'Finished day 3 with 42 coins.')
```

#### storage.readJson(path)

Reads a JSON file and returns it as plain Lua values, as [JSON values](#json-values) describes. A missing file raises the same error as `storage.readText`. Invalid JSON raises `The file "<path>" is not valid JSON. Check line <line>, column <column>.`, and a number too large to read raises `The file "<path>" holds a number too large to read. Check line <line>, column <column>.`.

```lua
local storage = require('haylen.storage')

local progress = {day = 1, inventory = {}}
if storage.exists('data/progress.json') then
    progress = storage.readJson('data/progress.json')
end
print('Day ' .. progress.day .. '.')
```

#### storage.writeJson(path, value)

Converts `value` to JSON, as [JSON values](#json-values) describes, and writes it with an indentation of two spaces. It writes the file the same safe way as `storage.writeText`.

```lua
local storage = require('haylen.storage')

local player = {x = 320, y = 180}
storage.writeJson('data/progress.json', {
    day = 4,
    inventory = {'wood', 'stone', 'rope'},
    position = {x = player.x, y = player.y},
})
```

#### storage.exists(path)

Returns `true` when `path` names a file. A folder returns `false`.

```lua
local storage = require('haylen.storage')

if not storage.exists('data/progress.json') then
    print('This is the first launch.')
end
```

#### storage.remove(path)

Deletes the file at `path`, or the folder at `path` when it is empty. Returns `true` when it removed something. A missing path or a folder that still holds files returns `false` and removes nothing. A file that the system keeps, such as one that another program holds open on Windows, raises `The storage file "<path>" could not be removed.`.

```lua
local storage = require('haylen.storage')

if storage.remove('data/progress.json') then
    print('The progress was deleted.')
end
```

#### storage.list(folder)

Returns a sorted list with the path of every file inside `folder` and its subfolders. The paths are relative to the storage folder, not to `folder`, so they go straight to the other functions. Leave out `folder` to list every file of the app.

- A missing folder returns an empty table.
- Files with the `.tmp` extension are left out, because writes use them as temporary files.
- A folder that cannot be read raises `The storage folder "<folder>" could not be listed, and the file system reported "<reason>".`. It never returns part of the files.
- Without `folder`, that error is `The user storage could not be listed, and the file system reported "<reason>".`.

```lua
local storage = require('haylen.storage')

storage.writeText('replays/run-1.txt', 'Jump, jump, dash.')
storage.writeText('replays/run-2.txt', 'Dash, jump.')
for _, path in ipairs(storage.list('replays')) do
    print(path) -- replays/run-1.txt, then replays/run-2.txt
end
print(#storage.list() .. ' files in total.')
```

#### storage.flush()

Makes the writes so far durable on platforms that buffer storage. On the web it copies the file system of the page to IndexedDB. Elsewhere the writes are already on the disk, so it returns at once. Call it after you save important data, such as at the end of a level.

The engine also flushes by itself when the app goes to the background. It does so on the I/O pool after the listeners of the `appBackground` event of [`haylen.events`](events.md) have run, behind the calls with `Async` that they started, so what they save is durable too. The [lifecycle guide](../core/lifecycle.md#app-states) explains the background.

```lua
local storage = require('haylen.storage')

local function finishLevel(progress)
    storage.writeJson('data/progress.json', progress)
    storage.flush()
end

finishLevel({day = 5})
```

#### storage.root()

Returns the absolute path of the storage folder, with `/` as the separator. The `fs` module of Varn reads and writes files on the I/O pool, and paths built from the root reach the same files as `haylen.storage`. The paths of `fs` are not kept inside the folder. So build them from the root, and never pass a path that comes from the player.

```lua
local async = require('async')
local fs = require('fs')
local storage = require('haylen.storage')

async.spawn(function()
    local replays = storage.root() .. '/replays'
    fs.mkdir(replays):await()
    fs.writeFile(replays .. '/run-1.bin', string.rep('\0', 1024)):await()
    print(fs.stat(replays .. '/run-1.bin'):await().size) -- 1024
    print(storage.exists('replays/run-1.bin')) -- true
end)
```

#### storage.shared(group)

Returns the [`SharedStorage`](#sharedstorage) of the app group `group`, whose files the app shares with the other apps of its developer and with its extensions, such as a widget that shows what the app wrote. The group must be in `storage.appGroups` of [`haylen.json`](../reference/haylen-json.md#storage), which gives every platform what it needs to hand the app the folder of the group. The function raises at once for a group that the list leaves out or that the platform keeps from the app, such as an Apple app signed without the group. On a Mac, an app that no development team signed fails with the table `{code = 'unsupported', message, data}`, whose `data.missing` lists what the project lacks. On tvOS the system may delete the files of a group while no app of it runs, so keep there only what the app can write again. The [storage guide](../core/storage.md#app-groups) tells where each platform keeps the files of a group.

```lua
local storage = require('haylen.storage')

local shared = storage.shared('group.com.example.notes')
shared:writeJson('widget/today.json', {title = 'Buy bread', done = false})
print(shared:exists('widget/today.json')) -- true
```

### A tab without its user data

On the web, one tab of a site uses the user data of a page at a time, as the [web runtime](../tools/build.md#the-user-data-of-a-tab) describes. In a tab whose user data another tab holds, and in one whose browser does not load it, the app still runs, as if the player opened it for the first time:

- The storage holds no file and no save slot. `storage.exists` and `storage.slotExists` return `false`, `storage.list` and `storage.listSlots` return an empty table, and `storage.readSlot` and `storage.slotInfo` return `nil`.
- [`haylen.preferences`](preferences.md) starts empty and keeps what the app sets until the page closes.
- Everything that needs the user data raises the table `{code, message}` with the code `unavailable`: every write and removal, `storage.flush`, `storage.root`, `preferences.save` and a read of a file. So a save that is lost never looks kept. The functions on the I/O pool reject with the same table.

#### storage.refusal()

Returns that table while the app cannot use its user data, and `nil` while the storage keeps what the app writes. The answer stays the same for the whole run of the app, so an app asks once, tells the player and leaves its saves out. The `message` says why, such as `Another tab of this site uses the storage namespace "com.example.sky", so this page keeps no user data. Close the other tab and load this page again.`. On every platform but the web it returns `nil`.

```lua
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local function save(progress)
    if not storage.refusal() then
        storage.writeSlot('auto', progress)
    end
end

if storage.refusal() then
    ui.showMessage{text = 'Nothing is saved in this tab.', tone = 'warning', indicator = 'icon'}
end

save({day = 4})
```

### Files on the I/O pool

These functions do what the functions of [Files](#files) do, on the I/O pool, as [calls on the I/O pool](#calls-on-the-io-pool) describes.

#### storage.readTextAsync(path, options)

Returns a promise of what `storage.readText` returns. A missing file rejects it with the same failure. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local notes, failure = storage.readTextAsync('notes.txt'):await()
    print(notes or failure)
end)
```

#### storage.readJsonAsync(path, options)

Returns a promise of what `storage.readJson` returns. The file is read and parsed on the I/O pool. A missing file or invalid JSON rejects the promise with the same failure that `storage.readJson` raises. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local world, failure = storage.readJsonAsync('cache/world.json'):await()
    print(world and world.seed or failure)
end)
```

#### storage.writeTextAsync(path, text, options)

Returns a promise that resolves with `true` once `text` replaced the file, with the same safe write as `storage.writeText`. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool). A write that the call gave up may still replace the file.

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local written, failure = storage.writeTextAsync('logs/session.txt', 'The session started.'):await()
    print(written and 'The log was written.' or failure)
end)
```

#### storage.writeJsonAsync(path, value, options)

Returns a promise that resolves with `true` once `value`, converted to JSON with an indentation of two spaces, replaced the file. The value is converted when you call the function, so later changes to the table do not reach the file. Call `storage.flush()` after you await it when the file must survive a crash of a web build. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool). A write that the call gave up may still replace the file.

```lua
local async = require('async')
local storage = require('haylen.storage')

local replay = {frames = {1, 2, 3}}
async.spawn(function()
    storage.writeJsonAsync('replays/last.json', replay):await()
    storage.flush()
end)
```

#### storage.removeAsync(path, options)

Returns a promise of what `storage.remove` returns: `true` when it removed something. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool). A removal that the call gave up may still remove the file.

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local removed = storage.removeAsync('cache/world.json'):await()
    print(removed and 'The cache was cleared.' or 'There was no cache.')
end)
```

#### storage.listAsync(folder, options)

Returns a promise of what `storage.list` returns. Leave out `folder` to list every file of the app. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool). A table in the place of `folder` is the options, as in `storage.listAsync({owner = self})`.

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    for _, path in ipairs(storage.listAsync('cache'):await()) do
        storage.removeAsync(path):await()
    end
end)
```

### Save slots

A save slot keeps the progress of the player under a name, such as `'slot-1'` or `'autosave'`. Each slot also keeps a small summary, such as the day or the place, so a load menu can show every slot without reading all its data.

A slot name has 1 to 64 characters, each one a letter from `a` to `z` or `A` to `Z`, a digit, a dash or an underscore. Any other name raises `The save slot name "<slot>" must use 1 to 64 letters, digits, dashes or underscores.`. Windows and Apple platforms keep files without telling capitals apart, so `Hero` and `hero` are one slot there and two on the others. Write every name in one case. The data and the summary follow the rules of [JSON values](#json-values).

#### How a slot is kept

Each slot is the file `saves/<slot>.json` among the other files of the app, so `storage.list('saves')` lists it too. It holds the data, the summary, the time it was saved, the [save version](#save-versions-and-migrations) of the app, the id of the write with the ids of the copies that it goes on from, and a checksum of the rest.

- Every write keeps the previous file of the slot as its backup, at `saves/<slot>.backup.json`. A damaged file never replaces a sound backup.
- Every write flushes the new file and its folder to the disk before and after it replaces the old file. So a crash, a dead battery or a forced quit leaves the old slot or the new one.
- When a damaged disk or a broken copy spoils the file of a slot, a read uses its backup instead. The field `recovered` of `storage.slotInfo` then reads `true`, and the log shows the warning `The save slot "<slot>" is damaged, and its backup takes its place.`.
- A slot whose file and backup are both damaged raises `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`.
- Every write and every remove reaches the disk at once, including the browser storage of web builds.

Keep your other files out of the `saves` folder. The function `storage.listSlots` reads every file `saves/<name>.json` whose name is a valid slot name. It lists such a file that is not a slot as a damaged one.

#### storage.writeSlot(slot, data, options)

Writes `data` to the slot with the current time, and replaces what the slot held. The optional table `options` takes the key `summary`, the table that a load menu shows without reading the data, empty by default, and any other key raises `Unknown option "<key>".`. A summary that is not a table, or that is a list, raises `A save summary must be a JSON object.`. The engine reports the write with the event [`saveSlotWritten`](#events).

A slot that a newer version of the app wrote stays as it is. The write raises a table with the code `newerVersion`, so an autosave of an older version never replaces a save that it cannot read. Ask the player to update the app, or remove the slot with `storage.removeSlot` to start it over.

```lua
local storage = require('haylen.storage')

local game = {day = 4, wood = 12, inventory = {'axe', 'rope'}, player = {x = 120, y = 88}}
storage.writeSlot('slot-1', game, {summary = {day = game.day, place = 'Beach'}})
```

#### storage.readSlot(slot)

Returns the data of the slot, or `nil` when the slot does not exist. Data of an older save version first runs through the [migrations](#storageaddmigrationfromversion-migration-options) up to the version of the app.

- A slot of a newer version raises the table `{code, message}` with the code `newerVersion` and the message `The save slot "<slot>" has version <version>, which is newer than the version <version> this app reads.`.
- A version that no chain of migrations reaches raises `The save slot "<slot>" has version <version> and no migration reaches version <version>.`.
- A slot without a sound file or backup raises `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`.

```lua
local storage = require('haylen.storage')

local game = storage.readSlot('slot-1')
if game then
    print('Day ' .. game.day .. ' with ' .. game.inventory[1] .. '.')
end
```

#### storage.slotInfo(slot)

Returns a table that describes the slot, or `nil` when the slot does not exist. A slot without a sound file or backup raises `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`.

| Field | Type | Meaning |
| --- | --- | --- |
| `slot` | string | The name of the slot. |
| `savedAt` | integer | When the slot was written, in Unix seconds. |
| `summary` | table | The summary that `storage.writeSlot` received. |
| `version` | integer | The save version of the app that wrote the slot. |
| `id` | string | The id of the write, which no other write has. |
| `recovered` | boolean | `true` when the file of the slot was damaged and these fields come from its backup. |

```lua
local storage = require('haylen.storage')

local info = storage.slotInfo('slot-1')
if info then
    print(info.slot .. ' was saved on day ' .. info.summary.day .. '.')
end
```

#### storage.slotExists(slot)

Returns `true` when the file of the slot exists. It does not check whether the file is sound.

```lua
local storage = require('haylen.storage')

local label = storage.slotExists('autosave') and 'Continue' or 'New game'
print(label)
```

#### storage.removeSlot(slot)

Deletes the slot and its backup. Returns `true`, or `false` when the slot did not exist.

```lua
local storage = require('haylen.storage')

if storage.removeSlot('slot-2') then
    print('Slot 2 was deleted.')
end
```

#### storage.listSlots()

Returns a list with a [`storage.slotInfo`](#storageslotinfoslot) table for every slot, newest first. Slots saved in the same second come in the order of their names. Backups, files in subfolders of `saves`, files that do not end in `.json` and files whose names are not slot names are skipped. A slot without a sound file or backup comes after the others as a table that holds only its name in `slot` and `damaged = true`, so a load menu still shows the other saves and lets the player delete it.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

scene.push({
    enter = function(self)
        self.slots = storage.listSlots()
    end,
    ui = function(self)
        graphics2d.beginScreen()
        for index, info in ipairs(self.slots) do
            local text = info.damaged and 'Damaged' or 'Day ' .. info.summary.day
            graphics2d.drawText(nil, info.slot .. ', ' .. text, 80, 60 + index * 40)
        end
    end,
})
```

#### Autosave example

```lua
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')

local game = storage.readSlot('autosave') or {day = 1, wood = 0}

scene.push({
    enter = function(self)
        -- The timer belongs to the scene, so it stops when the scene ends.
        timer.every(60, function()
            storage.writeSlotAsync('autosave', game, {summary = {day = game.day}})
        end, {owner = self})
    end,
    exit = function(self)
        storage.writeSlot('autosave', game, {summary = {day = game.day}})
    end,
})
```

### Save versions and migrations

An update of the app may change the shape of its data, such as a renamed field. The save version says which shape a slot holds. Every write stamps the version of the app, and every read migrates older data up to it, so an update never strands old saves.

#### storage.setSaveVersion(version)

Sets the save version of the app, a whole number from 1 to 2147483647. A version below 1 raises `A save version is a whole number from 1.`, and a version above 2147483647 raises `bad argument #1 to 'setSaveVersion' (integer out of range)`.

```lua
local storage = require('haylen.storage')

storage.setSaveVersion(3)
```

#### storage.saveVersion()

Returns the save version of the app, which is `1` until `storage.setSaveVersion` changes it.

```lua
local storage = require('haylen.storage')

print('This app writes saves of version ' .. storage.saveVersion() .. '.')
```

#### storage.addMigration(fromVersion, migration, options)

Adds the function that turns the data of version `fromVersion` into the data of the next version, and returns a [`Connection`](signal.md#connection) that removes it. The function stays until its connection is disconnected or the `owner` of the optional table `options` ends, the [default owner](events.md#owners) when it is left out. A second function for the same version answers in place of the first one until it leaves. The function takes the data and returns the new data, and it may not yield. One that returns nothing fails the read with `The migration from version <version> returned nothing for the save slot "<slot>". Return the data of version <version> from its function.`, so a forgotten `return` never looks like a slot that was never saved. A version below 1 raises `A save migration needs a version from 1 and a function.`.

A read of an older slot runs every step in order on the frame thread, also for `storage.readSlotAsync`. The stored slot keeps its old version until the app writes it again. A version that no function takes further raises `The save slot "<slot>" has version <version> and no migration reaches version <version>.`.

```lua
local storage = require('haylen.storage')

storage.setSaveVersion(3)
storage.addMigration(1, function(data)
    data.inventory = data.items
    data.items = nil
    return data
end)
storage.addMigration(2, function(data)
    data.player.stamina = 100
    return data
end)
local game = storage.readSlot('slot-1')
```

### Cloud saves

A cloud save moves slots between the devices of a player. A plugin adds a save backend, a store of slots outside the device such as the cloud saves of a platform, and the app moves its slots there with the [functions of save backends](#save-backends). A plugin that offers no backend can still carry a slot: the app uploads the bytes that `storage.exportSlot` returns and gives downloaded bytes to `storage.importSlot`.

#### storage.exportSlot(slot)

Returns the file of the slot as a string of bytes, as it is stored, or `nil` when the slot does not exist. When the file is damaged, it returns the backup, so a damaged save never replaces a good one in the cloud. A slot without a sound file or backup raises `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`.

```lua
local async = require('async')
local events = require('haylen.events')
local bridge = require('haylen.bridge')
local storage = require('haylen.storage')

local cloud = bridge.plugin('cloud-saves')

-- Every slot that the app writes goes up to the cloud.
events.on('saveSlotWritten', function(info)
    async.spawn(function()
        local bytes = storage.exportSlot(info.slot)
        local _, _, failure = cloud:callAsync('upload', {slot = info.slot, data = bridge.bytes(bytes)}):await()
        if failure then
            print('The upload failed with ' .. failure.code .. '.')
        end
    end)
end)
```

#### storage.importSlot(slot, bytes, options)

Takes `bytes`, which `storage.exportSlot` returned on some device, as the slot when they go on from the slot of the device, and returns what became of them:

- `'replaced'` when the device holds the imported slot now, also when it held none before.
- `'unchanged'` when the device holds the same slot already or one that goes on from the imported one.
- `'conflict'` when both devices saved the slot without knowing of each other. Both copies stay as they are, and [two devices that both played](#two-devices-that-both-played) says what to do.

The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `policy` | string | `'refuse'` | What the import does with a conflict. The policy `'refuse'` changes nothing and returns `'conflict'`. With `'replace'` the imported slot takes the place of the one of the device. With `'keep'` the slot of the device stays. Both choices write the slot anew with an `id` of its own, and it goes on from both copies, so the other device takes it without asking. |

The policy never decides without a conflict, so an older copy never replaces what the device played since. To go back to an older copy on purpose, remove the slot first.

Bytes that are not a whole slot raise `The imported save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save it again on the device that it came from and move it once more.`. Bytes of a newer [save version](#save-versions-and-migrations) than the one of the app raise a table with the code `newerVersion` and leave the slot of the device as it is, so a player who has not updated the app yet keeps a save that it reads. A slot of the device of a newer version stays too, whatever the policy, until `storage.removeSlot` removes it. Set the save version before the first import.

Another policy raises `The policy of an imported save slot must be "refuse", "replace" or "keep".`, and an unknown option raises `Unknown option "<key>".`. A sound file of the slot becomes its backup, as with every write. An import does not report `saveSlotWritten`.

```lua
local async = require('async')
local bridge = require('haylen.bridge')
local storage = require('haylen.storage')

local cloud = bridge.plugin('cloud-saves')

async.spawn(function()
    local download = cloud:callAsync('download', {slot = 'slot-1'}):await()
    local state = download and storage.importSlot('slot-1', download.data)
    if state == 'replaced' then
        print('The cloud held newer progress.')
    elseif state == 'conflict' then
        print('Both devices played. Ask the player which save to keep.')
    end
end)
```

### Two devices that both played

A slot knows the copies that it goes on from. So the engine tells a slot that is simply newer from two slots of two devices that both played, such as a phone and a tablet that were both offline. The newer slot takes the place of the older one without asking. In a conflict nothing changes on either side, since only the player knows which progress matters. The log shows a warning once for each slot that waits for a choice.

A game settles a conflict in three steps:

1. Read the `summary` of `device` and `cloud` in the answer, and show both to the player.
2. Hand the choice to [`storage.resolveSlotAsync`](#storageresolveslotasyncbackend-slot-answer-choice-options): `'keep'` for the slot of the device, `'replace'` for the one of the cloud, or a table with merged data.
3. Do nothing on the other device. Its next pull takes the choice without another question.

A game that moves its slots itself with `storage.exportSlot` and `storage.importSlot` uses the policies `'keep'` and `'replace'` of the import for the same choices. To merge, write the merged data with `storage.writeSlot` and then import the other copy with `'keep'`.

### Save backends

A plugin adds a save backend to the service `haylen.storage.SaveBackends` of the [plugin contract](../core/plugins.md) under a name with its id in front, such as `game-services.saves`. These functions move slots between the device and a backend by that name. They return a promise at once and take the `owner` and the `cancel` of [calls on the I/O pool](#calls-on-the-io-pool) in their last table. A backend that no plugin added raises `No save backend is named "<backend>". Add the plugin that adds it to the app.`. The promise rejects with the failure of the slot or of the backend, such as `The save backend "<backend>" could not store the save slot "<slot>". <reason>`. Its `code` is the one that the backend gave, such as `denied` for a player who is not signed in, or `failed`. A backend that leaves before it answered rejects it with `The save backend "<backend>" was removed before it answered.`.

#### storage.pushSlotAsync(backend, slot, options)

Uploads the slot of the device when it goes on from the copy of the backend, and resolves with the table `{state, device, cloud}`. The fields `device` and `cloud` are the tables of [`storage.slotInfo`](#storageslotinfoslot) for the two copies as they are now, or `nil` where there is none. The `state` says how they stand:

| State | Meaning |
| --- | --- |
| `'stored'` | The backend holds the slot of the device now. |
| `'unchanged'` | The backend held it already. |
| `'behind'` | The backend holds a slot that goes on from the one of the device, and the device has nothing new. Call `storage.pullSlotAsync` to take it. |
| `'conflict'` | [Both devices played](#two-devices-that-both-played), and nothing changed. |

A slot that the device lacks rejects with `The device holds no save slot "<slot>" to push.`, one without a sound file or backup with `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`, and a copy of a newer version of the app with the code `newerVersion`. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local events = require('haylen.events')
local storage = require('haylen.storage')

-- Every slot that the app writes goes up to the cloud.
events.on('saveSlotWritten', function(info)
    async.spawn(function()
        local answer, failure = storage.pushSlotAsync('game-services.saves', info.slot):await()
        print(info.slot .. ': ' .. (answer and answer.state or failure))
    end)
end)
```

#### storage.pullSlotAsync(backend, slot, options)

Downloads the slot and takes it when it goes on from the slot of the device, and resolves with the same table `{state, device, cloud}` as [`storage.pushSlotAsync`](#storagepushslotasyncbackend-slot-options). Its `state` is one of these:

| State | Meaning |
| --- | --- |
| `'replaced'` | The device holds the slot of the backend now. |
| `'unchanged'` | The device holds it already, holds one that goes on from it, or the backend lacks the slot, whose `cloud` is then `nil`. |
| `'conflict'` | [Both devices played](#two-devices-that-both-played), and nothing changed. |

A copy of a newer version of the app rejects with the code `newerVersion` and leaves the slot of the device as it is. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local pulled = storage.pullSlotAsync('game-services.saves', 'slot-1'):await()
    if pulled and pulled.state == 'replaced' then
        print('The cloud held newer progress.')
    end
end)
```

#### storage.resolveSlotAsync(backend, slot, answer, choice, options)

Settles a conflict. The `answer` is the table of the push or the pull that told it, and the `choice` is what the player decided:

| Choice | Meaning |
| --- | --- |
| `'keep'` | The slot of the device stays, and the backend takes it. |
| `'replace'` | The slot of the backend takes the place of the one of the device. |
| `{data, summary}` | The merged `data` takes the place of both. The `summary` is optional and empty by default. |

The slot that stays is a write of its own with a new `id`, which goes on from both, so every other device takes it with its next pull and asks nothing. It keeps the time and the summary of the copy that the player chose. When two devices choose differently, the later one gets a conflict again. The promise resolves with the table `{state, device, cloud}`, whose `state` is `'stored'` for `'keep'` and `'replaced'` for the other two. When one of the copies changed since the answer, such as a tablet that played on while the player was choosing, nothing is written over it, and the new `state` says how the copies stand now. Ask again when it is `'conflict'`, and pull when it is `'behind'`.

Another answer raises the sentence that starts with `The conflict to settle is the answer of`, and another choice the one that starts with `The choice of a conflict must be`. A copy of a newer version of the app rejects with the code `newerVersion`. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

local backend, slot = 'game-services.saves', 'slot-1'

local function askPlayer(device, cloud)
    print('This device: day ' .. device.summary.day .. '. The cloud: day ' .. cloud.summary.day .. '.')
    return device.summary.day >= cloud.summary.day and 'keep' or 'replace'
end

async.spawn(function()
    local answer = storage.pushSlotAsync(backend, slot):await()
    while answer and answer.state == 'conflict' do
        local choice = askPlayer(answer.device, answer.cloud)
        answer = storage.resolveSlotAsync(backend, slot, answer, choice):await()
    end
end)
```

#### storage.readRemoteSlotAsync(backend, slot, options)

Resolves with the data of the slot in the backend, brought to the save version of the app by its [migrations](#storageaddmigrationfromversion-migration-options), or with `nil` when the backend lacks it. The slot of the device stays as it is. Use it to show more than the summary, or to merge the two copies of a conflict. A copy of a newer version of the app rejects with the code `newerVersion`. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

-- Keeps the best of both saves.
async.spawn(function()
    local conflict = storage.pushSlotAsync('game-services.saves', 'slot-1'):await()
    if not conflict or conflict.state ~= 'conflict' then
        return
    end

    local device = storage.readSlot('slot-1')
    local cloud = storage.readRemoteSlotAsync('game-services.saves', 'slot-1'):await()
    local merged = {coins = math.max(device.coins, cloud.coins), level = math.max(device.level, cloud.level)}
    storage.resolveSlotAsync('game-services.saves', 'slot-1', conflict, {data = merged, summary = {level = merged.level}}):await()
end)
```

#### storage.listRemoteSlotsAsync(backend, options)

Resolves with a list of the slots that the backend holds, each the table of [`storage.slotInfo`](#storageslotinfoslot), so a load menu shows the saves of the cloud like those of the device. The call downloads each slot for its summary, so ask once and keep the list while the menu shows. A slot that the app cannot read has only its `slot` and `damaged = true`. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local slots, problem = storage.listRemoteSlotsAsync('game-services.saves'):await()
    if not slots then
        print(problem)
        return
    end

    for _, info in ipairs(slots) do
        storage.pullSlotAsync('game-services.saves', info.slot):await()
    end
end)
```

#### storage.removeRemoteSlotAsync(backend, slot, options)

Removes the slot from the backend and resolves with `true`. The slot of the device stays. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    storage.removeRemoteSlotAsync('game-services.saves', 'slot-3'):await()
end)
```

### Save slots on the I/O pool

These functions do what the functions of [save slots](#save-slots) do, on the I/O pool, as [calls on the I/O pool](#calls-on-the-io-pool) describes.

#### storage.writeSlotAsync(slot, data, options)

Returns a promise that resolves with `true` once the slot is written. The data and the summary are converted when you call the function, so a value that cannot become JSON raises at once. A bad slot name, or a summary that is not a table or is a list, rejects the promise. The promise settles once the slot is durable, including the browser storage of web builds. The event `saveSlotWritten` comes as it settles. The table `options` takes the `summary` of [`storage.writeSlot`](#storagewriteslotslot-data-options) and the keys of [calls on the I/O pool](#calls-on-the-io-pool). A write that the call gave up may still write the slot, and `saveSlotWritten` still comes.

```lua
local async = require('async')
local storage = require('haylen.storage')

local game = {day = 7, wood = 30}
async.spawn(function()
    local saved, failure = storage.writeSlotAsync('autosave', game, {summary = {day = game.day}}):await()
    print(saved and 'The game was saved.' or failure)
end)
```

#### storage.readSlotAsync(slot, options)

Returns a promise of what `storage.readSlot` returns. The file is read on the I/O pool, and the [migrations](#storageaddmigrationfromversion-migration-options) run on the frame thread. A slot without a sound file or backup rejects the promise with `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`. Every error that `storage.readSlot` raises for the version of a slot rejects the promise too, such as a slot newer than the app or one that no migration reaches, and so does the error of a migration that fails. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local game, failure = storage.readSlotAsync('autosave'):await()
    print(game and 'Day ' .. game.day .. '.' or failure or 'There is no autosave.')
end)
```

#### storage.slotInfoAsync(slot, options)

Returns a promise of what `storage.slotInfo` returns. A slot without a sound file or backup rejects it with `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".`. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local info = storage.slotInfoAsync('slot-1'):await()
    print(info and 'Saved with version ' .. info.version .. '.' or 'There is no slot 1.')
end)
```

#### storage.removeSlotAsync(slot, options)

Returns a promise that resolves with whether the slot existed, once the slot and its backup are removed and the removal is durable. A bad slot name rejects the promise. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool). A removal that the call gave up may still remove the slot.

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    local removed = storage.removeSlotAsync('slot-2'):await()
    print(removed and 'Slot 2 was deleted.' or 'There was no slot 2.')
end)
```

#### storage.listSlotsAsync(options)

Returns a promise of what `storage.listSlots` returns. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local storage = require('haylen.storage')

async.spawn(function()
    for _, info in ipairs(storage.listSlotsAsync():await()) do
        print(info.slot, info.damaged and 'Damaged' or info.summary.day)
    end
end)
```

### Resume state

Mobile systems end apps in the background to free memory. A player who comes back expects the app where they left it, not at the start. The resume state is a value that only the launch after such an end reads, such as the screen and the open tab. It is the section `app` of the resume store of the engine, the service `haylen.storage.ResumeStore`, where the navigation of `haylen.ui` keeps its own section, and a plugin that provides that service keeps both elsewhere.

- The app keeps its current state with `storage.setResumeState`.
- The engine writes it to the file `resume/app.json` of the storage folder when the app goes to the background, after the listeners of `appBackground` have run.
- The engine removes the file when the app comes back to the foreground or stops normally, and keeps it when the app restarts, such as after a change of the code in development.
- So a launch after the system ended the app finds the state, and a launch after the player quit finds nothing. On the web, a page that the browser closes or discards in the background leaves the state as well.

#### storage.setResumeState(value)

Keeps `value` for the next time the app goes to the background, or keeps nothing for `nil`. The value follows the rules of [JSON values](#json-values), and a value that cannot become JSON raises at once. Call it whenever what the player would want back changes, such as the screen, the open dialog or the scroll of a list. It costs nothing until the app leaves the foreground.

```lua
local storage = require('haylen.storage')

local shop = {tab = 'tools'}

function shop:selectTab(tab)
    self.tab = tab
    storage.setResumeState({screen = 'shop', tab = tab})
end
```

#### storage.resumeState()

Returns the value that the run before kept, and how many seconds ago that run went to the background. Returns nothing when the run before ended normally, never reached the background and did not restart. The engine reads the file once when the app starts and removes it from the disk, so a later launch never finds it again. Every call during the run returns the same values. The app decides by the age whether the state is still worth restoring. A damaged file is removed, and the log shows the warning `The resume state "resume/app.json" is damaged, so the app starts without it.`.

```lua
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local Shop = require('scenes.shop')
local Menu = require('scenes.menu')

local state, age = storage.resumeState()
if state and state.screen == 'shop' and age < 3600 then
    scene.push(Shop(state.tab))
else
    scene.push(Menu())
end
storage.setResumeState({screen = 'menu'})
```

## SharedStorage

A `SharedStorage`, named `haylen.SharedStorage` in messages, reads and writes the files of one app group, which [`storage.shared(group)`](#storagesharedgroup) returns. Its methods do what the functions of [Files](#files) and [Files on the I/O pool](#files-on-the-io-pool) do, with the same paths, values, options and errors, in the folder of the group instead of the folder of the app. A file that the app writes there is a file of the group, which the other apps and the extensions of the group read once the write returns, or once the promise of a method on the I/O pool settles.

```lua
local async = require('async')
local storage = require('haylen.storage')

local shared = storage.shared('group.com.example.notes')
async.spawn(function()
    shared:writeTextAsync('today.txt', 'Buy bread.'):await()
    print(shared:readTextAsync('today.txt'):await()) -- Buy bread.
end)
```

### Properties of SharedStorage

| Property | Type | Meaning |
| --- | --- | --- |
| `group` | string | The app group, as `storage.shared` received it. Read-only. |

### shared:readText(path)

Returns the text of a file of the group, as [`storage.readText`](#storagereadtextpath) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
print(shared:readText('today.txt'))
```

### shared:writeText(path, text)

Writes the text into a file of the group, as [`storage.writeText`](#storagewritetextpath-text) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:writeText('today.txt', 'Buy bread.')
```

### shared:readJson(path)

Returns the value of a JSON file of the group, as [`storage.readJson`](#storagereadjsonpath) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
print(shared:readJson('widget/today.json').title)
```

### shared:writeJson(path, value)

Writes the value into a JSON file of the group, as [`storage.writeJson`](#storagewritejsonpath-value) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:writeJson('widget/today.json', {title = 'Buy bread', done = false})
```

### shared:exists(path)

Returns whether the group holds the file, as [`storage.exists`](#storageexistspath) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
print(shared:exists('today.txt'))
```

### shared:remove(path)

Removes a file of the group and returns whether it existed, as [`storage.remove`](#storageremovepath) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:remove('today.txt')
```

### shared:list(folder)

Returns the files of the group, or of one of its folders, as [`storage.list`](#storagelistfolder) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
for _, path in ipairs(shared:list('widget')) do
    print(path)
end
```

### shared:flush()

Makes the writes of the group durable where the platform saves only on request, as [`storage.flush`](#storageflush) does.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:writeText('today.txt', 'Buy bread.')
shared:flush()
```

### shared:root()

Returns the absolute path of the folder of the group, as [`storage.root`](#storageroot) does for the folder of the app.

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
print(shared:root())
```

### shared:readTextAsync(path, options)

Reads the text of a file of the group on the I/O pool, as [`storage.readTextAsync`](#storagereadtextasyncpath-options) does. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local shared = require('haylen.storage').shared('group.com.example.notes')
async.spawn(function()
    print(shared:readTextAsync('today.txt'):await())
end)
```

### shared:writeTextAsync(path, text, options)

Writes the text into a file of the group on the I/O pool, as [`storage.writeTextAsync`](#storagewritetextasyncpath-text-options) does. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:writeTextAsync('today.txt', 'Buy bread.')
```

### shared:readJsonAsync(path, options)

Reads the value of a JSON file of the group on the I/O pool, as [`storage.readJsonAsync`](#storagereadjsonasyncpath-options) does. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local shared = require('haylen.storage').shared('group.com.example.notes')
async.spawn(function()
    print(shared:readJsonAsync('widget/today.json'):await().title)
end)
```

### shared:writeJsonAsync(path, value, options)

Writes the value into a JSON file of the group on the I/O pool, as [`storage.writeJsonAsync`](#storagewritejsonasyncpath-value-options) does. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:writeJsonAsync('widget/today.json', {title = 'Buy bread', done = true})
```

### shared:removeAsync(path, options)

Removes a file of the group on the I/O pool, as [`storage.removeAsync`](#storageremoveasyncpath-options) does. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local shared = require('haylen.storage').shared('group.com.example.notes')
shared:removeAsync('today.txt')
```

### shared:listAsync(folder, options)

Lists the files of the group on the I/O pool, as [`storage.listAsync`](#storagelistasyncfolder-options) does. The table `options` takes the keys of [calls on the I/O pool](#calls-on-the-io-pool).

```lua
local async = require('async')
local shared = require('haylen.storage').shared('group.com.example.notes')
async.spawn(function()
    print(#shared:listAsync():await())
end)
```

## Events

The event bus of [`haylen.events`](events.md#engine-events) reports this event of the module.

| Event | Payload | Meaning |
| --- | --- | --- |
| `saveSlotWritten` | The table `{slot, version}`. | The function `storage.writeSlot` or `storage.writeSlotAsync` wrote a slot. The field `version` is the save version that the slot holds. A cloud save plugin uploads the slot here. |

```lua
local events = require('haylen.events')

events.on('saveSlotWritten', function(info)
    print('The slot ' .. info.slot .. ' was saved.')
end)
```

## Errors

These messages come from the files and their paths.

| Message | Cause |
| --- | --- |
| `The path "<path>" must be relative.` | The path starts with a slash, a backslash or a drive letter. |
| `The path "<path>" must stay inside its root folder.` | A `..` segment leaves the storage folder. |
| `A storage path cannot be empty.` | The path is empty, or names the storage folder itself, such as `'.'`. |
| `The storage path "<path>" ends with ".tmp", which the storage keeps for the temporary files of its writes.` | The path has the `.tmp` extension. |
| `The storage file "<path>" was not found.` | The file to read does not exist. The failure has the code `notFound`. |
| `The storage file "<path>" could not be read.` | The system refused to read the file. |
| `The storage file "<path>" could not be written, because the device is full. Free some space on it and write the file again.` | The write failed with the code `diskFull`. |
| `The storage file "<path>" could not be written, because the system does not let the app write there. Check the rights of its folder and that no other program holds the file open.` | The write failed with the code `permissionDenied`. |
| `The storage file "<path>" could not be written, because its folder is gone or its path leads through a file. Check the path and that the drive of the folder is still there.` | The write failed with the code `folderNotFound`. |
| `The storage file "<path>" could not be written.` | The write failed for another reason, such as over a folder. |
| `The storage file "<path>" could not be removed.` | The system keeps the file, such as one that another program holds open on Windows. |
| `The storage folder "<folder>" could not be listed, and the file system reported "<reason>".` | A folder below `folder` cannot be read. |
| `The user storage could not be listed, and the file system reported "<reason>".` | A folder cannot be read while the whole storage is listed. |
| `The file "<path>" is not valid JSON. Check line <line>, column <column>.` | The file that `storage.readJson` or `storage.readJsonAsync` read is not valid JSON. |
| `The file "<path>" holds a number too large to read. Check line <line>, column <column>.` | The file that `storage.readJson` or `storage.readJsonAsync` read holds a number beyond the range of numbers that Lua and the engine read. |

These messages come from the app groups.

| Message | Cause |
| --- | --- |
| `The app group "<group>" is not a valid identifier. Use 1 to 128 letters, digits, dots, dashes or underscores that start with a letter or a digit, such as "group.com.example.notes".` | The function `storage.shared` received a group with other characters, or an empty or too long one. |
| `The app group "<group>" is not in "storage.appGroups" of "haylen.json". Add it there, so every platform gives the app its folder.` | The function `storage.shared` received a group that `haylen.json` does not list. |
| `The app group "<group>" is not among the application groups of the entitlements of the app. List it in "storage.appGroups" of "haylen.json", which adds it to "com.apple.security.application-groups", and sign the app with a profile that holds the group.` | On iOS, iPadOS, tvOS and visionOS, the app is signed without the group. |
| `The app is signed without the app group "<group>", which macOS allows only to an app that a development team signs. Name your team in "platforms.apple.team" of "haylen.json" and build the app again.` | On macOS and Mac Catalyst, no team signed the app. The failure has the code `unsupported` and lists the entitlement in `data.missing`. |
| `The page loaded no database of the app group "<group>". List the group in "storage.appGroups" of "haylen.json", whose databases the page loads before the app starts.` | On the web, the page that runs the app did not load the group, such as a page that sets `Module.haylen` by hand without `appGroups`. |
| `Another tab of this site uses the app group "<group>", so this page shares no files through it. Close the other tab and load this page again.` | On the web, another tab of the site holds the database of the group. |
| `The folder of the app group "<group>" could not be created, and the file system reported "<reason>".` | The system refused to create the folder of the group. |

These messages come from the conversion of [JSON values](#json-values).

| Message | Cause |
| --- | --- |
| `A <type> cannot be converted to JSON.` | The value holds a function, a thread or a userdata. |
| `A <type> key cannot be converted to JSON.` | A table has a key that is not a string or a number. |
| `A string that is not valid UTF-8 cannot be converted to JSON.` | The value holds a string that is not valid UTF-8. |
| `A key that is not valid UTF-8 cannot be converted to JSON.` | A table has a key that is not valid UTF-8. |
| `A number that is not finite cannot be converted to JSON.` | The value holds NaN or an infinity. |
| `Value is nested too deeply to convert to JSON.` | Tables nest deeper than 128 levels, or a table contains itself. |
| `JSON value is nested too deeply to push to Lua.` | The JSON read back nests deeper than 128 levels. |

These messages come from the save slots.

| Message | Cause |
| --- | --- |
| `The save slot name "<slot>" must use 1 to 64 letters, digits, dashes or underscores.` | The slot name is empty, too long or has other characters. |
| `A save summary must be a JSON object.` | The summary is not a table, or it is a list. |
| `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".` | The file of the slot and its backup are not valid JSON, nest their lists and objects more than 256 levels deep, lack a field, hold a version outside 1 to 2147483647, fail their checksum, or are damaged for a plugin that [encodes the files](../core/storage.md#encoding-the-files). |
| `The save slot "<slot>" has version <version>, which is newer than the version <version> this app reads.` | A newer version of the app wrote the slot that the app reads or writes over, or the bytes that it imports or pulls. The failure has the code `newerVersion`. |
| `The save slot "<slot>" has version <version> and no migration reaches version <version>.` | A step of the migrations is missing. |
| `The migration from version <version> returned nothing for the save slot "<slot>". Return the data of version <version> from its function.` | The function of a migration ends without `return data`. |
| `A save version is a whole number from 1.` | The function `storage.setSaveVersion` received a version below 1. |
| `A save migration needs a version from 1 and a function.` | The function `storage.addMigration` received a version below 1. |
| `The imported save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save it again on the device that it came from and move it once more.` | The function `storage.importSlot` received bytes that are not a whole slot, as `The save slot "<slot>" is damaged or another version of Haylen saved it, so this app cannot read it. Save the slot again, which replaces it, or remove it with "removeSlot".` describes. |
| `bad argument #1 to 'setSaveVersion' (integer out of range)` | The function `storage.setSaveVersion` received a version above 2147483647. |
| `The policy of an imported save slot must be "refuse", "replace" or "keep".` | The function `storage.importSlot` received another policy. |
| `The conflict to settle is the answer of "storage.pushSlotAsync" or "storage.pullSlotAsync" with the state "conflict", which holds the slot of the device in "device" and the one of the save backend in "cloud".` | The function `storage.resolveSlotAsync` received another value as its answer. |
| `The choice of a conflict must be "keep" for the slot of the device, "replace" for the one of the save backend, or a table with the merged "data" and its "summary".` | The function `storage.resolveSlotAsync` received another choice. |
| `The copy of the save slot "<slot>" in the save backend "<backend>" is damaged or another version of Haylen saved it, so this app cannot read it. Remove it with "storage.removeRemoteSlotAsync" and push the slot again.` | The backend gave bytes that are not a whole slot. |
| `Unknown option "<key>".` | The options of `storage.importSlot` hold a key that it does not take. |
| `No save backend is named "<backend>". Add the plugin that adds it to the app.` | A function of [save backends](#save-backends) named a backend that no plugin added. |
| `The device holds no save slot "<slot>" to push.` | The function `storage.pushSlotAsync` named a slot that the device lacks. |
| `The save backend "<backend>" could not store the save slot "<slot>". <reason>` | The backend failed to upload the slot, with the reason it gave. The download, the list and the removal fail with `could not read the save slot`, `could not list its save slots` and `could not remove the save slot`. |
| `The save backend "<backend>" listed its save slots in something other than a list of their names.` | The backend answered a listing with another value. |
| `The save backend "<backend>" gave no answer.` | The plugin of the backend let a call go without saying how it ended. |
| `The save backend "<backend>" was removed before it answered.` | The plugin of the backend removed it, or ended, while a call waited for it. |
