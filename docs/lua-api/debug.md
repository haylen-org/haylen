# 📖 `haylen.debug`

The module `haylen.debug` holds the tools that measure and inspect a running app: the debug statistics, the debug drawings, object counts, monitors, the frame profiler, the recent log, traces, GPU captures, breadcrumbs with the report of the last native crash, the developer console, the inspector, the windows of the debug tools and the breakpoints of the debugger. Use it to find where frame time goes, to see what the app draws and simulates, and to show performance numbers in your own debug tools. The [Lua guide](../core/lua.md#errors-and-stack-traces) explains the error screen, and the [architecture guide](../core/architecture.md#the-frame) explains the frame that the profiler measures. The [developer tools guide](../tools/developer-tools.md) explains when to reach for each tool.

```lua
local debug = require('haylen.debug')
```

The name `debug` hides the standard Lua library `debug` in the file that requires the module. Pick another local name, such as `debugging`, in a file that also needs the standard one.

## Functions

### Shortcuts

The keys of the keyboard of the app reach three tools. The keys of the statistics and the drawings work in every build, development and release alike, so a shipped app turns them off with `debug.setToggleKey(nil)` and `debug.setDrawKey(nil)` unless it wants them. The key of the inspector works only while the console is on, which a development run or `"debug": {"console": true}` in `haylen.json` decides, as [`debug.consoleEnabled`](#debugconsoleenabled) reports.

| Key | Tool | Builds where it works | Function that changes it |
| --- | --- | --- | --- |
| F3 | Cycles the [statistics](#statistics). | Every build. | [`debug.setToggleKey`](#debugsettogglekeykey) |
| F4 | Switches the [drawings](#drawings). | Every build. | [`debug.setDrawKey`](#debugsetdrawkeykey) |
| F2 | Shows or hides the [inspector](#inspector). | Development runs, and any run with `debug.console`. | [`debug.setInspectorKey`](#debugsetinspectorkeykey) |

When two of them share a key, the statistics take it first and then the inspector. The keys of the terminal of `haylen app run`, such as `s`, `p` and `i`, reach only an app in a development run, since they travel through its development connection.

### Statistics

The engine shows its statistics in one of three modes:

| Mode | What shows |
| --- | --- |
| `'off'` | Nothing. Every app starts this way, unless `haylen.json` picks another mode. |
| `'compact'` | One line for each [compact item](#compact-items) that is on, in the bottom left corner of the safe area. By default those are the frame rate, the draw calls and the geometry. The 2D renderer draws the lines above everything else, scene transitions and the error screen included, so they work in every app, with or without UI. The numbers change four times per second, so they stay readable, and the frames in between allocate nothing. |
| `'full'` | The statistics window, drawn over the app. Its close button turns the statistics off. |

The statistics window and the [inspector](#inspector) window have one look of their own in every app, dark and translucent with light text in the font that the engine embeds, which the theme and the font families of the app never change, so they read the same over a light app and a dark one. Screen readers find each of them in the tree of the UI as a dialog with its title, and they read the line of the inspector as text.

The statistics window shows:

- The frame rate, the fastest, slowest and one percent low frame times, the fixed steps of the frame and a graph of recent frame times.
- The budget of the poll of the event loop, whether work ran and what it waits for.
- The profiler scopes of the last frame.
- The scenes of the stack from the bottom up, with their names, states and process modes, and whether the scenes below them keep rendering.
- A checkbox for every [drawing](#drawings), which draws over every canvas of the app while it is on.
- The rendering statistics, and the memory of the scripts, textures, render targets, static batches, 3D meshes, the buffers of the renderer and sounds.
- The [layout](../ui/ui.md#how-the-layout-works) of the UI: the measures, the measures that the cache answered, the arranges and the subtrees that laid out again, by their reason.
- The counts of scenes, tweens, timers, voices by bus, sockets, assets, bodies, contacts and particles, and the use of the GPU pools.
- The reads and downloads of the [content](content.md#contentstats), the object counts, and the signals and event listeners with their emissions.
- Warnings about listeners whose owner is gone, the monitors with their graphs, and the recent log.

The key F3 cycles through `off`, `compact` and `full`, and so does the key `s` in the terminal of `haylen app run`, which reaches a phone or a TV too. So they also open the statistics window, where the player ticks the drawings that draw over the app. The window moves by its title bar and resizes by its corner, with the mouse or a finger, stays inside the safe area, and scrolls under a finger that drags its content. The function `debug.setToggleKey` picks another key, and `debug.setStatsMode` picks a mode from Lua. The setting `"debug": {"stats": "compact"}` in `haylen.json` starts the app in a mode, as the [Lua guide](../core/lua.md#haylenjson) lists. The statistics describe the frame before, because the renderer knows its numbers only once it has submitted a frame.

#### Compact items

The compact mode shows one line for each item that is on, in the order the items were turned on. An item is a line of the engine or the name of a [monitor](#debugaddmonitorname-fn-options), which shows its name and its last value, so the app and its plugins add lines of their own. An item that names no monitor shows the line `No monitor "<name>"` until a monitor of that name exists. The lines of the engine are these:

| Item | Line |
| --- | --- |
| `'frameRate'` | The frames per second and the time of the last frame. |
| `'drawCalls'` | The draw calls and render passes. |
| `'geometry'` | The vertices and GPU instances. |
| `'memory'` | The memory of the scripts and of textures. |
| `'counters'` | The scenes on the stack, the tweens and the timers. |
| `'physics2d'` | The bodies and contacts of the 2D physics worlds. |
| `'particles2d'` | The live 2D particles. |
| `'audio'` | The voices that play. |

The first three are on, unless the list `"debug": {"statsItems": ["frameRate", "physics2d", "Enemies"]}` of `haylen.json` picks others. The functions below change them while the app runs.

#### debug.setStatsMode(mode)

Shows the statistics in `mode`, which is `'off'`, `'compact'` or `'full'`. An unknown name raises an error that ends with `(unknown value '<name>')`.

```lua
local debug = require('haylen.debug')

debug.setStatsMode('compact')
```

#### debug.statsMode()

Returns the current mode, `'off'`, `'compact'` or `'full'`.

```lua
local debug = require('haylen.debug')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.keyPressed('f1') then
            debug.setStatsMode(debug.statsMode() == 'off' and 'full' or 'off')
        end
    end,
})
```

#### debug.setStatsItem(item, enabled)

Shows or hides a [compact item](#compact-items), a line of the engine or the name of a monitor. The argument `enabled` is a boolean. An item that starts to show draws after the others.

```lua
local debug = require('haylen.debug')

debug.setStatsMode('compact')
debug.setStatsItem('physics2d', true)
debug.setStatsItem('geometry', false)
debug.addMonitor('Enemies', function() return 12 end)
debug.setStatsItem('Enemies', true)
```

#### debug.statsItem(item)

Returns whether a [compact item](#compact-items) shows.

```lua
local debug = require('haylen.debug')

print(debug.statsItem('memory')) -- false
```

#### debug.statsItems()

Returns the names of the compact items that show, in the order they draw.

```lua
local debug = require('haylen.debug')

debug.setStatsItem('physics2d', true)
debug.setStatsItem('geometry', false)
print(table.concat(debug.statsItems(), ', ')) -- frameRate, drawCalls, physics2d
```

#### debug.setToggleKey(key)

Picks the key that cycles the statistics through `off`, `compact` and `full`, by the [key names](input.md#key-names) of `haylen.input`, such as `'f3'`, `'f5'` or `'graveAccent'`. The default key is `'f3'`. The value `nil` turns the shortcut off, which suits release builds, since the shortcut works in every build. An unknown name raises an error that ends with `(unknown value '<name>')`.

```lua
local debug = require('haylen.debug')

debug.setToggleKey('f5')

local release = true
if release then
    debug.setToggleKey(nil)
end
```

#### debug.toggleKey()

Returns the name of the key that cycles the statistics, or `nil` when the shortcut is off.

```lua
local debug = require('haylen.debug')

local key = debug.toggleKey()
print(key and ('Press ' .. key .. ' for the debug statistics.') or 'The debug statistics have no shortcut.')
```

#### debug.stats()

Returns a snapshot of the statistics of the engine as a table. The numbers of rendering describe the last frame that the frame composer finished, and before the first one they hold the counters of the frame composer at zero.

| Field | Contents |
| --- | --- |
| `frame` | `fps`, the frames per second over the recent frames, from the intervals at which the display showed them. The work of the frames in milliseconds: `milliseconds` of the last frame, and `average`, `minimum`, `maximum` and `onePercentLow`, the average of the slowest one percent, over the recent frames. And `fixedSteps` of the current frame, with `droppedTime`, the milliseconds of game time it dropped beyond the most fixed steps that a frame runs, `maxFixedSteps` of `haylen.json`. Where the GPU device reports when the display showed a frame, `inputAge` holds the milliseconds from the moment the platform read the input of the last frame that the window showed until the display showed it, and elsewhere the field is `nil`, as [frame pacing](../graphics/rhi.md#frame-pacing) lists. |
| `eventLoop` | The last poll of the event loop of Varn: its `budget` in milliseconds, which is a quarter of the frame time between 1 and 8. Then `ran`, whether any job, timer or socket callback ran, and `pending`, whether work remains. And `idle`, the milliseconds that the loop can wait before it has work of its own, which is `0` when the budget ended the poll with work still ready, and `-1` when only sockets, workers or the platform can bring work. |
| `rendering` | The counters of the frame composer and of every renderer by name, where the counters of one name add up, so `drawCalls`, `passes` and `uploadedBytes` count the whole frame. The counters `pipelinesCompiled` and `pipelinesRestored` count the pipelines that the driver compiled since the start and those that the device took from an earlier start of the app, as the [graphics device](../graphics/rhi.md#pipelines-that-outlive-the-run) keeps them. The 2D renderer adds `canvases`, `sprites`, `instances`, `vertices`, `indices`, `pathBuilds`, `lights`, `occluders`, `shadows` and `textureSwitches`, and the 3D renderer adds `views3D`, `stereoViews3D`, the views of the two eyes of an XR session that drew both eyes in one pass of two views, `stillViews3D`, the views that held still since the frame before, `settledViews3D`, the views that hold still and finished gathering the frames of their effects and their antialiasing, so the next frames draw the same image while nothing changes, as the [antialiasing of 3D](../3d/rendering.md#antialiasing) describes, `instances3D`, `culled3D`, `distanceCulled3D`, the instances past their draw distances, `occlusionCulled3D`, the instances that occluders hid, `testedCopies3D`, the copies of batches and runs that the GPU tested against the frustum, the occluders and the cascades of shadows, `lodDraws3D`, the instances drawn at a coarser level of detail, `triangles3D`, the triangles that every pass of 3D sent to the GPU, `lights3D`, `lightsCut3D`, `decals3D`, the decals that the views drew, `decalsCut3D`, the decals past the limit of a view, `reflectionProbes3D`, the reflection probes that the views took, `reflectionProbesCut3D`, those past the limit of a view, `reflectionProbeFaces3D`, the faces of their captures that the frame drew, `lightProbeGrids3D`, the grids of light probes that the views took, `lightProbeGridsCut3D`, those past the limit of a view, `lightProbeFaces3D`, the faces of their captures that the frame drew, `lightProbeRays3D`, the rays that the grids that follow their world sent in the frame, `fogVolumes3D`, the volumes of fog that the views showed, `fogVolumesCut3D`, those past the limit of a view, `shadowCasters3D`, the instances that the shadow maps drew, `shadowTiles3D`, the tiles of the shadow atlas that the frame drew, `shadowTilesCached3D`, the tiles of spot and point lights that the atlas kept without a draw, `pipelineChanges3D`, `waitingDraws3D`, the draws that the frame skipped while their pipelines compiled in the background, `effects3D`, the effects that the views ran, and `degraded3D`, the count of the [features that the views drew with less](../3d/performance.md#what-a-device-draws-with-less) than the app asked for. |
| `memory` | Bytes of `scripts`, the memory of the scripts of the app, which is the heap of Lua in a Lua app. Estimated bytes of `textures`, of `targets` for render targets, of `batches` for the GPU instance buffers of static sprite batches, of `meshes` for the vertices, indices, skins and morph targets of 3D meshes and for the buffers of their pools, of `buffers` for the vertex, index and instance buffers through which the renderer streams sprites, shapes, text and batches every frame, and of `sounds`. The bytes of `copies`, the compressed content that brings textures, buffers and meshes back [after a lost GPU device](../graphics/rhi.md#the-app-goes-on). And `gpuSpare`, the bytes of memory that the GPU device holds for later beyond what its objects take, such as empty memory blocks and the parts of its upload memory that the last frames left empty, which [`graphics.trim`](graphics.md#graphicstrim) gives back. And `tracked`, a table that maps each category under which a plugin counts the memory it allocates itself through the service `haylen.core.Memory` of the plugin contract, such as `maps.tiles`, to a table with its `bytes` now and its `peak`. |
| `layout` | What the [layout](../ui/ui.md#how-the-layout-works) of the UI did in the last frame. `measures` counts the measures that worked out the size of a node, and `cacheHits` the measures that the cache of a node answered without work. `arranges` counts the nodes that placed their content, which skips a node that keeps its place and holds nothing that changed. `roots` holds the subtrees that laid out again by their reason: `area`, a GUI that got another area or display, `environment`, a change that every node reads, such as the theme, the fonts, the text scale or the language, and `change`, a node that changed, such as a property or its text. In a frame where nothing changed, `measures`, `arranges` and `roots` stay at `0`, while the nodes that lay out what they show as they draw, such as the cells of a collection and the content of a dialog, add only `cacheHits`. The windows of the debug tools stay out of these numbers. |
| `counts` | `scenes` on the stack, root `tweens`, `timers`, playing `voices`, `assetsCached`, `assetsPending`, open `sockets`, the `bodies2d` and `contacts2d` of 2D physics, the `bodies3d` of 3D physics, and live `particles2d`. |
| `buses` | The audio buses by name, such as `music` and `sfx`. Each holds the `voices` that play through it, how many of them are `playing` and `paused`, and `processing`, whether its process mode runs in the current pause state. |
| `pools` | The pools of the GPU device by name, `images`, `buffers`, `samplers`, `programs` and `pipelines`, and the ones that a graphics API adds, `descriptorSets` on Vulkan and `bindGroups` on WebGPU, each with `used` and `size`. A full pool makes the next GPU object fail. |
| `objects` | Every counted type by name, each with `kind` (`'userdata'` or `'native'`), `created`, `alive`, `destroyed` and `bytes`, as [object counts](#object-counts-and-events) describe. |

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

timer.every(5, function()
    local stats = debug.stats()
    print(string.format('%.0f FPS, 1%% low %.2f ms, scripts %.1f MB', stats.frame.fps, stats.frame.onePercentLow, stats.memory.scripts / 1048576))
    if stats.frame.inputAge then
        print(string.format('Input reaches the screen after %.1f ms.', stats.frame.inputAge))
    end
    print(stats.rendering.drawCalls .. ' draw calls, ' .. stats.pools.images.used .. ' of ' .. stats.pools.images.size .. ' images')
    if stats.layout.measures > 0 then
        print(stats.layout.measures .. ' measures, ' .. stats.layout.cacheHits .. ' answered by the cache')
    end
    if stats.eventLoop.idle == 0 then
        print(string.format('The event loop left work for the next frame after its budget of %.2f ms.', stats.eventLoop.budget))
    end
    local sprites = stats.objects['haylen.Sprite2D']
    if sprites then
        print(sprites.alive .. ' sprites alive, ' .. sprites.created .. ' created so far')
    end
end)
```

### Drawings

Drawings show what the app draws and simulates. They draw over every canvas that the app draws, in the coordinates of that canvas, on top of everything else and unlit, and over every view of 3D in meters, as [`graphics3d.addDebugDrawer`](graphics3d.md#graphics3dadddebugdrawername-fn-options) describes. The canvas of the UI, whose units are not those of the app, gets none, and so does a canvas that the app begins with the [canvas option](graphics2d.md#canvas-options) `debugDrawings = false`. Each drawing has a name:

| Drawing | What shows |
| --- | --- |
| `'physics2d'` | The bodies, shapes, joints and contact points of every live physics world that [`physics2d.world`](physics2d.md#physics2dworldworld-options) made, in world and render target canvases. The physics world of a world that ended, such as the world of a scene that unloaded, never draws again, even before the collector frees it. The lines keep the same width on the screen at any zoom. Bodies take the colors of their state: awake, sleeping, static or kinematic. |
| `'audio'` | A ring around every positional voice where its sound starts to fade, a fainter ring where the fade ends, and the cones of a voice that sounds louder in front of it, for the voices of the plane in the canvases of the world and for those of the world in every view of 3D, as the [guide of spatial audio](../audio/spatial.md#seeing-the-voices) describes. |
| `'bounds2d'` | An outline around every sprite, sprite of a batch, nine-slice piece and baked batch, named after the path of the texture that the assets loaded it from, and a fainter outline around every text block, in every canvas. |
| `'navigation2d'` | The edges of the triangles of every navigation mesh of 2D with its walls and the edges of its tiles, its links and obstacles, and the agents of every crowd with their velocity and the path ahead to their target, in every canvas of the world, as the [guide of navigation](../2d/navigation.md#debug-drawing) describes. |
| `'navigation3d'` | The edges of the polygons of every navigation mesh of 3D with its walls and the edges of its tiles, its links and obstacles, the cells of every navigation volume by area under a label of the radius of its agent, and the agents of every crowd with their velocity and the path ahead to their target, in every view of 3D, as the [guide of navigation](../3d/navigation.md#debug-drawing) describes. |
| `'physics3d'` | The edges of the shapes of the bodies and soft bodies of every live physics world that [`physics3d.world`](physics3d.md#physics3dworldworld-options) made, grey when static, green when kinematic, yellow when dynamic and red while asleep, and their joints with their limits, in every view of 3D, as the [guide of physics](../3d/physics.md#debug-drawing) describes. |
| `'lights3d'` | The shape of every visible light of the world of each view of 3D, in its color: the disk and the parallel rays of a directional light, the sphere that a point light reaches, the two cones of a spot light, the frame of a rectangle or disk light and a small sphere for an ambient or a hemisphere light, as the [guide of lighting](../3d/lighting.md#seeing-lights-and-shadows) describes. |
| `'shadows3d'` | What the shadows of each view of 3D cover: a tint on the surfaces that take each cascade of the sun, and the volume that each shadow tile of the spot and point lights sees, as the [guide of lighting](../3d/lighting.md#seeing-lights-and-shadows) describes. |
| `'bounds3d'` | The box of every visible mesh of the world of each view of 3D, and the sphere that holds a skinned or morphed mesh, a cloud of splats or a batch of copies, which the view culls by. |
| `'skeletons3d'` | The bones of the pose that bends each skinned mesh of a node, with their axes, through every surface, in every view of 3D of the world. |
| `'cameras3d'` | The space that every camera component of the nodes of the world of each view of 3D sees, with the name of its node. |
| `'paths3d'` | The curve of every `path3d` component of the world of each view of 3D, with its up, the name of its node and an arrow at its start, as the [guide of paths](../3d/paths.md#marking-places) describes. |
| `'markers3d'` | The axes, a ball and the name of every `marker3d` component of the world of each view of 3D. |
| Any other name | The drawers that the app or a plugin adds with [`debug.addDrawer`](#debugadddrawername-fn-options) for the canvases of 2D and with [`graphics3d.addDebugDrawer`](graphics3d.md#graphics3dadddebugdrawername-fn-options) for the views of 3D. |

The key F4 turns every drawing off while any is on, and otherwise turns on every drawing that the engine and the app know, and so does the key `p` in the terminal of `haylen app run`. The function `debug.setDrawKey` picks another key, and `debug.setDrawing` switches one drawing from Lua. The setting `"debug": {"drawings": ["physics2d", "bounds2d"]}` in `haylen.json` starts the app with drawings on, as the [Lua guide](../core/lua.md#haylenjson) lists. When an app gives both shortcuts the same key, the key of the statistics wins.

#### debug.setDrawing(name, enabled)

Turns the drawing named `name` on or off. A name that no drawer has yet stays on, and shows once a drawer of that name is added.

```lua
local debug = require('haylen.debug')

debug.setDrawing('bounds2d', true)
```

#### debug.drawing(name)

Returns `true` while the drawing named `name` is on.

```lua
local debug = require('haylen.debug')

print(debug.drawing('physics2d'))
```

#### debug.drawings()

Returns the names of the drawings that are on, in the order of their names.

```lua
local debug = require('haylen.debug')

print(table.concat(debug.drawings(), ', '))
```

#### debug.drawingNames()

Returns the names of every drawing that the engine and the app know, those of the table above and those of the drawers that the app and its plugins added, in the order of their names.

```lua
local debug = require('haylen.debug')

for _, name in ipairs(debug.drawingNames()) do
    print(name, debug.drawing(name))
end
```

#### debug.setDrawKey(key)

Picks the key that turns every drawing on or off, by the [key names](input.md#key-names) of `haylen.input`. The default key is `'f4'`. The value `nil` turns the shortcut off.

```lua
local debug = require('haylen.debug')

debug.setDrawKey('f6')
```

#### debug.drawKey()

Returns the name of the key that switches the drawings, or `nil` when the shortcut is off.

```lua
local debug = require('haylen.debug')

print(debug.drawKey()) -- f4
```

#### debug.addDrawer(name, fn, options)

Adds a drawer to the drawing named `name`. While the drawing is on, the drawer calls `fn(kind)` in every canvas of 2D just before the canvas closes, where `kind` is `'world'`, `'screen'` or `'target'`. The function draws with [`haylen.graphics2d`](graphics2d.md) in the coordinates of the canvas, such as the path of an enemy or the cells of a navigation grid.

It returns the [`Connection`](signal.md#connection) of the drawer. Its method `disconnect` removes the drawer, and its property `blocked` holds it. The argument `options` is an optional table whose `owner`, a table or a userdata such as a scene, removes the drawer when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. Without an `owner`, the drawer takes the default owner.

An empty name raises a bad argument error with `a drawing needs a name`. An owner of another type raises `An owner must be a table or a userdata, not <type>.`, and an unknown option raises `Unknown option "<key>".`.

```lua
local debug = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local level = {enemies = {{x = 100, y = 200, range = 120}}}
function level:enter()
    debug.addDrawer('ranges', function(kind)
        if kind ~= 'world' then
            return
        end
        for _, enemy in ipairs(self.enemies) do
            graphics2d.drawRing(enemy.x, enemy.y, enemy.range, 2 * graphics2d.canvasUnitSize(), '#C0FF4040')
        end
    end, {owner = self})
end
scene.push(level)
```

### Object counts and events

The statistics count the objects of every type that were created, are alive and were destroyed:

- Every userdata type that holds something to free counts under its type name, such as `haylen.Sprite2D` or `haylen.Tween`, from the moment Lua creates the value until the garbage collector frees it. Plain values, such as vectors, rotations, matrices and colors, hold nothing to free, so the collector drops them without a call and nothing counts them.
- Engine resources count under their own names: `Texture` and `RenderTarget` with the bytes of their pixels, `Font`, `FontFamily`, `RichText`, `Sound` with the bytes of its samples or its encoded file, `PhysicsBody2D`, `PhysicsContact2D`, `PhysicsBody3D`, `ParticleEmitter2D`, `Particle`, `Gui`, `UiCell`, `VectorImage`, `Tween` and `Owner`, an owner of the plugin contract.
- A C++ project counts its own types with `haylen::debug::ObjectCounter` and `TrackedObject`.

[`debug.stats`](#debugstats) returns the counts in `objects`. The events `objectCreated` and `objectDestroyed` report each object as it comes and goes, as [events](#events) describe. They cost time in an app that creates many objects every frame, so they start off.

#### debug.setObjectEvents(enabled)

Turns the events `objectCreated` and `objectDestroyed` on or off. The setting `"debug": {"objectEvents": true}` in `haylen.json` turns them on from the start.

```lua
local debug = require('haylen.debug')
local events = require('haylen.events')

debug.setObjectEvents(true)
events.on('objectDestroyed', function(object)
    print(object.count .. ' ' .. object.type .. ' destroyed')
end)
```

#### debug.objectEvents()

Returns `true` while object events are on.

```lua
local debug = require('haylen.debug')

if debug.objectEvents() then
    print('Every object creation is published.')
end
```

### Monitors

A monitor is a function that the engine calls once per frame to sample a number the app cares about, such as the enemies alive or the size of a queue. The statistics window shows every monitor with its value and a graph of its last 240 samples, and `debug.monitors()` returns them.

#### debug.addMonitor(name, fn, options)

Adds a monitor named `name`, which calls `fn` once per frame and shows the number it returns in the statistics window. It returns the [`Connection`](signal.md#connection) of the monitor. A monitor with the same name is replaced, which ends the connection of the old one. The method `connection:disconnect()` removes the monitor. While `connection.blocked` is `true`, the monitor keeps its value and history without calling `fn`.

The argument `options` is an optional table. Its `owner`, a table or a userdata such as a scene, removes the monitor when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. The owner keeps `fn`, so `fn` may refer to the owner without keeping it alive. Without an `owner`, the monitor takes the default owner.

An owner of another type raises `An owner must be a table or a userdata, not <type>.`, and an unknown option raises `Unknown option "<key>".`. A monitor that raises an error stops the app with the error screen, and so does one that returns something other than a number, with `A debug monitor function returns a number.`.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local enemies = {}
debug.addMonitor('enemies', function()
    return #enemies
end)
local memory = debug.addMonitor('Lua memory (KB)', function()
    return collectgarbage('count')
end)
memory.blocked = true

local level = {}
function level:enter()
    self.bullets = {}
    debug.addMonitor('bullets', function()
        return #self.bullets
    end, {owner = self})
end
scene.push(level)
```

#### debug.removeMonitor(name)

Removes the monitor named `name` and returns whether there was one.

```lua
local debug = require('haylen.debug')

debug.addMonitor('score', function() return 0 end)
print(debug.removeMonitor('score')) -- true
print(debug.removeMonitor('score')) -- false
```

#### debug.monitors()

Returns every monitor as a table with `name`, the last `value` and `history`, the recent samples oldest first.

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

timer.every(2, function()
    for _, monitor in ipairs(debug.monitors()) do
        print(monitor.name .. ' = ' .. monitor.value .. ' over ' .. #monitor.history .. ' frames')
    end
end)
```

### Windows

The debug tools draw their windows, such as the statistics, the inspector and the textures, as GUIs of [`haylen.ui`](ui.md) in the theme `debug`, dark and translucent in the font that the engine embeds whatever the theme and the font families of the app. They show above every GUI of the app and inside the safe area, and the person moves each one by its title bar, scrolls its body with a finger, the wheel or the trackpad and closes it with its close button. A script adds a window of its own, such as a panel of the state of a level, with `debug.addWindow`.

#### debug.addWindow(description, options)

Adds a window to the debug tools and shows it at once. It returns the [`DebugWindow`](#debugwindow) of the window. The table `description` takes these fields.

| Field | Type | Default | Description |
| --- | --- | --- | --- |
| `title` | String | Required | The title of the window, which names it in its title bar. |
| `body` | Function | Required | Returns the node tables of the body, a list of nodes of the [component kinds of `haylen.ui`](ui.md#component-kinds), each time the window shows and after `refresh`. The nodes are plain data, so their events reach `on` instead of handlers of their own. The body is as tall as the window at least, so its nodes with `grow` share the room that the others leave. |
| `on` | Function | None | Hears every event of a node of the body as one table with the fields of the event, its `id` and its `name`, such as `{id = 'save', name = 'click'}`. |
| `onClose` | Function | None | Runs when the person closes the window. |
| `side` | `'start'` or `'end'` | `'start'` | The edge of the safe area that the window first shows along. |
| `width`, `height` | Number | `720`, `860` | The size the window first shows at, in UI units, which the safe area bounds. |

The argument `options` is an optional table. Its `owner`, a table or a userdata such as a scene, removes the window when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. The owner keeps the functions of the window. Without an `owner`, the window takes the default owner. A body function that raises an error or returns something other than a list of node tables stops the app with the error screen.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local level = {}
function level:enter()
    self.enemies = 3
    self.panel = debug.addWindow({
        title = 'Level',
        width = 420,
        height = 300,
        body = function()
            return {
                {kind = 'label', text = 'Enemies ' .. self.enemies},
                {kind = 'button', id = 'spawn', text = 'Spawn an enemy'},
            }
        end,
        on = function(event)
            if event.id == 'spawn' and event.name == 'click' then
                self.enemies = self.enemies + 1
                self.panel:refresh()
            end
        end,
    }, {owner = self})
end
scene.push(level)
```

#### DebugWindow

The handle of a window that `debug.addWindow` added. The debug tools own the window, so the handle reads as released once the window left them, through `remove` or the end of its owner.

| Member | Description |
| --- | --- |
| `window:refresh()` | Builds the body again from its function in the next frame that shows the window. |
| `window:remove()` | Takes the window out of the debug tools for good. |
| `window.shown` | Whether the window shows. Set it to `false` to hide the window and to `true` to show it again, and the close button sets it to `false`. |
| `window.title` | The title of the window, read only. |

### Profiler

The engine measures every frame in named scopes: `scripts` for promises, coroutines and platform replies, `fixedUpdate`, `update`, `render` with `ui` inside it for the layout and drawing of the GUIs, and `submit`. These rules hold:

- App scopes nest inside the scope that is running. So a scope opened in the `update` callback of a scene sits under `update`, at depth 1.
- Scopes with the same name under the same parent add up within a frame, and their `calls` count how often they ran.
- Scopes left open, such as by an error, close with the scope around them, or at the end of the frame.
- Scopes opened outside a frame, such as at the top level of `source/main.lua`, are not recorded.

#### debug.frame()

Returns the measurements of the last finished frame as a table. Before the first frame every number is `0`, and `scopes` is empty.

| Field | Type | Meaning |
| --- | --- | --- |
| `milliseconds` | number | The work of the last frame, from the start of its update to the end of its rendering, in milliseconds. |
| `average` | number | The average work of the recent frames, in milliseconds. |
| `fps` | number | The frames per second that the display showed over the recent frames, or `0` before the second frame. It comes from the intervals that the platform reports for the frames it shows: the display link on Apple platforms, the timestamps of `requestAnimationFrame` on the web, the Choreographer on Android and the time between presented frames on the desktops. So it holds the wait for the display and the frames it missed, unlike the work of the frames. |
| `gpuMilliseconds` | number or `nil` | The time that the GPU took for the last frame it finished, which lags a frame or two behind. It is `nil` where the GPU device does not measure it, which the [capability matrix](../graphics/rhi.md#capability-matrix) lists for each graphics API, and before the GPU finished a frame. |
| `gpuPasses` | list or `nil` | The passes of the last frame that the GPU finished, in the order they ran, while [`debug.setPassTiming`](#debugsetpasstimingenabled) is on. It is `nil` while it is off, where the GPU device does not measure passes and until the GPU finished the first measured frame. |
| `scopes` | list | The scopes of the last frame, parents before their children. |

Every scope is a table with these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the scope. |
| `milliseconds` | number | The time spent in the scope during the frame, added over every call. |
| `calls` | integer | How many times the scope ran during the frame. |
| `depth` | integer | The nesting level, where `0` is a top level scope. |

Every pass of `gpuPasses` is a table with these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name that the renderer gave the pass. |
| `milliseconds` | number | The time that the GPU took for the pass, counted from the end of the pass before it. |
| `compute` | boolean | Whether the pass ran compute programs instead of draws. |

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

timer.every(1, function()
    local frame = debug.frame()
    print(string.format('%.0f FPS, %.2f ms', frame.fps, frame.milliseconds))
    for _, scope in ipairs(frame.scopes) do
        print(string.rep('  ', scope.depth) .. scope.name .. ' ' .. string.format('%.2f ms', scope.milliseconds) .. ' x' .. scope.calls)
    end
end)
```

#### debug.setPassTiming(enabled)

Turns the measuring of each pass of the GPU on or off. It starts off, since it costs the GPU a little for every pass. While it is on, `gpuPasses` of [`debug.frame()`](#debugframe) lists the passes with their times, a few frames after it was turned on. On a GPU device without the capability `passTiming` of [`graphics.capabilities()`](graphics.md#graphicscapabilities) nothing is measured, and `gpuPasses` stays `nil`.

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

debug.setPassTiming(true)
timer.every(1, function()
    for _, pass in ipairs(debug.frame().gpuPasses or {}) do
        print(string.format('%s took %.2f ms', pass.name, pass.milliseconds))
    end
end)
```

#### debug.passTiming()

Returns whether `debug.setPassTiming` turned the measuring of the passes on.

#### debug.frameHistory()

Returns the durations of the recent frames in milliseconds, oldest first. The history holds up to 240 frames.

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

timer.every(5, function()
    local slowest = 0
    for _, milliseconds in ipairs(debug.frameHistory()) do
        slowest = math.max(slowest, milliseconds)
    end
    print(string.format('The slowest recent frame took %.2f ms.', slowest))
end)
```

#### debug.beginScope(name)

Opens a profiler scope named `name` inside the scope that is running. Every `beginScope` needs a matching [`debug.endScope`](#debugendscope).

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

scene.push({
    enemies = {},
    update = function(self, dt)
        debug.beginScope('enemies')
        for _, enemy in ipairs(self.enemies) do
            enemy.x = enemy.x + enemy.speed * dt
        end
        debug.endScope()
    end,
})
```

#### debug.endScope()

Closes the scope that the last `beginScope` opened. Closing a scope while no scope of `beginScope` is open, such as the scope of the engine that the code runs in, raises `A profiler scope was closed without being opened.`.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        debug.beginScope('pathfinding')
        local steps = 0
        for _ = 1, 1000 do
            steps = steps + 1
        end
        debug.endScope()
    end,
})
```

#### debug.profile(name, fn, ...)

Calls `fn` with the remaining arguments inside a scope named `name`, and returns everything that `fn` returns. An error that `fn` raises reaches the caller unchanged, and the scope still closes by the end of the frame. The function `fn` cannot yield, so it cannot await a promise, and a yield raises `attempt to yield across a C-call boundary`. An error of the [execution budget](../core/lua.md#the-execution-budget) inside it names the step of the engine that runs it, such as `update`, not the scope.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local function findPath(fromX, fromY, toX, toY)
    return {{fromX, fromY}, {toX, toY}}
end

scene.push({
    update = function(self, dt)
        self.path = debug.profile('findPath', findPath, 0, 0, 10, 4)
    end,
})
```

### Log

The engine keeps the last 200 lines that the app, the engine and Varn logged, from any thread.

#### debug.recentLog(count)

Returns up to `count` of the most recent log lines, oldest first, or every kept line when `count` is left out. A negative `count` raises a bad argument error with `expected a non-negative integer`. Every line is a table with these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `level` | string | `'debug'`, `'info'`, `'warning'` or `'error'`. |
| `message` | string | The line as it was printed. |

```lua
local debug = require('haylen.debug')
local log = require('haylen.log')

log.warning('The well is dry.')
for _, line in ipairs(debug.recentLog(5)) do
    if line.level == 'warning' or line.level == 'error' then
        print(line.message)
    end
end
```

### Traces

A trace records a span of frames into a file in the trace event JSON format, which the profilers of browsers and trace viewers open. So the work of each frame shows on a timeline. A trace has a lane for each thread:

- `frame`, with every frame and every profiler scope, nested as they ran.
- A lane for each worker of the task pool and of the I/O pool, with the jobs it ran as `job` and `ioJob`.
- The loads, on the lane of the thread that did each step, named by the step and the path: `read content/sprites/hero.png` for each whole read of a file of the package, `decode sprites/hero.png` for the decoder of an asset, `upload sprites/hero.png` for each part of the data of a large asset, such as a model, that reaches the GPU on the frame thread and `create sprites/hero.png` for the step on the frame thread that makes the asset, such as its texture on the GPU. A step inside a job shows nested in its `job` or `ioJob`, so a slow load shows which file it was and where its time went.
- `gpu`, with the time that the GPU took for each frame as `gpuFrame`, where the GPU device measures it, as the [capability matrix](../graphics/rhi.md#capability-matrix) lists. Elsewhere the lane stays empty. A GPU span ends when the frame thread learns that the GPU finished, a frame or two after the frame it measures. So its length is exact, while its place on the timeline is late.
- `gpu passes`, with the time that the GPU took for each pass of those frames, named after the pass, where the GPU device measures passes. A trace measures them while it records, whatever `debug.setPassTiming` says, and has no such lane elsewhere.

A trace keeps at most 262144 spans in memory by default, and counts the spans it drops once it is full. Recording costs a lock per span, so a trace measures a little more than the frames take without one.

#### debug.startTrace(options)

Starts recording a trace. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frames` | integer | none | Stops recording after this many frames, while the trace waits for `debug.stopTraceAsync` to write it. Without it, the trace records until it stops. Fewer than 1 raises `A trace records at least 1 frame.`. |
| `capacity` | integer | `262144` | The most spans that the trace keeps. Fewer than 1 raises `A trace holds at least 1 span.`. |

Starting while a trace records raises `A trace is already recording. Stop it with "debug.stopTraceAsync" before starting another.`, and an unknown option raises `Unknown option "<key>".`.

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')

debug.startTrace({frames = 300})
timer.after(6, function()
    debug.stopTraceAsync('traces/menu.json')
end)
```

#### debug.tracing()

Returns whether a trace records. It turns `false` once a trace with `frames` recorded them.

```lua
local debug = require('haylen.debug')

print(debug.tracing())
```

#### debug.stopTraceAsync(path, options)

Stops the trace and writes it to the file `path` of [user storage](storage.md), on the I/O pool. It returns a promise that resolves with `{path, spans, dropped}`, the number of spans written and the number that the full trace dropped, or rejects with the error of the write. Calling it without a trace raises `No trace is recording. Start one with "debug.startTrace".`. The table `options` is optional, and an unknown option raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The trace stops when the call is made, and a call that its owner or its cancellation gives up rejects with the message `The call "debug.stopTraceAsync" was cancelled.`. A trace that the call gave up before its write started is not written, while a write that already runs still completes, since the I/O pool cannot take it back. The file is JSON, which the profilers of browsers and trace viewers open. A job, a read or a decode that still runs when the trace stops is in the file as a span that began and has not ended, which trace viewers draw up to the end of the trace.

```lua
local async = require('async')
local debug = require('haylen.debug')
local timer = require('haylen.timer')

debug.startTrace()
async.spawn(function()
    timer.waitAsync(5):await()
    local trace = debug.stopTraceAsync('traces/level.json'):await()
    print('Wrote ' .. trace.spans .. ' spans to ' .. trace.path)
end)
```

### GPU captures

A GPU capture records every command that the GPU device of the app runs during a few frames into a file of the capture tool of its graphics API. The debugger of that tool opens the file and replays each draw with its pipeline, its bindings and its textures. So a frame that draws wrong on one device is captured there and studied on a computer. The capture tool must be in the app before its GPU device starts, which the [capture tools section of the RHI guide](../graphics/rhi.md#frame-captures) explains for each graphics API:

| Graphics API | Capture tool | File |
| --- | --- | --- |
| Metal | The frame capture of Metal, which the Debug runs of `haylen app run` turn on and Xcode opens. | `.gputrace` |
| Direct3D 12 | PIX when PIX launched the app for a GPU capture, or else RenderDoc when RenderDoc launched the app. | `.wpix` or `.rdc` |
| Direct3D 11, Vulkan, OpenGL and OpenGL ES | RenderDoc when RenderDoc launched the app. | `.rdc` |
| WebGPU and WebGL2 | None, since browsers give a page no capture tool. | None |

Captures go to the folder `gpu-captures` of the [storage folder](storage.md#the-storage-folder) of the app, named after the time they started, such as `gpu-captures/2026-11-03-14-05-09-123.gputrace`. RenderDoc adds the number of the first frame it captured to the name, such as `2026-11-03-14-05-09-123_frame482.rdc`. A capture starts at once and ends after the given number of frames was submitted, so it records the rest of the frame that asked for it and the frames after it. Each capture that ends writes its path into the log, and a development run reports it to the development server, whose terminal prints it.

Besides this function, the console command `gpuCapture`, the key `g` of [`haylen app run`](../reference/commands.md) and the command [`haylen app capture`](../reference/commands.md) ask the app for a capture.

#### debug.gpuCaptureTool()

Returns the capture tool of the GPU device: `'metalFrameCapture'`, `'renderDoc'`, `'pix'` or `'none'` when the device has none.

```lua
local debug = require('haylen.debug')

print(debug.gpuCaptureTool())
```

#### debug.captureGpuAsync(options)

Captures the next frames of the GPU. It returns a promise that resolves with `{path, tool, frames}` once the capture tool wrote the file: its absolute path, the name of the tool and the number of frames. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frames` | integer | `1` | The number of frames that the capture records. Fewer than 1 raises `A GPU capture records at least 1 frame.`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The promise rejects with the table `{code, message}`, which `await` returns as its third value:

| Code | When |
| --- | --- |
| `unsupported` | The GPU device has no capture tool. The message says what is missing and how to get it, such as `RenderDoc is not loaded into the app. Launch the app from RenderDoc, through its "Launch Application" panel or "renderdoccmd capture", which loads it before the graphics API starts, and capture again.` |
| `busy` | A capture records already, with `A GPU capture is already recording. Wait for it to end before capturing again.`. |
| `failed` | The capture tool refused to start or wrote no file, or the GPU was lost while the capture recorded, with the reason, which the log shows too. |
| `cancelled` | The owner or the cancellation gave the call up first, with `The call "debug.captureGpuAsync" was cancelled.`. The capture still records its frames and writes its file, whose path the log shows, since a capture tool cannot stop halfway, while a call that is given up from the start records nothing. |

An unknown option raises `Unknown option "<key>".`.

```lua
local async = require('async')
local debug = require('haylen.debug')

async.spawn(function()
    local capture, message, failure = debug.captureGpuAsync({frames = 2}):await()
    if capture then
        print('Captured ' .. capture.frames .. ' frames with ' .. capture.tool .. ' into ' .. capture.path)
    else
        print('No capture (' .. failure.code .. '): ' .. message)
    end
end)
```

### Crashes and breadcrumbs

A breadcrumb is a step of the app that a crash report shows, such as opening a screen or buying an item, with data of the app. The engine keeps the last 100 breadcrumbs. Each one publishes the event `breadcrumbAdded`, so a plugin of crash reports or analytics forwards it to its service. The engine itself sends nothing anywhere.

The engine captures native crashes, which no Lua error handler sees, such as a fault in a plugin, a driver or the engine. It catches fatal signals on macOS, iOS, iPadOS, tvOS, Mac Catalyst, Linux and Android, and unhandled exceptions on Windows. The thread that plays the frames handles a fatal signal on a stack of its own, so a stack overflow there is caught too, and on Android every thread has such a stack. On Windows every thread keeps room on its stack for the handler. The SDK of tvOS marks these alternate stacks unavailable, so on tvOS a stack overflow ends the app without a report, while every other fatal signal still writes one. The crash writes a small report into the user storage of the app, then goes on to the crash handler that was there before, with the information of the crash itself, or to the system. So the crash reporters of the system and of plugins still receive it, as the [plugin guide](../platform/plugins.md#native-crashes) explains.

The report holds the reason of the crash, the last 30 breadcrumbs, the last 20 log lines, and the name, identifier and version of the app. The engine prepares it at the end of each frame that added a breadcrumb or logged a line, so the crash writes text that exists already. The next start of the app reads it once with `debug.lastCrash()`.

Browsers have no native crashes, since a fault of WebAssembly ends as a JavaScript error, which reaches the page through `onError`. So the web never has a report. Errors of Lua scripts go to the [error screen](../core/lua.md#errors-and-stack-traces), not to crash reports.

#### debug.addBreadcrumb(message, data)

Adds a breadcrumb with the string `message` and an optional table `data` of JSON values, and publishes `breadcrumbAdded`. Data that JSON cannot hold, such as a function, raises an error.

```lua
local debug = require('haylen.debug')

debug.addBreadcrumb('Opened the shop.', {items = 12})
```

#### debug.breadcrumbs()

Returns the kept breadcrumbs, oldest first, each as `{time, message, data}`, where `time` is the seconds since 1970.

```lua
local debug = require('haylen.debug')

for _, crumb in ipairs(debug.breadcrumbs()) do
    print(os.date('%H:%M:%S', math.floor(crumb.time)) .. ' ' .. crumb.message)
end
```

#### debug.lastCrash()

Returns the report of the native crash that ended the last run of the app, or `nil`. A report is `{reason, context}`:

- `reason` is `'segmentationFault'`, `'busError'`, `'illegalInstruction'`, `'arithmeticError'`, `'abort'` or `'trap'` on the platforms with signals, and `'accessViolation'`, `'stackOverflow'`, `'illegalInstruction'`, `'divideByZero'`, `'breakpoint'` or `'exception'` on Windows.
- `context` holds `app` with `name`, `identifier`, `version` and `build`, `breadcrumbs` as `{time, message, data}`, and `log` as `{level, message}`. Each message and line keeps at most 256 characters. When the context would pass 32 KiB, it drops the log and the data of the breadcrumbs.

The engine removes the report once it read it, so the next start holds none.

```lua
local debug = require('haylen.debug')

local crash = debug.lastCrash()
if crash then
    print('The last run stopped with ' .. crash.reason .. '.')
end
```

### Console

The developer console runs commands that the engine, plugins and the app register, typed as one line, such as `gold 50` or `say "Hello there"`. Spaces separate the words, double quotes keep spaces inside one word, and a backslash keeps the next character as it is. Each command declares the kinds of its arguments, and the console checks and converts them before the command runs. So a command receives integers, numbers, booleans and strings, never text it has to parse.

The lines come from outside the app, so a phone, a TV and a browser take them the same way a desktop does:

- In a Debug run of `haylen app run`, the key `d` opens the console in the terminal, with a line at the bottom that the log of the app never mixes with. Each line runs in every connected app, and the result prints above the line. Tab completes the names of the commands and the values of boolean arguments, the arrows go through the lines typed before, and Escape or Enter on an empty line goes back to the keys of the run, as the [distribution guide](../tools/distribution.md) describes for the console of the run.
- A web page runs a line with the request `console` of the [editor contract](../tools/build.md#the-editor-contract).
- The app runs a line with [`debug.runCommand`](#debugruncommandline), such as from a cheat menu of its own.

The console takes lines from outside the app in development runs, and `"debug": {"console": true}` in `haylen.json` turns that on in any other run. While it is off, a line from outside fails with an error, but the app still registers and runs its own commands with `debug.runCommand`.

The engine registers these commands:

| Command | Meaning |
| --- | --- |
| `help [word]` | Lists the commands with how to type them and what they do, or shows the one it names. |
| `stats [word]` | Shows the [statistics](#statistics) in the mode `off`, `compact` or `full`, or in the next mode when the line names none, as F3 does. |
| `draw [word] [boolean]` | Turns the [debug drawing](#drawings) it names on or off, such as `draw physics2d`, or switches it when the line leaves the state out. Without a name, it switches every drawing, as F4 does. A name that no drawing has fails with `There is no drawing "<name>". The drawings are "bounds" and "physics".`, which lists the drawings of the app. |
| `timeScale [number]` | Sets the time scale of the app, such as `timeScale 0.25` for slow motion, or shows it when the line leaves it out. |
| `pause [boolean]` | Pauses or resumes the app, or switches between the two when the line leaves the state out. |
| `restart` | Restarts the app. |
| `inspector [boolean]` | Shows or hides the [inspector](#inspector) window, or switches it when the line leaves the state out. |
| `textures [boolean]` | Shows or hides the [texture window](#textures), or switches it when the line leaves the state out. |
| `inspect [word]` | Lists the values at a path of the inspector, such as `inspect scenes.1`, or its roots when the line names none. |
| `set <word> <text>` | Sets a value at a path of the inspector from text, such as `set watched.player.speed 300`. |
| `guiTree` | Lists the nodes of every mounted GUI with their kind, id, bounds, states and how many times they painted, as the [GUI inspector](../tools/developer-tools.md#the-gui-inspector) describes. |
| `guiStyle <word>` | Lists the style of the node with the id, every value with the layer and the block that gave it, such as `guiStyle play`. An id that no mounted GUI has fails with `No mounted GUI has a node with the id "<id>".`. |
| `guiFocus` | Shows the nodes from the root of a GUI to the one with the focus, and the targets that the search of the focus saw in the last frame. |
| `guiEvents [boolean]` | Lists the events that the nodes reported in the last frames, or turns the log of the events on or off. |
| `guiCounters` | Shows how many nodes measured, arranged, resolved their style and painted again in the last frame, with the reasons that laid subtrees out again, as [`ui.counters`](ui.md#uicounters) returns them. |
| `layoutBounds [boolean]` | Draws the bounds, the margins, the paddings and the clips of the nodes of every GUI, or switches them when the line leaves the state out. |
| `runtimes` | Lists the [embedded apps](embedded.md) that the app runs inside it with their number, status, size, density and title, and the objects that the last run of each one left behind. |
| `runtime <integer> <text>` | Runs a line on the console of the embedded app with the number, such as `runtime 1 guiTree`, and writes its answer to the log. A number that no embedded app has fails with `No embedded app has the number <number>. The command "runtimes" lists them.`. |
| `network [word]` | Lists the connections of the match with their figures when the line names nothing. The words `none`, `wifi`, `mobile` and `poor` simulate that network and `next` the one after the current one, `window` shows or hides the window `Network`, and `record` starts or stops the recording of the match, as [the network of a match](../tools/developer-tools.md#the-network-of-a-match) describes. |
| `debugView [word]` | Shows a [debug view of 3D](../3d/performance.md#seeing-why-with-a-debug-view) in every view, such as `debugView overdraw`, or the light of the surfaces again with `debugView none`, and lists the names when the line names none. An app without the 3D graphics has no such command. |
| `debugView2d [word]` | Shows a [debug view of 2D](graphics2d.md#graphics2dsetdebugviewname) on the canvases of the screen, `debugView2d overdraw`, or their picture again with `debugView2d none`, and lists the names when the line names none. |
| `gpuCapture [integer]` | Captures the next frames of the GPU, 1 unless the line names more, with the capture tool of the graphics API, as [GPU captures](#gpu-captures) describes, and prints the path of the file once it ends. |
| `lua <text>` | Runs Lua code in the app and prints what it returns, such as `lua player.speed`. Only development runs have it. |

#### debug.addCommand(name, fn, options)

Adds a command to the console and returns its [`Connection`](signal.md#connection). It takes the place of a command with the same name until it leaves, so the command it replaced, such as one of the engine or of a plugin, answers again once its connection disconnects or its owner ends. The argument `name` is one word without spaces or quotes. When the command runs, `fn` receives its arguments converted to their kinds. It returns the text to print as a string or a number, or nothing.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `help` | string | `''` | The text that the command `help` shows next to the command. |
| `args` | list of strings | `{}` | The kinds of the arguments: `'integer'`, `'number'`, `'string'` for one word, `'boolean'` for `true` or `false`, and `'text'` for the rest of the line as it was typed, which comes last. A `?` after a kind, such as `'integer?'`, makes the argument optional, and optional arguments come last. |
| `owner` | table or userdata | the default owner | Removes the command when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. |

The function raises these errors:

- An unknown kind raises `The argument kind "colour" is unknown. It is "integer", "number", "string", "boolean" or "text", with "?" after it for an optional argument.`.
- A name with spaces raises `The command name "two words" is not one word. Name a command with letters, digits and symbols without spaces or quotes.`.
- A `'text'` argument before another raises `The command "<name>" has an argument of the kind "text" before another argument. A text argument takes the rest of the line, so it comes last.`.
- A required argument after an optional one raises `The command "<name>" has a required argument after an optional one. Put the optional arguments last.`.
- An unknown option raises `Unknown option "<key>".`.

A command fails without stopping the app in these cases, and the line answers with the message:

- An error that `fn` raises fails the command with its message.
- A value of another type fails it with `A console command returns a string, a number or nothing.`.
- A command whose owner ended is gone, so its line answers that there is no such command.
- A line that gives an argument of the wrong kind, leaves out a required one or gives too many fails without running, with messages such as `The command "gold" needs an integer as its first argument, not "fifty". Type it as "gold <integer>".` and `The command "gold" takes 1 argument. Type it as "gold <integer>".`.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.gold = 0
        debug.addCommand('gold', function(amount)
            self.gold = self.gold + amount
            return 'Gold ' .. self.gold
        end, {help = 'Adds gold to the player.', args = {'integer'}, owner = self})
    end,
})
```

#### debug.removeCommand(name)

Removes the command that answers to the name and returns whether it existed. The command that it replaced, if any, answers again.

```lua
local debug = require('haylen.debug')

debug.removeCommand('gold')
```

#### debug.runCommand(line)

Runs a line as the console does. It returns whether it worked and what the command printed. A line that names no command returns `false` and `There is no command "silver". Type "help" to list the commands.`. A quote that is not closed returns `false` and `The line has a quote that is not closed.`, besides one in a text argument, which takes the line as it was typed. The app runs its commands this way whether the console is on or off, such as from a cheat menu of its own.

```lua
local debug = require('haylen.debug')

local ok, output = debug.runCommand('gold 50')
print(ok, output)
```

#### debug.commands()

Returns every command in the order of their names, each as `{name, help, usage}`. The `usage` shows how to type the command, such as `gold <integer> [word]`.

```lua
local debug = require('haylen.debug')

for _, command in ipairs(debug.commands()) do
    print(command.usage .. '  ' .. command.help)
end
```

#### debug.consoleEnabled()

Returns whether the console takes lines from outside the app and the inspector and the texture window open, which a development run or `debug.console` in `haylen.json` decides.

```lua
local debug = require('haylen.debug')

print(debug.consoleEnabled())
```

### Inspector

The inspector lists the values of the running app by paths of keys from its roots, and edits them while the app runs:

| Root | Holds |
| --- | --- |
| `watched` | The values that `debug.watch` exposes, held weakly, so a watched value never outlives its owner. |
| `scenes` | The tables of the scenes on the stack, from the bottom, as [`scene.list()`](scene.md#scenelist) returns them. |
| `autoloads` | The tables of the [autoloads](haylen.md#haylenautoloads) by name. |
| `globals` | The global table. |
| `selected` | What the [pick on the screen](#picking-on-the-screen) selected, a sprite, a node of 2D or 3D or a mesh instance of 3D, or `nil`. It holds it weakly. |
| `frame` | The passes of the last frame and its render graph, which nothing edits, as [the frame in the inspector](#the-frame-in-the-inspector) describes. |
| `worlds3d` | Every world with nodes of 3D, with its nodes, components, mesh instances, meshes, materials and lights, as [worlds of 3D in the inspector](#worlds-of-3d-in-the-inspector) describes. |
| `network` | The network of the match: the simulated `conditions`, which the inspector edits, the `connections` of every peer with their figures, and the `replicators` with their `objects`, each with its type, its owner and the values of its fields. |
| `objects` | The native objects that C++ code watches with `DebugPlugin::watch`, each with the properties that its registered type marks `inspect`, as [the guide of types](../core/types.md#inspecting-an-object) describes. |

A table lists its keys, at most 200 of them, in order, integer keys first, and describes itself by how many values it holds, such as `3 values`, after its `name` when it holds a string under that key, such as `play, 6 values` for a scene. An object of a bound type, such as a camera, a sprite or a body, lists the properties that its type declares, which the engine records for every type, those of plugins too. A path joins keys with dots, such as `watched.player.items.2`, where a key that reads as an integer names the item of a sequence. Numbers, booleans and strings are editable, the vectors, the rotations and the colors of native objects are too, as their numbers apart by commas or the color as `#AARRGGBB`, and so are the matrices and the transforms of 3D, as their numbers apart by commas: the 16 numbers of a matrix column by column, such as `set watched.crate.transform "1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 4, 5, 6, 1"` in the console, and the 10 numbers of a transform, its position, its rotation as a quaternion `x, y, z, w` and its scale. An edit goes through the same setter that Lua uses, with its checks, so `set watched.camera.minZoom -1` fails with the error of the camera.

The inspector window shows the roots as rows of a table, with the scenes open. A tap or a click on the name of a row opens the values it holds below it. A boolean shows a check box, a color shows a swatch that opens a picker, a vector shows a field for each of its numbers, and a number or a string shows a field, which sets the value once Enter confirms it or the field lets go of the focus. A line at the top of the window says what the window holds and that an edit changes the value of the app at once, which the app shows where it reads that value. After an edit, the line says what it set, such as `Set "watched.player.speed" to 300.`, or shows the error of a setter that refused it. The open rows read their values again four times per second, so the window follows the app as it runs. Below the table, the editor shows the fields of the value that holds the selected row. The table and the editor share the height of the window, so both show on a screen of any size.

The window opens with F2, which `debug.setInspectorKey` changes, with the key `i` in the terminal of `haylen app run`, which reaches a phone or a TV too, with the console command `inspector` or with `debug.setInspectorVisible(true)`. It moves by its title bar and resizes by its corner, with the mouse or a finger, stays inside the safe area, and scrolls under a finger that drags its rows. It follows the console: it is on in development runs and with `"debug": {"console": true}` in `haylen.json`. The console commands `inspect` and `set` reach the same values as text. Nothing of the inspector runs while its window is closed.

#### Worlds of 3D in the inspector

The root `worlds3d` lists every world that holds nodes of 3D by a number that the world keeps, such as `worlds3d.1`:

| Key of a world | Holds |
| --- | --- |
| `nodes` | The nodes at the top of its tree, each under its name and its index, such as `Boat#12`. A node lists its position, its rotation, its scale and its other properties, its components by the names of their types, such as `mesh3d`, and then its children. A dot in a name shows as `_`, since dots part the keys of a path. |
| `instances` | The mesh instances of its render world, by number. An instance of a node names the node under `node`, where its values are edited. An instance that the app added itself lists its position and the values of the component `mesh3d`. Both list the level of detail that draws and, for a batch, its copies. |
| `lights` | The lights of its render world, by number, with the node of a light or the values of the component `light3d`. |
| `decals`, `occluders` | How many decals and occluders the render world holds. |
| `time`, `timeScale` | The time of the render world in seconds and how fast it runs, which the inspector edits. |

An instance and the component `mesh3d` of a node also list what they draw:

| Key | Holds |
| --- | --- |
| `mesh` | The counts of vertices, indices and triangles, the box, the joints and the morph targets, each attribute with its bytes and its place in the vertex, such as the texture coordinates, each submesh with its triangles and its material, and each level of detail with the size on the screen where it takes over. |
| `materials` | Each material with its options, its textures with their size and format, and the uniforms of its own shader with the group, the range and the unit that the shader gives them. A material belongs to every instance that draws with it, so an edit shows in all of them. |

```lua
local debug = require('haylen.debug')

for _, entry in ipairs(debug.inspect('worlds3d')) do
    print('World ' .. entry.key .. ' holds ' .. entry.value)
end
```

The row that the person selects in the window marks itself in every view of its world, through every surface: a node shows its three axes with its mesh and its light, an instance the box of its mesh, and a light its shape. A path whose node, instance or world is gone raises an error that says so.

#### The frame in the inspector

The root `frame` shows how the last frame reached the GPU:

| Path | Holds |
| --- | --- |
| `frame.passes` | The passes of the device in the order they ran. Each one lists its debug group, such as the view of 3D that it belongs to, its label, whether it draws into the window, another output or images, its views, and how each color and the depth load and store, such as `clear, store`. |
| `frame.renderGraph.passes` | The passes of the [render graph](../graphics/rendering.md#the-render-graph) with the pass of the device that ran each one, or the reason it left the frame. |
| `frame.renderGraph.images` | The images of the graph with their size, their format and the image of the device that each one took. |

The counts next to them tell how many passes and images of the device the graph needed and how many bytes its images take, on their own and shared. The function [`graphics.renderGraph()`](graphics.md#graphicsrendergraph) returns the same graph as a table.

#### debug.watch(name, value)

Exposes a value under the root `watched` of the inspector, replacing the value with the same name. The inspector holds it weakly, so it disappears once nothing else holds it.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.player = {speed = 220, jump = 520}
        debug.watch('player', self.player)
    end,
    exit = function(self)
        debug.unwatch('player')
    end,
})
```

#### debug.unwatch(name)

Removes a value from the root `watched`.

```lua
local debug = require('haylen.debug')

debug.unwatch('player')
```

#### debug.inspect(path)

Returns the values at a path of the inspector, such as `'watched.player'`, or its roots without a path. Each value is a table `{key, type, value, editable, expandable}`:

| Field | Meaning |
| --- | --- |
| `key` | The key of the value at the path. |
| `type` | The Lua type, the name of a bound type, or for a native object the name of its registered type and for its properties `boolean`, `integer`, `number`, `string`, `enum` or the kind of its value, such as `vec2`. |
| `value` | The value as text. |
| `editable` | Whether the inspector edits the value. |
| `expandable` | Whether the value holds values to list. |
| `group` | The group of a property of a native object that its type gives, such as `Motion`, or `nil`. |
| `hint` | The sentence that the type of a native object gives a property, or `nil`. |
| `min`, `max`, `step` | The range of a number property of a native object, or `nil`. |
| `unit` | The unit of a property of a native object, such as `meters`, or `nil`. |
| `options` | The names of the values of an enum property of a native object, in order, or `nil`. |

A missing root raises `The inspector has no root "<name>". The console command "inspect" lists its roots.`. A missing native object raises `The inspector watches no object named "<name>".`. A path through a value that holds nothing raises `The value at "<path>" is of the type "<type>", which holds no "<key>".`. A path that ends at a value with nothing to list raises `The value at "<path>" is of the type "<type>", which holds nothing to list.`.

```lua
local debug = require('haylen.debug')

debug.watch('player', {speed = 220})
for _, entry in ipairs(debug.inspect('watched.player')) do
    print(entry.key, entry.type, entry.value)
end
```

#### debug.setInspectorVisible(visible)

Shows or hides the inspector window. Showing it while the console is off raises `The inspector is off outside development runs. Set "debug.console" to true in "haylen.json" to turn it on.`.

```lua
local debug = require('haylen.debug')

if debug.consoleEnabled() then
    debug.setInspectorVisible(true)
end
```

#### debug.inspectorVisible()

Returns whether the inspector window shows.

```lua
local debug = require('haylen.debug')

print(debug.inspectorVisible())
```

#### debug.setInspectorKey(key)

Picks the [key](input.md#key-names) that shows and hides the inspector, or turns the shortcut off with `nil`. It is `'f2'` by default. An unknown name raises an error that ends with `(unknown value '<name>')`.

```lua
local debug = require('haylen.debug')

debug.setInspectorKey('f6')
```

#### debug.inspectorKey()

Returns the key that shows the inspector, or `nil` when the shortcut is off.

```lua
local debug = require('haylen.debug')

print(debug.inspectorKey()) -- f2
```

#### Picking on the screen

In development, the inspector picks what the app draws. Its check box `Pick on the screen`, or `debug.setPicking(true)`, turns the pick on while the window shows. A tap or a click on the app then selects the sprite, the node or the mesh instance that draws on top under it, instead of reaching the app, and the root `selected` of the inspector shows it, with the values of its properties. A press where nothing draws clears the selection. The windows of the tools stay above, and they take their presses as before.

A selection of 2D shows its outline and the [transform gizmo](../3d/gizmos.md) of the engine on its plane, and a selection of 3D shows the box that bounds it and the gizmo of 3D through the camera of the view that draws it, which moves, turns and scales it along every axis and turns it around the view, with the handles of one mode at a time, and a finger or the mouse drags them, a finger with a wider reach:

| Mode | Handles | What a drag does |
| --- | --- | --- |
| Move | An arrow along each axis of the selection, the square between them and a dot at its position. | An arrow moves it along its axis and the square or the dot across the screen, through the camera, so a camera that zooms by 2 moves it by half that distance in the world. |
| Rotate | A ring around its position. | Turns it by the angle that the pointer turns around its position. |
| Scale | A handle along each axis and a cube at its position. | A handle scales it along its axis, and the cube on both axes at once. |

A bar at the top of the safe area shows the buttons `Move`, `Rotate` and `Scale` and the button of the space, `World` or `Local`, and the keys W, E, R and T do the same while no text field edits. In `World` space the arrows run along the axes of the space that holds the selection, such as its parent, and in `Local` space along the axes of the selection.

The pick works without a pointer too, for a keyboard, a gamepad or a TV remote. The screen of the pick is a play area of the [focus navigation](../ui/ui.md#move-the-focus-with-every-device), so a press on it or the focus that moves to it gives it the directions, accept and menu. While it holds the focus, a ring shows the aim at the middle of the safe area, the arrows, the directional pad and the left stick move it, and accept, the key Enter or Space or the south button of a gamepad, picks what draws under it. Once a selection shows, the key Q or the west button of a gamepad picks the next handle of the gizmo that shows, the directions steer it as a pointer would drag it, at the speed of the option `steerSpeed` of the [gizmo](../3d/gizmos.md), and accept goes back to the aim.

Every drag of a selection of 2D sets `selected.x`, `selected.y`, `selected.rotation`, `selected.scaleX` or `selected.scaleY`, the path of the other edits of the inspector, so the setters of Lua check each value and the line of the window says what the drag set. A node keeps its position, rotation and scale in the space of its parent, and the handles move it there. Every drag of a selection of 3D moves the node, or the matrix of the mesh instance in the world, and the line says where the selection stands. An instance that the app or a plugin drives stands where its [source of picks](../3d/gizmos.md#places-that-a-script-or-a-plugin-keeps) says, and the drag goes to that source. A source that moves nothing leaves the selection its box alone, without handles, and the line says why. The handles stay inside the safe area.

These draws can be picked: sprites that draw with [`sprite:draw()`](graphics2d.md#spritedraw), the nodes of [2D node trees](nodes2d.md) whose components show a sprite, text or a frame, and the draws that name a value with their option [`pick`](graphics2d.md#picks-of-the-inspector), in world and screen canvases that reach the screen, and the mesh instances of [pickable meshes](graphics3d.md) in the views of [`graphics3d.render`](graphics3d.md) that reach the screen, which select the [3D node](nodes3d.md) whose `mesh3d` component shows them, or else the instance. A render world that a plugin draws by itself, without `graphics3d.render`, offers nothing to `selected`, since no script holds it. A view of a stereo camera, of a group camera or of a capture offers nothing. Of the draws under the press, the one of the canvas or the view of the higher order wins, then the one of the later canvas, then the one of the higher layer and then the one that drew last, while of two instances of 3D the nearer one wins, and a draw of 2D wins over an instance of 3D of the same order. Nothing of the pick runs outside development, and while the pick is off, no draw offers itself.

```lua
local debug = require('haylen.debug')

debug.setInspectorVisible(true)
debug.setPicking(true)
```

#### debug.setPicking(enabled)

Turns the [pick on the screen](#picking-on-the-screen) on or off. Turning it on outside development raises `The pick on the screen works only in development runs, such as the runs of "haylen app run".`.

```lua
local debug = require('haylen.debug')

debug.setPicking(true)
```

#### debug.picking()

Returns whether the pick on the screen is on.

```lua
local debug = require('haylen.debug')

print(debug.picking())
```

#### debug.selected()

Returns what the pick on the screen selected, the value of the root `selected`, or `nil`.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local picked = debug.selected()
        if picked and picked.name then
            print('Selected the node ' .. picked.name .. '.')
        end
    end,
})
```

### Textures

The texture window shows what the GPU holds: every texture of the app, of its render targets and of the renderers of the engine, such as the shadow maps of 3D under the name `3D shadow maps`. A list picks one, with the named textures first. A line under it tells the size of the texture, its kind, its format, its mip levels, its layers and its memory, and a picture shows its pixels.

The picture zooms with the wheel, the trackpad or two fingers and moves under a drag. A line under it reads the place and the color of the pixel under the pointer. These controls change what it shows:

| Control | What it does |
| --- | --- |
| Mip level | Picks the mip level, on a texture with more than one. A texture that streams its levels shows only the ones it holds now. |
| Layer | Picks the layer of an array, the slice of a volume or the cube of a cube array. |
| Faces | Pick one of the six faces of a cube, from `+X` to `-Z`. |
| Channels | Show the colors with their alpha, the colors alone or one channel as gray. `Auto` picks by the texture: a render target shows its colors alone, and a depth or a format of one channel shows as gray. |
| Black at, White at | Set the values that show black and white. A smaller range spreads values that lie close together, such as depths, and a larger one shows light above 1. |

The picture draws again in every frame while the window shows, so a render target shows what the last frame left in it. The window opens with the console command `textures`, with `debug.setTexturesVisible(true)` or with `debug.showTexture`, in development runs and in any run with `debug.console`. A hidden window keeps nothing on the GPU.

#### debug.textures()

Returns a list of the textures that live on the GPU, in the order they were made, without the views of other textures and the streams of the system. Each entry is a table:

| Field | Type | Meaning |
| --- | --- | --- |
| `texture` | [Texture](graphics.md#texture) | The texture, with its size, its kind and its other properties. |
| `name` | string or nil | The path of the file of a texture from the package, or the name that a renderer gives its own. A texture that the app makes at run time has none. |
| `memory` | integer | The bytes of GPU memory that it holds. |

The list keeps its textures alive while the app holds it.

```lua
local debug = require('haylen.debug')

for _, entry in ipairs(debug.textures()) do
    local texture = entry.texture
    print(entry.name or 'Unnamed', texture.width, texture.height, texture.kind, entry.memory)
end
```

#### debug.showTexture(texture, options)

Opens the texture window with a [texture](graphics.md#texture). The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mipLevel` | integer | `0` | The mip level, the largest one first. |
| `layer` | integer | `0` | The layer of an array, the slice of a volume, or the face of a cube, six for each cube of a cube array. |
| `channels` | string | by the texture | `'rgba'`, `'rgb'`, `'red'`, `'green'`, `'blue'` or `'alpha'`. |
| `low`, `high` | number | `0`, `1` | The values that show black and white. |

```lua
local debug = require('haylen.debug')
local graphics = require('haylen.graphics')

local target = graphics.newRenderTarget(512, 512, {depthFormat = 'depth32Float', depthTexture = true})
debug.showTexture(target.depthTexture, {low = 0, high = 0.1})
```

#### debug.setTexturesVisible(visible)

Shows or hides the texture window. Showing it while the console is off raises `The texture window is off outside development runs. Set "debug.console" to true in "haylen.json" to turn it on.`.

```lua
local debug = require('haylen.debug')

debug.setTexturesVisible(true)
```

#### debug.texturesVisible()

Returns whether the texture window shows.

```lua
local debug = require('haylen.debug')

print(debug.texturesVisible())
```

### Debugger

An editor attaches to the debugger of an app in development with the Debug Adapter Protocol, as the [debugger guide](../tools/debugger.md) explains, and sets its breakpoints there. The app can also halt itself.

#### debug.breakpoint()

Halts the app at the line that calls it while an editor is attached to its debugger, as a breakpoint of the editor does, and returns once the editor lets the app go on. Without an attached editor, in an app that ships and on a web page, which cannot halt, it does nothing.

```lua
local debugging = require('haylen.debug')

function Enemy:hit(damage)
    self.health = self.health - damage
    if self.health < 0 then
        debugging.breakpoint()
    end
end
```

## Events

The module publishes these events on [`haylen.events`](events.md):

| Event | Payload | When |
| --- | --- | --- |
| `objectCreated` | `{type, count}` | Counted objects of a type were created, `count` of them at once, while [`debug.setObjectEvents`](#debugsetobjecteventsenabled) has the events on. The events queue for the end of the frame, because objects come and go on any thread, even inside the garbage collector. |
| `objectDestroyed` | `{type, count}` | A counted object was destroyed, in the same way. |
| `breadcrumbAdded` | `{message, data, time}` | [`debug.addBreadcrumb`](#debugaddbreadcrumbmessage-data) added a breadcrumb, where `time` counts the seconds since 1970. |

```lua
local events = require('haylen.events')

events.on('breadcrumbAdded', function(crumb)
    print('Breadcrumb: ' .. crumb.message)
end)
```

## Errors

| Message | Raised by |
| --- | --- |
| An error that ends with `(unknown value '<name>')` | `debug.setStatsMode` with an unknown name, and `debug.setToggleKey`, `debug.setDrawKey` and `debug.setInspectorKey` with an unknown key. |
| `a drawing needs a name` | `debug.addDrawer` with an empty name, inside a bad argument error. |
| `A monitor needs a name and a function that samples its value.` | `debug.addMonitor` with an empty name. |
| `An owner must be a table or a userdata, not <type>.` | `debug.addDrawer`, `debug.addMonitor` and `debug.addCommand` with an owner of another type. |
| `Unknown option "<key>".` | Every function that takes options, with an unknown key. |
| `The option "args" of "addCommand" is invalid: table expected, got <type>.` | The `args` of `debug.addCommand` is not a list. |
| `A debug window needs a "title".` | `debug.addWindow` with an empty title. |
| `A debug window needs a "body" function that returns the node tables of its body.` | `debug.addWindow` without a `body`. |
| `The body function of the debug window "<title>" returns a list of node tables of "haylen.ui".` | A window whose body function returns something other than a list. It stops the app with the error screen. |
| `This "haylen.DebugWindow" was already released.` | A method or a property of a window that left the debug tools. |
| `A debug monitor function returns a number.` | A monitor whose function returns something other than a number. It stops the app with the error screen. |
| `A profiler scope was closed without being opened.` | `debug.endScope` without an open scope of `beginScope`. |
| `expected a non-negative integer` | `debug.recentLog` with a negative count, inside a bad argument error. |
| `A trace is already recording. Stop it with "debug.stopTraceAsync" before starting another.` | `debug.startTrace` while a trace records. |
| `A trace records at least 1 frame.`, `A trace holds at least 1 span.` | `debug.startTrace` with `frames` or `capacity` below 1. |
| `No trace is recording. Start one with "debug.startTrace".` | `debug.stopTraceAsync` without a trace. |
| `The console is off outside development runs. Set "debug.console" to true in "haylen.json" to turn it on.` | A line from outside the app while the console is off. |
| `The inspector is off outside development runs. Set "debug.console" to true in "haylen.json" to turn it on.` | `debug.setInspectorVisible(true)` while the console is off. |
| The messages of [`debug.addCommand`](#debugaddcommandname-fn-options) and [`debug.runCommand`](#debugruncommandline) | The console. |
| `The texture window is off outside development runs. Set "debug.console" to true in "haylen.json" to turn it on.` | `debug.setTexturesVisible(true)` or `debug.showTexture` while the console is off. |
| `The texture window shows whole textures, and this one is a view of another texture. Show the texture that it views.` | `debug.showTexture` got a view that [`texture:view`](graphics.md#textureviewoptions) made. |
| `A picture shows a texture of the engine, and this one shows the frames of a stream of the system.` | `debug.showTexture` got the texture of a stream of the system, such as a camera. |
| `The range of a picture of a texture runs from its low to its high value, and <low> is not below <high>.` | The option `low` of `debug.showTexture` is not below its option `high`. |
| `The texture has <n> mip levels, counted from 0, so a picture of the level <level> finds none.` | `debug.showTexture` asked for a level that the texture lacks. |
| `The mip level <level> of the texture has <n> layers, counted from 0, so a picture of the layer <layer> finds none.` | `debug.showTexture` asked for a layer that the level lacks. |
| The messages of [`debug.inspect`](#debuginspectpath) | The inspector. |
