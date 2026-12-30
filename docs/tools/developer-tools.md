# 🧰 Developer tools

This guide explains the tools that help you see inside a running app: the statistics with their window, the profiler and traces, the debug drawings, the inspector that reads and edits values and picks what the app draws, the window of the textures on the GPU, the developer console of the terminal, GPU captures, and the network of a match with its recordings. It also explains how the keys of `haylen app run` reach those tools on any device and which tools stay in a shipped app. The Lua debugger has a guide of its own, the [debugger guide](debugger.md), and the [`haylen.debug` reference](../lua-api/debug.md) lists every function, option and message of these tools.

## The tools at a glance

Each tool answers one kind of question. The table says how to reach it: a key on the keyboard of the app, a key in the terminal of [`haylen app run`](../reference/commands.md#app-run), a command of the developer console or a function of Lua.

| Tool | It answers | Key in the app | Key in the terminal | Console command | Lua |
| --- | --- | --- | --- | --- | --- |
| [Statistics](../lua-api/debug.md#statistics) | How fast is the app, and what does it hold? | F3 | `s` | `stats` | `debug.setStatsMode` |
| [Drawings](../lua-api/debug.md#drawings) | Where are the bodies, the sprites and the shapes I cannot see? | F4 | `p` | `draw` | `debug.setDrawing` |
| [Debug views of 3D](../3d/performance.md#seeing-why-with-a-debug-view) | How many surfaces cover this pixel, and which level, cascade or value does it show? | None | None | `debugView` | `graphics3d.setDebugView` |
| [Inspector](../lua-api/debug.md#inspector) | What value does this field hold right now, and what if it held another? | F2 | `i` | `inspector`, `inspect` and `set` | `debug.setInspectorVisible` |
| [Texture window](../lua-api/debug.md#textures) | What does this texture, this render target or this shadow map hold? | None | None | `textures` | `debug.showTexture` |
| [GUI inspector](../lua-api/ui.md#inspecting-guis) | Why does this node sit, look or take the focus the way it does? | None | None | None | `ui.setInspecting` and `ui.setLayoutBoundsVisible` |
| [Console](../lua-api/debug.md#console) | Can I run this command in the app without a button for it? | None | `d` | All of them | `debug.runCommand` |
| [GPU captures](../lua-api/debug.md#gpu-captures) | Which draw went wrong on this device, and with which state? | None | `g` | `gpuCapture` | `debug.captureGpuAsync` |
| [Network](#the-network-of-a-match) | How is the connection to each player, and does the match hold on a bad one? | None | `n` | `network` | `net.connections`, `net.setConditions` and `peer:startRecording` |
| [Profiler](../lua-api/debug.md#profiler) and [traces](../lua-api/debug.md#traces) | Where does the time of a frame go? | None | None | None | `debug.profile` and `debug.startTrace` |

The keys of the app are defaults, and each one changes or turns off with its own function, such as `debug.setToggleKey`. The keys of the terminal act on every app that the run connected, whatever the device: a phone, a TV or a browser shows its statistics and its inspector without a keyboard of its own.

## Where the tools work

Most tools belong to development. An app is in development when `haylen app run` starts it in the Debug configuration, or when `haylen app serve` hands it to another device, as [development mode](distribution.md#development-mode) explains. Then the terminal reaches it, the console takes lines from outside the app, the inspector opens and the pick on the screen works.

Outside development, the console, the inspector and the texture window are off unless the key `console` of the `debug` section of `haylen.json` is `true`. The statistics, the drawings and the profiler stay available to the code of the app in every build, so an app can show its own performance panel or add a hidden command for testers. Turn off the shortcuts of the keyboard in a build that players get, so a press of F3 never opens the statistics in a store build.

```lua
local debug = require('haylen.debug')
local hotReload = require('haylen.hotReload')

if not hotReload.active() then
    debug.setToggleKey(nil)
    debug.setDrawKey(nil)
end
```

The section `debug` of `haylen.json` also starts an app with tools on, such as the compact statistics or the physics drawing, which suits a stress test or a sample.

```json
{
    "name": "Crowd Test",
    "identifier": "com.example.crowdtest",
    "debug": {"stats": "compact", "statsItems": ["frameRate", "drawCalls", "counters"], "drawings": ["physics2d"]}
}
```

## Statistics

The statistics show how the app runs. They come in two sizes. The compact mode draws a few lines in a corner of the safe area, such as the frame rate, the draw calls and the geometry, which you can keep on while you play. The full mode opens the statistics window, with graphs of the frame times, the scopes of the profiler, the scenes of the stack, the memory of each kind of resource, the memory that plugins count by category through the service `haylen.core.Memory`, the counts of objects and the recent log. Each press of F3, or of `s` in the terminal, moves to the next mode.

Two numbers tell different things. The frames per second come from when the display showed the frames, so they include the wait for the display and the frames it missed. The time of a frame is the work of the engine and the app inside one frame. An app that shows 60 frames per second with a frame time of 4 milliseconds has room to spare, while one that shows 60 with 15 milliseconds is close to its limit. Where the GPU device measures it, the GPU time of a frame tells whether the GPU or the CPU sets the pace.

A monitor adds a number of the app to the window, with a graph of its recent values, such as the enemies alive or the length of a queue. Give it the scene as its `owner`, so it leaves with the scene. The compact mode shows a monitor too once its name is among its items, with `debug.setStatsItem('Enemies', true)` or the list `debug.statsItems` of `haylen.json`, so a plugin brings a line of its own to the corner.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local Level = {}

function Level:enter()
    self.enemies = {}
    self.pending = {}
    debug.addMonitor('Enemies', function() return #self.enemies end, {owner = self})
    debug.addMonitor('Pending paths', function() return #self.pending end, {owner = self})
end

scene.push(Level)
```

A plugin of any language adds its monitors through the service `haylen.debug.Monitors` of the plugin contract, which the [contract reference](../reference/contract.md#haylendebugmonitors) lists. Its monitor is a `haylen.debug.Monitor`, which answers the value of each frame, and it leaves with the owner that it names. In C++ a plugin implements `debug::MonitorProvider` and requires the service.

```cpp
class QueuePlugin final : public core::Plugin, public debug::MonitorProvider {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("queue");
        definition.require(debug::MonitorsClient::kName, monitorsObject, core::PluginDefinition::Need::Optional);
    }

    void start(core::Engine&) override {
        const debug::MonitorsClient monitors(monitorsObject);
        if (monitors.isPresent()) {
            monitors.add("Queued jobs", getClient(), getOwner());
        }
    }

  private:
    double sample() override {
        return static_cast<double>(jobs.size());
    }

    HaylenObject monitorsObject{};
    std::vector<int> jobs;
};
```

The same numbers reach Lua through [`debug.stats`](../lua-api/debug.md#debugstats), so a test or a benchmark reads them, and an app draws its own readout with them.

### The statistics of a plugin

A plugin of any language reads these numbers through the service `haylen.debug.Statistics` of the plugin contract, in every build of the app, such as a service that follows how an app performs on the devices of its players. The function `read` hands each number to a sink with its name, which is its path in the table of `debug.stats`, such as `frame.onePercentLow` or `rendering.drawCalls`, and with its unit: `count`, `seconds`, `bytes`, `framesPerSecond` or `flag`, which is 1 for yes and 0 for no. A number that the app has nothing to tell of is left out. The monitors that the app and its plugins add stay in the window, since only the code that adds one knows what its number counts.

Each read takes a new snapshot, so a plugin reads once in a while, such as every ten seconds, and not in every frame:

```c
static void reportSee(void* user, const void* item) {
    Report* report = (Report*)user;
    const HaylenDebugStatisticsValue* value = (const HaylenDebugStatisticsValue*)item;
    if (reportWants(report, value->name)) {
        reportAdd(report, value->name, value->number, value->unit);
    }
}

static HaylenResult reportSample(Report* report, HaylenError* error) {
    const HaylenDebugStatisticsTable* statistics = (const HaylenDebugStatisticsTable*)report->statistics.table;
    const HaylenSink sink = {reportSee, report};
    return statistics->read(report->statistics.self, sink, error);
}
```

## The profiler and traces

The profiler splits every frame into named scopes, such as `update`, `render`, `ui` inside `render` for the GUIs, and `submit`, and shows how long each took in the statistics window. The app opens scopes of its own inside them with [`debug.profile`](../lua-api/debug.md#debugprofilename-fn-) or with a pair of `debug.beginScope` and `debug.endScope`. Scopes with the same name add up within a frame and count their calls, so a scope inside a loop shows its total.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local function steer(units, dt)
    for _, unit in ipairs(units) do
        unit.x = unit.x + unit.speed * dt
    end
end

scene.push({
    units = {},
    update = function(self, dt)
        debug.profile('steer', steer, self.units, dt)
        debug.beginScope('collisions')
        -- The collision tests of the level run here.
        debug.endScope()
    end,
})
```

A scope tells the average story of a frame. A hitch that comes once every few seconds needs a timeline instead, which a trace records. [`debug.startTrace`](../lua-api/debug.md#debugstarttraceoptions) records every frame and scope, the jobs of the task and I/O pools, the reads and decodes of assets and the GPU time, and [`debug.stopTraceAsync`](../lua-api/debug.md#debugstoptraceasyncpath-options) writes them to a JSON file in the storage of the app. The profilers of browsers and other trace viewers open that file, and its lanes show which thread did what while the hitch happened.

```lua
local async = require('async')
local debug = require('haylen.debug')
local timer = require('haylen.timer')

debug.addCommand('trace', function(frames)
    debug.startTrace({frames = frames})
    async.spawn(function()
        timer.waitAsync(frames / 50):await()
        local trace = debug.stopTraceAsync('traces/hitch.json'):await()
        print('The trace holds ' .. trace.spans .. ' spans in ' .. trace.path .. '.')
    end)
    return 'Recording ' .. frames .. ' frames.'
end, {help = 'Records a trace of the next frames.', parameters = {'integer'}})
```

## Debug drawings

A debug drawing draws over the canvases and the views of 3D of the app what they do not show, in the coordinates of each canvas and in meters in each view, above everything else. The drawings `physics2d` and `physics3d` draw the shapes and joints of the bodies of every physics world of 2D and of 3D, colored by their state, `physics2d` with the contacts too, which shows at once a collider that does not match its sprite or a body that never sleeps. The drawing `bounds2d` outlines every sprite with the path of its texture and every block of text, which finds a sprite drawn off screen or a text box larger than its words. The drawings `navigation2d` and `navigation3d` draw the navigation meshes of 2D and 3D with their links and obstacles and the agents of every crowd with their paths, as the guides of navigation of [2D](../2d/navigation.md#debug-drawing) and [3D](../3d/navigation.md#debug-drawing) describe. The drawing `lights3d` draws the shape of every light of a view of 3D, and `shadows3d` tints the surfaces by the cascade of the sun that shades them and draws the volumes of the other shadow tiles, as the [guide of lighting](../3d/lighting.md#seeing-lights-and-shadows) describes. The drawing `bounds3d` draws the bounds of every mesh, `skeletons3d` the bones of the characters, `cameras3d` what the cameras of the nodes see, `paths3d` the curves of the [paths](../3d/paths.md) and `markers3d` the marked places. The drawing `audio` rings every [positional voice](../audio/spatial.md#seeing-the-voices) where it starts and ends to fade.

An app adds drawings of its own with [`graphics2d.addDebugDrawer`](../lua-api/graphics2d.md#graphics2dadddebugdrawername-fn-options), such as the path an enemy follows, the cells of a grid or the range of a tower. The drawer draws with the functions of `haylen.graphics2d` and runs only while its drawing is on, so it costs nothing otherwise. A drawer of the views of 3D, which [`graphics3d.addDebugDrawer`](../lua-api/graphics3d.md#graphics3dadddebugdrawername-fn-options) adds, draws lines, boxes, spheres and arrows in meters the same way. A plugin of any language adds both through the service `haylen.debug.Drawings`, as the [guide of rendering](../3d/rendering.md#debug-drawings) shows.

```lua
local debug = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local Level = {path = {{100, 100}, {260, 140}, {400, 320}}}

function Level:enter()
    graphics2d.addDebugDrawer('paths', function(kind)
        if kind ~= 'world' then
            return
        end
        local width = 2 * graphics2d.canvasUnitSize()
        for index = 2, #self.path do
            local from, to = self.path[index - 1], self.path[index]
            graphics2d.drawLine(from[1], from[2], to[1], to[2], width, '#FF40C0FF')
        end
    end, {owner = self})
end

scene.push(Level)
```

F4, or `p` in the terminal, turns every drawing on or off together, and the console command `draw` with a name switches one of them, such as `draw paths`. The statistics window also has a switch for each drawing.

A plugin of any language adds its drawers through the service `haylen.debug.Drawings` of the plugin contract, which the [contract reference](../reference/contract.md#haylendebugdrawings) lists. Its drawer receives a `haylen.debug.DebugDraw`, the debug drawing of the canvas or view that is about to close, which knows no dimension and draws lines, polylines, outlines, circles, rings and arcs in the coordinates of its destination. Each renderer implements it for what it draws into, such as `graphics2d::DebugDraw2D` for the canvases of 2D, so a renderer of a plugin shows the drawings of every other plugin. In C++ a plugin implements `debug::DrawerProvider` and requires the service, as the plugin `haylen.physics2d` does for its worlds.

```cpp
class PathsPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("paths");
        definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    }

    void start(core::Engine&) override {
        const debug::DrawingsClient drawings(drawingsObject);
        if (drawings.isPresent()) {
            drawings.add("paths", getClient(), getOwner());
        }
    }

  private:
    void draw(debug::DebugDrawClient target) override {
        if (target.getDestination() != debug::DrawingDestination::World) {
            return;
        }

        const float width = 2.0F * target.getUnitSize();
        target.drawLine({100.0F, 100.0F, 0.0F}, {260.0F, 140.0F, 0.0F}, width, math::Color::fromHex(0xFFFF40C0U));
    }

    HaylenObject drawingsObject{};
};
```

## The inspector

The inspector is a window that lists the values of the running app as a tree and lets you change them while it runs. Its roots are the scenes of the stack, the autoloads, the global table, the values that the app hands it with [`debug.watch`](../lua-api/debug.md#debugwatchname-value), what the pick on the screen selected, the passes of the last frame and the worlds of 3D. An object of the engine, such as a sprite or a camera, lists its properties. A number, a boolean, a string, a vector or a color edits in place, and the edit goes through the same setter as Lua, so a value that the setter refuses is refused with its message.

So the inspector suits tuning. Watch the table of the player, open the inspector and change its jump height while you play, until the jump feels right, then copy the value into the code.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local Play = {}

function Play:enter()
    self.player = {speed = 240, jumpHeight = 96, gravity = 1800}
    debug.watch('player', self.player)
end

function Play:exit()
    debug.unwatch('player')
end

scene.push(Play)
```

The root `worlds3d` opens the scene of 3D the same way. Under a world stand its nodes as a tree, each with its place, its components and its children, and its mesh instances and lights, those of nodes and those that the app added itself. A mesh shows what it costs, its triangles, its attributes and its levels of detail, and a material shows its options, its textures and the uniforms of its shader, so a color or a roughness changes while the scene plays. The row that you select marks itself in the view, so a name in a long tree leads to the object at once. The root `frame` answers another question, which passes the last frame drew and what the render graph shared or left out, without a GPU capture. The [reference](../lua-api/debug.md#worlds-of-3d-in-the-inspector) lists every path of both.

The console reaches the same values as text, which suits a device without a pointer: `inspect watched.player` lists them, and `set watched.player.speed 300` changes one.

A plugin of any language reaches them through the service `haylen.debug.Inspector` of the plugin contract, which the [contract reference](../reference/contract.md#haylendebuginspector) lists: `list` answers the entries of a path as a JSON array of `{key, type, value, editable, expandable}`, with the `group`, `hint`, `min`, `max`, `step`, `unit` and `options` of a property whose type gives them, `set` changes a value from text and `setVisible` shows the window. Where the inspector is off, outside development and without `debug.console`, each call fails with `unsupported`, and a path that leads nowhere or a value that its setter refuses fails with `invalid`.

```cpp
const auto inspector = engine.getClient<debug::InspectorClient>();
const core::Json entries = core::Json::parse(inspector.list("watched.player"));
inspector.set("watched.player.speed", "300");
```

A plugin adds roots of its own through the registry `haylen.debug.InspectorRoots`, such as the runtime of another language that lists the values of its scripts. A root is a `haylen.debug.InspectorRoot` with a name: `summarize` gives the short text next to its name, `list` answers the entries under a path inside it as the same JSON array, `set` changes a value from text, failing with `invalid` for a path that leads nowhere, and `highlight` hears the path that the person selected in the window, so the root can show that value on the screen. The roots of plugins list after the roots of the scripts and before `objects`, a root takes the place of the root of the scripts with its name while it lasts, and it leaves with the owner that it names. In C++ a plugin implements `debug::InspectorRootProvider`, or adds a `debug::Inspector::Root` with `TypeInspector::addRoot`.

```cpp
class TinyValues final : public debug::InspectorRootProvider {
  public:
    std::string_view summarize() override {
        return "1 value";
    }

    std::string_view list(std::string_view path) override {
        listed = R"([{"key": "speed", "type": "number", "value": ")" + std::to_string(speed) + R"(", "editable": true, "expandable": false}])";
        return listed;
    }

    void set(std::string_view path, std::string_view value) override {
        speed = std::stod(std::string(value));
    }

  private:
    double speed = 2.0;
    std::string listed;
};

TinyValues values;
const auto roots = engine.getClient<debug::InspectorRootsClient>();
const HaylenHandle root = roots.add("tiny", values.getClient(), owner);
```

### Picking on the screen

The inspector also picks what the app draws. With its switch `Pick on the screen` on, a tap or a click selects the sprite or the node on top under it instead of reaching the app, and the inspector shows its properties under the root `selected`. The transform gizmo of the engine appears on the selection, with arrows that move it, a ring that turns it and handles that scale it, and a bar at the top of the screen or the keys W, E and R switch between them, while its last button or the key T switches between the axes of the selection and those of its parent. Each drag sets the property through its setter, like any edit of the inspector, so a level is laid out by hand while it runs. An object of 3D that a simulation or a plugin drives takes the drag through its [source of picks](../3d/gizmos.md#places-that-a-script-or-a-plugin-keeps). The pick works only in development, as [picking on the screen](../lua-api/debug.md#picking-on-the-screen) describes with the draws it reaches.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local picked = debug.selected()
        if picked and picked.x then
            self.label = string.format('The selection is at %.0f, %.0f.', picked.x, picked.y)
        end
    end,
})
```

## The texture window

The texture window answers questions about pictures that never reach the screen: whether a render target holds what its canvas drew, why a shadow is missing from the shadow map, or how much a mip level lost. The console command `textures` opens it. Its list holds every texture on the GPU, and the picture under it shows the chosen one from any mip level, layer or face, one channel at a time when you ask for it. The [reference](../lua-api/debug.md#textures) lists its controls.

Depths are the usual surprise. The depth of a 3D view crowds near one end of its range, so its picture looks like one flat color. Narrow the range with `Black at` and `White at` until the shapes come out. The same two fields bring light above 1 back into sight.

An app opens the window on what it works on:

```lua
local debug = require('haylen.debug')
local graphics = require('haylen.graphics')

local minimap = graphics.newRenderTarget(256, 256)
debug.showTexture(minimap.texture, {channels = 'alpha'})
```

In C++, `DebugPlugin::showTexture` does the same with a `graphics::TextureDisplay`. A tool that shows textures its own way draws them with `graphics::Device::displayTexture`, which writes one layer of a texture of any kind and format, a depth too, into a render target, and `graphics::Device::readTextures` lists what lives. A renderer of a plugin makes its own attachments with `graphics::Device::createAttachment`, whose name the window then shows.

```cpp
graphics::Device& device = engine.getGraphics();
const graphics::RenderTarget picture = device.createRenderTarget(256, 256);
device.displayTexture(engine.getFrameComposer(), shadows, {.channels = graphics::TextureDisplay::Channels::Red, .low = 0.9F}, picture);
```

## The windows of the tools

The statistics, the inspector, the textures and the windows that apps and plugins add are windows of the debug tools. Each one is a GUI of [`haylen.ui`](../lua-api/ui.md) in the theme `debug`, dark and translucent in the fonts that the engine embeds, which no theme and no font family of the app changes, so the tools read the same in every app. The windows show above every GUI of the app and inside the safe area. The person moves a window by its title bar, scrolls its body with a finger, the wheel or the trackpad and closes it with its close button, which turns its tool off. The sections of the statistics window open and close by their headers, and the inspector edits the fields of the value of the selected row under its table, each in the editor of its type, as the [`inspector`](../lua-api/ui.md#uiinspectorproperties) component of the UI shows them. The fields of a native object follow what its [type](../core/types.md) tells of each property: the fields without a group come first and the others stand under the title of their group, a number with a range edits within it next to its unit, an enum offers the names of its values, and the label of a field shows its hint as a tooltip.

A script adds a window of its own with [`debug.addWindow`](../lua-api/debug.md#debugaddwindowdescription-options), whose body function returns the nodes of its body and whose `on` hears their events.

```lua
local debug = require('haylen.debug')

local spawned = 0
local panel
panel = debug.addWindow({
    title = 'Spawner',
    width = 400,
    height = 240,
    body = function()
        return {{kind = 'label', text = 'Spawned ' .. spawned}, {kind = 'button', id = 'spawn', text = 'Spawn'}}
    end,
    on = function(event)
        if event.id == 'spawn' and event.name == 'click' then
            spawned = spawned + 1
            panel:refresh()
        end
    end,
})
```

In C++, a class derives `debug::Window` of `haylen/debug/Window.hpp` and joins the tools with `DebugPlugin::addWindow`, with a `core::Lifetime` that removes it. The window gives the nodes of its body as JSON once, changes them on its `ui::Gui` in `update` only when what they show changed, so a frame that shows the same allocates nothing, and hears the events of its nodes in `hear`.

```cpp
class SpawnerWindow final : public debug::Window {
  public:
    [[nodiscard]] std::string_view getTitle() const override {
        return "Spawner";
    }
    [[nodiscard]] bool isShown() const override {
        return shown;
    }
    [[nodiscard]] core::Json buildBody() override {
        return core::Json::array({{{"kind", "label"}, {"id", "count"}, {"text", "Spawned 0"}}, {{"kind", "button"}, {"id", "spawn"}, {"text", "Spawn"}}});
    }
    void update(ui::Gui& gui, double) override {
        if (std::exchange(changed, false)) {
            gui.set("count", {{"text", std::format("Spawned {}", spawned)}});
        }
    }
    void hear(ui::Gui&, const ui::NodeEvent& event) override {
        if (event.getId() == "spawn" && event.getName() == "click") {
            ++spawned;
            changed = true;
        }
    }
    void close() override {
        shown = false;
    }

  private:
    int spawned = 0;
    bool shown = true;
    bool changed = false;
};

const core::Connection spawner = engine.getService<debug::DebugPlugin>().addWindow(std::make_shared<SpawnerWindow>(), getLifetime());
```

A plugin of any language adds a window through the service `haylen.debug.Windows` of the plugin contract, which the [contract reference](../reference/contract.md#haylendebugwindows) lists. Its `add` takes an object of the interface `haylen.debug.Window` and the owner of the window: `getTitle`, `isShown`, `getBody`, which answers the nodes of the body as a JSON array, `getRevision`, whose change makes the window read its body again, `hear`, which takes the id of a node and the name of its event, and `close`.

## The GUI inspector

The GUI inspector answers the questions of an interface: why a node sits where it sits, why it has the color it has, where the focus is and what the nodes reported. It reads what the GUIs hold as they draw, so it shows the real layout, the real style and the real focus of the running app. It covers the GUIs of the screen and those of every [surface](../lua-api/ui.md#surface), such as a panel of a 3D world, whose `name` tells them apart in the console.

- The tree of a GUI, [`gui:inspect`](../lua-api/ui.md#guiinspect), lists every node with its bounds, the part of the screen where it showed, the room its parent gave it, the size it asked for, its margin, its padding and its states.
- The style of a node, [`gui:inspectStyle`](../lua-api/ui.md#guiinspectstyleid), lists every value that a layer gives it: the defaults of its kind, the theme, the variant, the classes and its own style, each with the block of states it came from and whether it shows or a later one covers it, and the transitions that move it now. So a background that stays red under the pointer shows the block that sets it.
- The layout bounds, [`ui.setLayoutBoundsVisible`](../lua-api/ui.md#uisetlayoutboundsvisiblevisible), draw the margin of every node in orange, its padding in green, its border box in blue and a clip that cuts it in red, over the GUIs.
- The focus, [`ui.focusPath`](../lua-api/ui.md#uifocuspath) and [`ui.focusTargets`](../lua-api/ui.md#uifocustargets), tells which nodes lead to the focused one and which controls the arrows, the gamepad and the remote can reach.
- The event log, [`ui.eventLog`](../lua-api/ui.md#uieventlog), keeps the newest events that the nodes reported, with their frame and their fields.
- The counters, [`ui.counters`](../lua-api/ui.md#uicounters), tell how many nodes measured, arranged, resolved their style and painted again in the last frame, so a UI that does more work than it should shows in numbers.

The [developer console](#the-developer-console) reaches the same tools from the terminal of `haylen app run` on every platform, without a line of code in the app: `guiTree` lists the nodes of every mounted GUI with their place, their states, how many times they painted and what their kind adds, such as the view, the mode, the state, the frame, the clip and the bands of a native view, `guiStyle <id>` lists the style of a node with the layer that gave each value, `guiFocus` shows the path of the focus and the targets that the search of the focus saw, `guiEvents true` turns the event log on and `guiEvents` prints it, `guiCounters` prints the counters of the layout, the style and the paint of the last frame, and `layoutBounds` switches the layout bounds.

The inspector records nothing until [`ui.setInspecting`](../lua-api/ui.md#uisetinspectinginspecting) or the layout bounds turn it on, so a UI that nobody inspects pays nothing for it. In C++, `ui::Context::getInspector` returns the one `ui::GuiInspector` of the UI, `Ui::collectViews` lists the context of the screen and of every surface that drew, and `Ui::getLastStats` returns the counters. A kind adds its own details to the nodes that the inspector lists by overriding `ui::Component::describeInspection`, as a native view adds its view with its mode, its frame, its clip and the bands that the GUI covers over it.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    enter = function(self)
        ui.setInspecting(true)
        ui.setLayoutBoundsVisible(true)
        self.menu = ui.mount(ui.column{padding = 24, ui.button{id = 'play', text = 'Play'}}, {owner = self})
    end,

    update = function(self, dt)
        for _, value in ipairs(self.menu:inspectStyle('play').values) do
            if value.key == 'background' and value.applied then
                print('The background of the button comes from the ' .. value.layer .. ' layer.')
            end
        end

        print(ui.counters().paint.records .. ' nodes painted again.')
    end,
})
```

## The developer console

The developer console runs commands in the app as lines of text, such as `timeScale 0.25` for slow motion, `pause`, `restart` or `lua player.speed`. Its prompt lives in the terminal of `haylen app run`, which the key `d` opens, so the console works the same for an app on a phone, a TV or a web page. A line runs in every connected app, and each answer prints above the prompt, apart from the log. The section [the developer console](distribution.md#the-developer-console) lists the keys of the prompt, such as Tab, which completes the names of commands.

The engine brings commands for its own tools and the game pause, which the [console reference](../lua-api/debug.md#console) lists. An app adds its own with [`debug.addCommand`](../lua-api/debug.md#debugaddcommandname-fn-options). Each command declares the kinds of its arguments, and the console converts the words of the line before the command runs, so the command receives an integer and never has to parse text. A command that belongs to a scene takes the scene as its `owner`.

```lua
local debug = require('haylen.debug')
local scene = require('haylen.scene')

local Shop = {coins = 0}

function Shop:enter()
    debug.addCommand('coins', function(amount)
        self.coins = self.coins + amount
        return 'The player has ' .. self.coins .. ' coins.'
    end, {help = 'Gives the player coins.', parameters = {'integer'}, owner = self})

    debug.addCommand('unlock', function(item, everything)
        return everything and 'Every item is unlocked.' or ('The item ' .. item .. ' is unlocked.')
    end, {help = 'Unlocks an item of the shop.', parameters = {'string', 'boolean?'}, owner = self})
end

scene.push(Shop)
```

A command takes the place of the command with its name while it lasts, so a plugin that brings its own `restart` or a scene that brings its own `coins` replaces the one before it, which answers again once the new one leaves with its owner. A plugin of any language adds its commands through the service `haylen.debug.ConsoleCommands` of the plugin contract and runs lines through `haylen.debug.Console`, which the [contract reference](../reference/contract.md#haylendebugconsolecommands) lists. Each kind of argument is a name, `integer`, `number`, `string`, `boolean` or `text`, with a question mark after it for an argument that the line may leave out, and the command receives its arguments as the text of a JSON array. In C++ a plugin implements `debug::ConsoleCommandProvider`.

```cpp
class WavesPlugin final : public core::Plugin, public debug::ConsoleCommandProvider {
  public:
    void define(core::PluginDefinition& definition) override {
        definition.setId("waves");
        definition.require(debug::ConsoleCommandsClient::kName, commandsObject, core::PluginDefinition::Need::Optional);
    }

    void start(core::Engine&) override {
        const debug::ConsoleCommandsClient commands(commandsObject);
        if (commands.isPresent()) {
            const std::array parameters{core::ContractValues::toC("integer")};
            commands.add("wave", "Starts the wave of the number.", parameters, getClient(), getOwner());
        }
    }

  private:
    std::string_view run(std::string_view arguments) override {
        const int wave = core::Json::parse(arguments).at(0).get<int>();
        output = "The wave " + std::to_string(wave) + " started.";
        return output;
    }

    HaylenObject commandsObject{};
    std::string output;
};
```

The app runs the same commands itself with [`debug.runCommand`](../lua-api/debug.md#debugruncommandline), whether the console takes lines from outside or not. So a cheat menu of the app for testers shares its commands with the console.

```lua
local debug = require('haylen.debug')
local ui = require('haylen.ui')

ui.mount(ui.row{gap = 8,
    ui.button{text = 'Add 100 coins', onClick = function()
        local ok, output = debug.runCommand('coins 100')
        print(ok and output or ('The command failed: ' .. output))
    end},
    ui.button{text = 'Slow motion', onClick = function()
        debug.runCommand('timeScale 0.25')
    end},
})
```

An app that runs [other apps inside it](../platform/embedded-apps.md) reaches their consoles too: the command `runtimes` lists them, and `runtime 1 stats` runs the line `stats` in the embedded app with the number 1.

## GPU captures

A GPU capture records every command that the GPU device of the app ran during a few frames into a file of the capture tool of its graphics API. The debugger of that tool opens the file on a computer and replays each draw with its pipeline, its bindings and its textures, step by step. So a frame that draws wrong on one phone, such as a texture that turns black or a blend that looks wrong, is captured there and studied at a desk.

The tool depends on the graphics API: the frame capture of Metal on Apple platforms, which Xcode opens, PIX or RenderDoc on Direct3D 12, and RenderDoc on Direct3D 11, Vulkan and OpenGL. The engine never brings the tool itself. The Debug runs of `haylen app run` turn on the frame capture of Metal for the apps of Apple platforms, while RenderDoc and PIX must launch the app, so that they hook the graphics API before it starts. A browser gives a page no capture tool. The [frame captures](../graphics/rhi.md#frame-captures) section of the RHI guide tells how to load each tool.

There are four ways to ask for a capture:

- The key `g` in the terminal of `haylen app run`, which captures the next frame of every connected app.
- The command [`haylen app capture`](../reference/commands.md#app-capture) from another terminal, which also takes `--frames`.
- The console command `gpuCapture`, with the number of frames.
- The function [`debug.captureGpuAsync`](../lua-api/debug.md#debugcapturegpuasyncoptions) in the code of the app, such as when a test sees a wrong frame.

The debugger shows the passes of the frame in debug groups by their parts, such as the screen, each canvas of 2D and each view of 3D with its steps and its effects, as the [3D rendering guide](../3d/rendering.md#the-frame-in-a-gpu-capture) lists. The capture goes into the folder `gpu-captures` of the storage of the app, and the terminal prints its path. On a desktop the file is right there. From a simulator or a device, copy it out of the storage of the app with the tools of each platform, such as `xcrun simctl get_app_container` for a simulator and `adb shell run-as` for a debuggable Android app.

```lua
local async = require('async')
local debug = require('haylen.debug')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if not input.keyPressed('f9') then
            return
        end
        if debug.gpuCaptureTool() == 'none' then
            print('This graphics API has no capture tool.')
            return
        end
        async.spawn(function()
            local capture, message = debug.captureGpuAsync({frames = 3}):await()
            print(capture and ('The capture is in ' .. capture.path .. '.') or message)
        end)
    end,
})
```

A capture that cannot start answers with a code and a sentence that says what is missing, such as RenderDoc that did not launch the app, so the first try tells what to change.

## The network of a match

A match that plays well on the desk of its developer may break on the phone of a player on a train. These tools show the connection to each player, make the network of the app worse on purpose and record a match. They work with the peers of every transport, since the engine follows each [`Peer`](../lua-api/net.md#peer) that a script opens, one of a lobby or of a plugin too. While nothing is simulated or recorded, a followed peer hands on its messages without a copy.

### The connections

The console command `network window` shows the window `Network`, whose table has one row for each player that a peer of the app reaches: the round trip, the jitter, which tells how much the round trip varies, the loss, the bytes sent and received in each second, and whether the path is direct or relayed by a server. The command `network` alone prints the same as text, which suits a device without a pointer. The app reads the figures with [`net.connections`](../lua-api/net.md#netconnections), such as for a small sign that warns the player.

```lua
local net = require('haylen.net')

local worst = 0
for _, connection in ipairs(net.connections()) do
    worst = math.max(worst, connection.roundTrip)
end
if worst > 0.25 then
    print('The connection is slow.')
end
```

### Simulating a bad network

The app simulates a network with latency, jitter, loss and a limit of its bandwidth on top of the real one. Each press of the key `n` in the terminal of `haylen app run` moves every connected app to the next profile, Wi-Fi, mobile, poor and none, and the console, the window and the inspector pick one too. The inspector also edits each value alone, under `network.conditions`, such as `set network.conditions.latency 0.2` in the console.

| Profile | What it is like |
| --- | --- |
| `none` | The network of the device, with nothing added. |
| `wifi` | A home network, with a little jitter and few losses. |
| `mobile` | A phone network with a good signal. |
| `poor` | A phone network with a bad signal, which a match should survive. |

Each app simulates its own side, for what it sends and what it receives. So two devices that both simulate a network add up, and one of them alone is enough for a test. A lost message of the channel `unreliable` never arrives, and neither does one to a player that left before the app heard so. A lost message of a reliable channel arrives one round trip later for each loss, as the transport would send it again. A message never overtakes the join of its player, and the messages of `reliableOrdered` keep their order when the network changes in the middle of a match.

A test of a match picks its network with [`net.setConditions`](../lua-api/net.md#netsetconditionsconditions), and a test that needs the same run each time plays on a [local network](../network/architecture.md#the-local-network), whose clock and seed the test holds.

```lua
local net = require('haylen.net')

net.setConditions({latency = 0.1, jitter = 0.05, loss = 0.03, bandwidth = 32000})
```

### The objects of a match

The root `network` of the inspector lists what the app shares with the other players. Under `replicators` stand the [state replicators](../lua-api/net.md#statereplicator) of the app with their objects, each with its type, the player that owns it and the values of its fields as this app shows them. Open the same object on two devices to see where they differ. The fields only show, since the player that writes an object decides its values.

```text
inspect network.replicators.1.objects.7.fields
```

### Recording a match

A recording keeps what one peer heard and sent, with the time of each event, so a match that went wrong plays again as often as you need. The console command `network record` records every peer of the app and, run once more, writes each one as a file of the folder `match-recordings` of the storage of the app, whose name the log prints. A peer that leaves the match while it records writes its file too. A script records one peer with [`peer:startRecording`](../lua-api/net.md#peerstartrecordingoptions), such as a dedicated server that keeps its last matches. The command and the script each keep a recording of their own, so neither ends the one of the other.

A replay is a peer without a network. The code of the match runs on it as on any peer, and the clock moves only when the app says so. A match with rollback also reads the input of the player who recorded it from `replay:receiveSent`.

```lua
local net = require('haylen.net')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local Replay = {}

function Replay:enter()
    self.replay = net.newReplay(storage.readText('final.match'))
    self.peer = self.replay:addPeer()
end

function Replay:update(dt)
    self.replay:advance(dt * 0.5)
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'received' then
            print(string.format('%.2f s, player %d sent %d bytes.', self.replay.time, event.player, #event.data))
        end
    end
end

scene.push(Replay)
```

A recording holds the messages of the match as they are, with what the players wrote to each other, so treat its file like any other data of the players.

### The tools in C++

The class `net::PeerWatch` of the network plugin holds all of it: `watch` returns a followed peer, `setConditions` changes the simulated network, `readConnections` fills a list with the connections, and `startRecording` and `stopRecording` record. The plugin follows the peers that the transports and the lobbies of its registries open. C++ code that adds a peer to a session of its own hands it to the watch, and names a replicator with `watchReplicator` to see its objects in the inspector.

<!-- example
#include "haylen/net/WebSocketServer.hpp"
#include "haylen/net/StateReplicator.hpp"
void example(haylen::core::Engine& engine, const std::shared_ptr<haylen::net::WebSocketServer>& session, const std::shared_ptr<haylen::net::StateReplicator>& replicator)
-->
```cpp
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/PeerWatch.hpp"

auto& network = engine.getService<haylen::net::NetPlugin>();
haylen::net::PeerWatch& watch = network.getPeerWatch();
const haylen::net::Peer peer = watch.watch(session->addPeer());
watch.setConditions(haylen::net::NetworkConditions::get(haylen::net::NetworkConditions::Profile::Mobile));
network.watchReplicator(replicator);
```

## The keys of a run

A run of `haylen app run` prints a summary of the app and the keys that act on it, and then the log of the app. The keys of the developer tools are `d` for the console, `s` for the statistics, `i` for the inspector, `p` for the drawings, `g` for a GPU capture and `n` for the next simulated network, next to the keys that reload, restart, clear the screen and quit. A key acts at once without Enter, and the terminal prints the answer of each app, such as the new mode of its statistics. The list of [while the app runs](distribution.md#while-the-app-runs) describes every key.

Those keys need the development server of the run, so a Release run offers only the keys that clear, list and quit. A run without an interactive terminal, such as one in continuous integration, reads no key and still streams the log.

### Native changes on the web

Hot reload brings every saved Lua file and asset into the running app. A native part of the app, such as the web module of a plugin, its engine part or the C++ of the app, needs a new build instead. So a Debug run watches those files too. Once one changes, the run builds the app again while the app goes on, and then stops it and starts the new build on the same ports. A build that fails shows its error in the terminal, the app goes on as it runs, and the next save of a native file builds it again. Only the first build of the command ends it when it fails. The first change takes about as long as the first build, since the new build goes into a folder of its own, and the later ones build only what changed. On the web, the run serves the new site, and every page of the run that is still open loads again by itself, with the same address, so its launch arguments and its options stay. The page plays the new build in development again, connected to the development server of the new build, and the terminal says `An open page loads the new build of the site.`

The page learns of the new build through a stream of server-sent events at `/haylen/development/build` on the port of the site. The loader opens it with the build that the page loaded, which the `config.json` of the run names. While the run serves that build, the stream stays open and quiet. When the stream ends, because the run stopped for its new build, the browser connects again until the server of the new build answers, and that server tells a page of an earlier build to load again.

```sh
haylen app run ~/apps/my-game --target web --open
```

```sh
haylen app run ~/apps/my-game --target android --device emulator-5554
haylen app capture ~/apps/my-game --frames 2
```
