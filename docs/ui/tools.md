# 🧰 Tools

This guide covers the kinds of `haylen.ui` that tools and editors are built from: the data grid, which shows a list of any length in columns that the person filters, sorts, resizes, moves, pins and edits in place, the tree table, which shows nested items in the same columns and loads the children of an item when it opens, the timeline, which lays clips and keys along tracks of time under a playhead, the chart, which plots series of numbers that the person reads, zooms and pans, the command palette, which finds a command by a few of its letters and runs it from the keyboard, the inspector, which edits the properties of an object in the editor of each type with undo and redo, and the media views, which show an image to look at closely, play a sound along its waveform or play a video with its controls, and the file preview, which picks the view of a file by its asset type. The [reference](../lua-api/ui.md#uidatagridproperties) lists every property, event and error of each kind.

## Data grids

A [`dataGrid`](../lua-api/ui.md#uidatagridproperties) is a collection whose rows its columns make. Each column names the field of an item that it shows with its `key`, so the app writes no template. The app gives the grid its list with `setItems` or `setPages` of the [`UiCollection`](../lua-api/ui.md#uicollection) that `gui:collection(id)` returns, as it gives a collection its items. The grid binds only the rows in view and reuses their cells, so a grid of a hundred thousand rows costs about what a grid of a hundred does, and scrolling it allocates no memory once its cells exist.

The rows count from 1 under the header. The grid never orders or filters its rows itself. A press on a sortable title reports `sort`, and typing into the field of a filterable column reports `filter`. The app keeps its data in the order and with the filter that the person asks for, sets its list again and tells the header which column and direction it shows. A grid over a server that sorts and filters on its side asks for its pages in the new order the same way.

```lua
local ui = require('haylen.ui')

local players = {}
for index = 1, 100000 do
    players[index] = {id = 'p' .. index, name = 'Player ' .. index, points = (index * 7919) % 10000}
end

local shown = players

local function sortPlayers(event)
    table.sort(shown, function(a, b)
        if event.descending then
            return a[event.column] > b[event.column]
        end
        return a[event.column] < b[event.column]
    end)
    event.gui:collection('players'):setItems(shown)
    event.gui:set('players', {sortColumn = event.column, sortDescending = event.descending})
end

local function filterPlayers(event)
    shown = {}
    for _, player in ipairs(players) do
        if player.name:find(event.text, 1, true) then
            shown[#shown + 1] = player
        end
    end
    event.gui:collection('players'):setItems(shown)
end

local gui = ui.mount(ui.dataGrid{id = 'players', height = 640, onSort = sortPlayers, onFilter = filterPlayers, columns = {
    {key = 'name', text = 'Player', width = 220, pin = 'start', filterable = true},
    {key = 'points', text = 'Points', type = 'number', width = 140},
}})
gui:collection('players'):setItems(players)
```

### Columns

Columns with a `width` keep it, and the others share the rest of the grid, each one no narrower than its `minWidth` and than its title with the arrow of the sort. Both widths grow with the text scale as the body text does. When the columns are wider than the grid, the columns that are not pinned scroll sideways under a sideways wheel, the trackpad, a finger and the arrows, and fade along the edges past which they continue. A column with `pin = 'start'` stays at the start of every row while the others scroll, as the names of a table of scores do, and needs a `width`.

The person changes the columns with the pointer. A drag of the end of a title resizes its column, and a drag of a title moves its column among the other columns of its group, the pinned columns or the others. The grid shows each change at once and reports it, `resizeColumn` with the new `width` and `moveColumn` with the new place of the column as `index`, from one. The property `columns` of the node holds the columns as the person left them, with every width as it is at a text scale of 1, so an app that keeps the layout of its grid between runs saves `gui:get(id).columns` and gives it back. A column with `resizable = false` or `movable = false` keeps its width or its place.

```lua
local ui = require('haylen.ui')

ui.mount(ui.dataGrid{id = 'scores', height = 400, columns = {
    {key = 'name', text = 'Name', width = 200, pin = 'start'},
    {key = 'score', text = 'Score', minWidth = 120},
    {key = 'time', text = 'Time', minWidth = 120},
}, onResizeColumn = function(event)
    print(event.column, event.width)
end})
```

### Cells and editing

A column shows the value of its field as text, unless its `type` says otherwise. A `'number'` column shows numbers at the end of its cells, a `'check'` column shows a check mark for a boolean, and a `'choice'` column shows one of its `options`. A column with `editable = true` lets the person change its cells in place:

- A press on the mark of a check cell turns it.
- A press on a text, number or choice cell that is already selected, or on any cell of a grid that selects nothing, opens a field over the cell, or the list of the options of a choice column. Accept does the same on the focused cell.
- Enter ends the editing and reports the new value, and so does leaving the field or scrolling its row out of the view. A value equal to the one the cell started from reports nothing, and a number column keeps its field open while its text does not read as a number, which takes its decimals after a point or a comma.

Each edit reports `edit` with the `item` id, its `index`, the `column`, and the new value as `text`, `number` or `checked`. The grid shows the value of the list, so the app writes the new value into its item and updates it.

```lua
local ui = require('haylen.ui')

local tasks = {
    {id = 't1', name = 'Paint the boat', hours = 3, state = 'Open', done = false},
    {id = 't2', name = 'Fix the sail', hours = 5, state = 'Started', done = false},
}

local gui
gui = ui.mount(ui.dataGrid{id = 'tasks', height = 400, selection = 'single', selectionUnit = 'cell', onEdit = function(event)
    local task = tasks[event.index]
    if event.checked ~= nil then
        task[event.column] = event.checked
    else
        task[event.column] = event.number or event.text
    end
    gui:collection('tasks'):replace(event.index, task)
end, columns = {
    {key = 'name', text = 'Task', editable = true},
    {key = 'hours', text = 'Hours', type = 'number', editable = true, width = 100},
    {key = 'state', text = 'State', type = 'choice', options = {'Open', 'Started', 'Done'}, editable = true, width = 140},
    {key = 'done', text = 'Done', type = 'check', editable = true, width = 80},
}})
gui:collection('tasks'):setItems(tasks)
```

### Selection

A grid selects whole rows, as a collection does, unless its `selectionUnit` is `'cell'`. A grid of cells selects one cell of a row: a press selects its cell, `select` reports the key of its column as `column` next to the item, and the property `selectedColumn` holds it. Up and down move the focus between the rows, and left and right move it along the cells of the focused row in the order the columns show, scrolling the columns that are not pinned so the focused cell shows whole. In a grid of rows, left and right scroll its columns sideways instead. In both, an arrow pressed again at the first or the last column moves the focus out of the grid.

```lua
local ui = require('haylen.ui')

ui.mount(ui.dataGrid{id = 'stock', height = 400, selection = 'single', selectionUnit = 'cell', columns = {
    {key = 'item', text = 'Item'},
    {key = 'count', text = 'Count'},
}, onSelect = function(event)
    print(event.item, event.column)
end})
```

## Tree tables

A [`treeTable`](../lua-api/ui.md#uitreetableproperties) holds nested items in its property `items`, like a `tree`, and shows them in the columns of a data grid, which it resizes, moves, pins and filters the same way. It lists the rows of the items that show as the items of its collection. Opening an item adds the rows of its children below it, and the rows that stay keep their cells, their selection and the focus. Since the open items decide which rows exist, its `UiCollection` reads and moves the view but never takes a list.

An item whose children live elsewhere, such as the folders of a disk or the records of a server, sets `hasChildren = true` and leaves out its `children`. When it opens, a row with a spinner shows under it, and the table reports `loadChildren` with the id of the item once. The app loads the children in the background and gives them in the item through `items`, and the row that loads gives way to them. An item that closes, or whose children arrive, may be asked for again.

```lua
local ui = require('haylen.ui')
local timer = require('haylen.timer')

-- The folders that a server would answer with, which the table asks for one at a time.
local server = {
    music = {{id = 'music/rain', name = 'Rain'}, {id = 'music/sea', name = 'Sea'}},
    maps = {{id = 'maps/island', name = 'Island'}},
}

local items = {
    {id = 'music', name = 'Music', hasChildren = true},
    {id = 'maps', name = 'Maps', hasChildren = true},
}

local gui
gui = ui.mount(ui.treeTable{id = 'files', height = 480, items = items, columns = {{key = 'name', text = 'Name'}}, onLoadChildren = function(event)
    timer.after(0.5, function()
        for _, item in ipairs(items) do
            if item.id == event.item then
                item.children = server[item.id]
            end
        end
        gui:set('files', {items = items})
    end)
end})
```

## Timelines

A [`timeline`](../lua-api/ui.md#uitimelineproperties) lays out time from zero to its `duration` in seconds, as an editor of animation, sound or video does. A ruler of seconds runs along the top, each track takes a row below it with its label on the side where the UI starts, and the playhead marks the `time`. A track holds clips, which span a time from their `start` for a `length`, and keys, which mark one `time`.

The person edits the timeline with the pointer:

- A press or a drag on the ruler moves the playhead, and reports `seek` with the new `time`. A tap on an empty place of a lane does the same.
- A drag of a clip moves it along its track and onto the track under the pointer, and reports `moveClip` with its new `track` and `start`.
- A drag of either end of a clip changes that end alone, and reports `resizeClip` with its new `start` and `length`.
- A drag of a key moves it along its track, and reports `moveKey` with its new `time`.

Every move snaps to whole steps of `snapStep` seconds, when it is set, and stays within the duration. The timeline shows each change at once, and its property `tracks` holds the tracks as the person left them. A `zoom` above 1 makes the lanes that many times longer than the timeline, and they then scroll under the wheel, the trackpad and a finger, while the labels stay. With the focus, up and down pick the clips and keys in the order of their times, left and right move the one picked by one step of `snap`, or by a hundredth of the duration without one, and move the playhead while nothing is picked. Screen readers read the timeline as a slider of the playhead, with the text of each clip and key.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.timeline{id = 'cut', duration = 30, snapStep = 0.5, zoom = 2, accessibilityLabel = 'Cutscene', tracks = {
    {id = 'camera', text = 'Camera', clips = {
        {id = 'wide', start = 0, length = 8, text = 'Wide shot'},
        {id = 'close', start = 8, length = 6, text = 'Close up', color = '#FFE0A030'},
    }},
    {id = 'sound', text = 'Sound', keys = {{id = 'thunder', time = 12, text = 'Thunder'}}},
}, onSeek = function(event)
    print('The playhead is at ' .. event.time .. ' seconds.')
end, onMoveClip = function(event)
    print('The clip ' .. event.clip .. ' starts at ' .. event.start .. ' on ' .. event.track .. '.')
end})

gui:set('cut', {time = 4})
```

## Charts

A [`chart`](../lua-api/ui.md#uichartproperties) plots series of numbers, such as the frame times of a profiler, the sales of each month or the spread of the scores of a level. Each series has a type:

- A `line`, an `area` or `bar` series gives one value for each slot along the plot. Several of them share the slots, so the bars of a month and the point of its line stand together. The slots take their names from `labels`.
- A `scatter` series gives points with their own `x` and `y`, such as the time and the score of each run.
- A `histogram` series gives samples, and the chart counts them into `bins` bars of equal width, such as how many runs ended within each band of times.

The plot holds zero when bars, areas or histograms show, so they grow from a baseline in view, and otherwise fits the values, unless the app fixes `min` or `max`. The property `axes` adds round marks up the side and the labels of the slots along the bottom, and `legend` adds the names of the series along the top.

The person reads the chart with every device. The mouse shows the values of the slot under it in a box beside a line across the plot, a finger shows them while it holds still, and a tap keeps them shown. With the focus, left and right step through the slots. The wheel and the trackpad zoom around the pointer and report `zoom`, and the zoomed plot moves sideways under the horizontal wheel, the trackpad and a finger. Only what shows paints, and a chart that nothing changes records nothing, so a profiler that feeds a chart every frame pays for one recording of its paint for each change.

```lua
local ui = require('haylen.ui')

local times = {}
for run = 1, 200 do
    times[run] = 40 + math.random() * 20
end

ui.mount(ui.column{
    ui.chart{id = 'spread', height = 200, axes = true, bins = 12, accessibilityLabel = 'Times of the runs', series = {
        {id = 'runs', type = 'histogram', text = 'Runs', values = times},
    }},
    ui.chart{id = 'weeks', height = 200, axes = true, legend = true, labels = {'Mon', 'Tue', 'Wed', 'Thu', 'Fri'}, series = {
        {id = 'players', type = 'area', text = 'Players', values = {120, 160, 140, 210, 260}},
        {id = 'goal', text = 'Goal', values = {150, 150, 180, 180, 200}, color = '#FFE0A030'},
    }},
})
```

## Command palettes

A [`commandPalette`](../lua-api/ui.md#uicommandpaletteproperties) is a field over a list of commands, as the palette of an editor that runs any of its commands from the keyboard. Each command has an `id`, the `text` that its row shows and that the search reads, and an optional `group`, such as `File`, and `shortcut`, such as `Ctrl+S`, which its row shows dimmed toward its end.

The search is fuzzy. A command matches when its text holds the characters of the query in order, without regard to case, so `op` finds `Open project` and `Stop`. A match ranks higher when its characters start the text or its words and follow each other, so `Open project` comes before `Stop`. Commands of the same score keep their order. With an empty field, the list shows the commands that ran last first, the newest at the top, and then the others in their order.

The person picks and runs a command this way:

- Typing ranks the list again, and the highlight goes back to the first row.
- Up and down move the highlight. While the field edits, the arrow keys of a keyboard and the directions of a gamepad or a remote reach the list, since a field of one line takes neither.
- Return, or the accept of a gamepad or a remote while the field edits, runs the highlighted command, and a press on a row runs its command. Each run reports `run` with the `command` id, and moves the command to the front of `recent`.
- Escape, or the cancel of a gamepad or a remote, while the field edits reports `cancel`, and the app closes the palette.

A command with `enabled = false` shows dimmed and never runs. The property `recent` holds the ids of the commands that ran, the newest first, at most `recentLimit` of them. The app keeps it between runs of the app, such as in its storage, and gives it back when it builds the palette. The list ranks again only when the query, the commands or the recent commands change, so a palette that nobody touches allocates nothing in a frame.

The arrow keys of a hardware keyboard reach the list only where the text input of SDL reads the keys of the field, on Windows and Linux. On Apple platforms, Android and the web, the hidden native field of the platform reads them while the field edits, and it reports return, tab and escape alone, as the [text input guide](text-input.md) explains. There, the directions of a gamepad or a remote move the highlight while the field edits, and the arrow keys move it once the field stops editing and keeps the focus.

```lua
local ui = require('haylen.ui')

local recent = {'save'}

local gui = ui.mount(ui.commandPalette{id = 'commands', autofocus = true, recent = recent, commands = {
    {id = 'open', text = 'Open project', group = 'File', shortcut = 'Ctrl+O'},
    {id = 'save', text = 'Save', group = 'File', shortcut = 'Ctrl+S'},
    {id = 'build', text = 'Build the level', group = 'Level'},
    {id = 'publish', text = 'Publish', enabled = false},
}, onRun = function(event)
    print('Run the command ' .. event.command .. '.')
end, onCancel = function()
    print('The person closed the palette.')
end})
```

## Inspectors

An [`inspector`](../lua-api/ui.md#uiinspectorproperties) shows the properties of one object in rows, as the panel of an editor that shows what the person picked. The app describes each property with a `name`, a `type`, such as `number`, `color` or `choice`, and optionally a `label`, a `group`, a `hint`, a range, a `unit`, `readOnly` and the `choices` of a choice, and gives the values by name in `values`. Properties of one group follow a section title of the group, and every row holds its label, which shows the hint as its tooltip, the editor of its type and its unit.

The editor of each row comes from the property editors of the engine, which the inspector picks the same way for every row:

- The newest editor that the app added for the name of the property, such as `background`, comes first.
- Then comes the newest editor of the type of the property, which covers numbers, booleans, strings, choices, colors, vectors, quaternions and the values of [styles](styles.md), and the types of the app.
- A type that no editor takes shows its value as JSON text.

A change in an editor writes the new value into `values` and reports `edit` with the name of the property, and the app applies the value to its object. A change that makes no value, such as a number field left empty, shows the value of the property again. Each change is a step of undo, and the changes of one property that follow each other within half a second are one step, so a whole drag of a slider undoes at once. The commands `undo` and `redo` step back and forth, and each step reports `edit` with the action `undo` or `redo` and whether another step is left, so a menu or a command palette turns its own Undo and Redo on and off. Setting `properties` again, such as when the person picks another object, forgets the steps.

```lua
local ui = require('haylen.ui')

local boat = {speed = 2, tint = '#ff8800'}

local gui = ui.mount(ui.column{
    ui.inspector{id = 'inspector', height = 300, properties = {
        {name = 'speed', type = 'number', group = 'Motion', min = 0, max = 10, unit = 'm/s'},
        {name = 'tint', type = 'color', group = 'Look'},
    }, values = boat, onEdit = function(event)
        local values = event.gui:get('inspector').values
        boat[event.property] = values[event.property]
        event.gui:set('undo', {enabled = event.canUndo})
    end},
    ui.button{id = 'undo', text = 'Undo', enabled = false, onClick = function(event)
        event.gui:command('inspector', 'undo')
    end},
})
```

A type of the app, or a property that needs a control of its own, gets its editor with [`ui.addPropertyEditor`](../lua-api/ui.md#uiaddpropertyeditordefinition). The editor is the template of a cell with two functions: `show` writes the fields that the cell binds from the value, and `read` turns a change of a field back into a value, or refuses it with a sentence. The editor lasts until its connection disconnects or its owner ends, and the inspectors that show it change editors at once. A C++ plugin adds its editors the same way through the `ui::PropertyEditors` of `ComponentRegistry::getPropertyEditors`, which the editors of the engine use too.

```lua
local ui = require('haylen.ui')

-- Shows the property "volume", a number from 0 to 1, as a slider of percents.
ui.addPropertyEditor{property = 'volume',
    cell = ui.slider{min = 0, max = 100, step = 1, grow = 1, bind = {value = 'percent'}},
    show = function(field, value)
        return {percent = value * 100}
    end,
    read = function(field, current, changed, value)
        return value / 100
    end}
```

### Property editors of plugins

A plugin of any language adds an editor with the service `haylen.ui.PropertyEditors` of the [plugin contract](../reference/contract.md). The call names the type or the property that it edits, the cell as a variant map in the form of a node of a GUI file, and the object `haylen.ui.PropertyEditor` that converts the values. The function `accepts` says whether the editor takes a value, so a value of another kind goes to the next editor. The function `show` returns the fields that the cell binds as a variant map, and `read` returns the value that a change makes or fails with `invalid` and the sentence that says why. The editor leaves once the plugin removes it or its owner ends, and the inspectors that show it change editors at once.

<!-- example
using haylen::core::Variant;
class VolumeEditor;
void example(const haylen::ui::PropertyEditorsClient& editors, VolumeEditor& volume, HaylenOwner owner)
-->
```cpp
#include "haylen/ui/PropertyEditorProvider.hpp"
#include "haylen/ui/PropertyEditorsClient.hpp"

// Shows the property "volume", a number from 0 to 1, as a slider of percents.
class VolumeEditor final : public haylen::ui::PropertyEditorProvider {
    using Field = haylen::ui::PropertyEditorClient::Field;
    using Variant = haylen::core::Variant;

  public:
    [[nodiscard]] bool accepts(const Field&, const Variant& value) override {
        return value.getKind() == Variant::Kind::Number;
    }

    [[nodiscard]] const Variant& show(const Field&, const Variant& value) override {
        shown = Variant::fromMap({{"percent", Variant::fromNumber(value.getNumber() * 100.0)}});
        return shown;
    }

    [[nodiscard]] const Variant& read(const Field&, const Variant&, std::string_view, const Variant& value) override {
        made = Variant::fromNumber(value.getNumber() / 100.0);
        return made;
    }

  private:
    // The values that the last calls returned, which stay valid until the next ones.
    Variant shown;
    Variant made;
};

const auto cell = Variant::fromMap({
    {"kind", Variant::fromString("slider")},
    {"max", Variant::fromNumber(100.0)},
    {"bind", Variant::fromMap({{"value", Variant::fromString("percent")}})},
});
const HaylenHandle added = editors.add({.property = "volume"}, cell, volume.getClient(), owner);
```

## Media views

Media views show what a tool or an app looks at closely with the engine itself, so a file browser, an asset editor or a debug window previews its files without a native viewer.

### Image views

An [`imageView`](../lua-api/ui.md#uiimageviewproperties) shows an image of the package or one that [`ui.addImage`](../lua-api/ui.md#uiaddimagename-source-options) names, such as a texture or a render target that the app draws into, so the view follows what the target renders every frame. At a `zoom` of 1 the image fits the view, and the wheel, the trackpad and two fingers that pinch zoom in, up to 64 times, while the mouse drags the image once it is larger than the view, a finger moves it as it scrolls an area and the arrow keys move it. The view reports the pixel under the pointer and its color with the event `pixel`, which a tool shows next to the view. The color comes from the CPU at once when the app keeps the image loaded as an `image` asset, and otherwise from a read of the one pixel back from the GPU, which arrives a frame or more later with `delayed` set. A checkerboard, or the `background` color, shows through the transparent parts, and `channel` shows the red, the green, the blue or the alpha channel alone as gray, as a texture inspector does.

```lua
local ui = require('haylen.ui')

ui.mount(ui.imageView{image = 'art/hero.png', width = 400, height = 400, zoom = 4, channel = 'alpha', onPixel = function(event)
    print('Pixel ' .. event.x .. ', ' .. event.y .. ' is ' .. event.color)
end})
```

### Sound views

A [`soundView`](../lua-api/ui.md#uisoundviewproperties) shows a sound file of the package with its waveform and plays it, as a file browser previews a sound or a recorder lets the person check a take. The waveform measures on worker threads once the sound loaded, through [`sound:waveformAsync`](../lua-api/audio.md#soundwaveformasynccolumns-options), so even a long streamed song never holds a frame. The round button plays and pauses, the playhead moves along the bars as the sound plays, and a press or a drag on the bars moves it, which the view reports with the event `seek`. The voice plays through the bus that `bus` names and ends with the view, so a preview that closes never leaves its sound playing.

```lua
local ui = require('haylen.ui')

ui.mount(ui.soundView{sound = 'audio/rain.ogg', bus = 'ambience', loop = true, onSeek = function(event)
    print('The playhead moved to ' .. event.time .. ' seconds.')
end})
```

### Video views

A [`videoView`](../lua-api/ui.md#uivideoviewproperties) shows a video file of the package and plays it with its sound, as a file browser previews a clip or a menu plays a trailer. It plays through [`haylen.video`](../lua-api/video.md), so the decoder of the platform decodes the file ahead of the playback on worker threads and the frame only shows the picture of the current time. The bar along the bottom holds the button and the track of the playhead, and `controls = false` leaves the picture alone, which a press plays and pauses. A file that the platform cannot decode shows its reason inside the view and reports the event `fail`, so a preview on a Linux system without the plugins of GStreamer for its format tells the person why instead of stopping the app. The video pauses when the view stops drawing and closes with its node.

```lua
local ui = require('haylen.ui')

ui.mount(ui.videoView{video = 'videos/intro.mp4', fit = 'cover', loop = true, playing = true, muted = true, controls = false, aspectRatio = 16 / 9})
```

### Model views

A [`modelView3d`](../lua-api/ui.md#uimodelview3dproperties) shows a 3D model of the package inside a GUI and lets the person turn it, as a file browser previews a glTF file or a store shows a product from every side. The 3D graphics plugin adds the kind and draws the model through the 3D renderer into a picture of the size of the view, so the view lays out, clips, scrolls and fades like every other node. A drag turns the camera around the model, the wheel, the trackpad and a pinch zoom it, and the model plays its animation in a loop. The first frames of the app wait for the model, so the splash screen never gives way to an empty view.

```lua
local ui = require('haylen.ui')

ui.mount(ui.modelView3d{model = 'models/lantern.glb', width = 280, height = 280, accessibilityLabel = 'Lantern'})
```

### File previews

A [`filePreview`](../lua-api/ui.md#uifilepreviewproperties) shows any file of the package with the view of its asset type, so a file browser needs one node for every file the person taps: pictures go to the image view, sounds to the sound view, videos to the video view and 3D models to the model view. A file of a type without a view shows its name and a sentence that says it has no preview. A plugin that brings an asset type of its own, such as the levels of a game, adds its view with [`ui.addFilePreview`](../lua-api/ui.md#uiaddfilepreviewdefinition) in Lua or through the `ui::FilePreviews` of `ComponentRegistry::getFilePreviews` in C++, and a plugin of any language with the service `haylen.ui.FilePreviews` of the [plugin contract](../reference/contract.md). The view added last for a type answers, so an app may also take the place of a view of the engine, and the view before it answers again once that one leaves.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.filePreview{id = 'preview', file = 'audio/rain.ogg', width = 360, height = 240})
gui:set('preview', {file = 'videos/intro.mp4'})
```

<!-- example
void example(const haylen::ui::FilePreviewsClient& previews, HaylenOwner owner)
-->
```cpp
#include "haylen/ui/FilePreviewsClient.hpp"

// Shows the files of the asset type "level" with the kind of nodes "levelThumbnail" of the plugin.
const HaylenHandle view = previews.add("level", {.kind = "levelThumbnail", .property = "level"}, owner);
```

## Kinds of your own

A C++ plugin builds a kind of its own on the collection the same way the data grid and the tree table do. It derives from `ui::Collection`, describes the properties it keeps with `describeBehavior` and `describeItems`, gives the collection the types it generates with `setTypes`, and paints over its cells and takes their presses through `paintCell` and `takePress`. The virtualization, the pools, the selection, the focus, the scrolling and the events stay those of the collection, and the values that the bindings of a cell read come from `ui::CollectionSource::readValue`, which writes into a value that the cell keeps, so a source that scrolls past its rows allocates nothing.
