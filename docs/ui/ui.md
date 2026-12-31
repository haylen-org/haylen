# 🪟 UI

This guide teaches you how to build the interface of an app, step by step. You mount a GUI, lay it out and place it on the screen. Then you react to the player, give the GUI a look, move the focus with every device, share the screen with the game and scroll long content, following the design guidelines of Haylen. It is for anyone who builds menus, HUDs, settings screens, dialogs or touch controls. The reference page [`haylen.ui`](../lua-api/ui.md) lists every property, function, event and error.

The examples often come from the Haylen Island sample. Its theme is `samples/games/tiny-island/content/ui/theme.json`, its screens are in `samples/games/tiny-island/source/scenes/`, its HUD is `samples/games/tiny-island/source/ui/hud.lua`, and its shared building blocks are in `samples/games/tiny-island/source/ui/widgets.lua`.

## Your first GUI

This whole app counts presses. Make an app with `haylen app new my-app`, put this in its `source/main.lua` in the place of what is there and start it with `haylen app run my-app`:

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Counter = {count = 0}

function Counter:enter()
    self.gui = ui.mount(ui.column{
        justify = 'center',
        gap = 24,
        ui.label{id = 'count', text = 'Nobody pressed yet.', font = 'title', align = 'center'},
        ui.button{id = 'add', text = 'Press me', variant = 'primary', align = 'center', onClick = function()
            self.count = self.count + 1
            self.gui:set('count', {text = 'Presses: ' .. self.count})
        end},
    }, {owner = self})
    self.gui:command('add', 'focus')
end

scene.push(Counter)
```

A click, a tap, Enter and the bottom button of a gamepad all press the button. The last line of `enter` gives it the focus, so a player without a mouse can start at once.

A few words come back on this page:

- A **GUI** is one tree of components that shows together, such as this screen.
- A **node** is one component of the tree, and its **kind** says what it is, such as a `label` or a `button`.
- A **property** is one setting of a node, such as `text`, and a **handler** is a property that starts with `on` and holds the function that answers an event, such as `onClick`.
- The **focus** marks the one control that the keyboard, a gamepad or a remote acts on.
- The **theme** holds the colors, sizes and fonts that every node draws with.
- A **HUD** is the GUI over a running game, such as the health and the score.

For a first app, read this page up to [React to the player](#react-to-the-player), then [Navigation](navigation.md), which moves between screens. Come back for [the look](#give-it-a-look), [long content](#scroll-long-content) and [text entry](#text-entry) when a screen needs them. A game reads [Share the screen with the game](#share-the-screen-with-the-game) next.

## Mount a GUI

A GUI is a tree of nodes. A node is a plain Lua table with a `kind`, such as `'button'`, an optional `id`, its children and the properties of its kind. Every kind is also a function of the module, so `ui.button{text = 'Play'}` builds a button node. When the kind comes from a variable, `ui.node('button', {text = 'Play'})` does the same. Children go in the array part of the node or in a `children` list, but never in both.

The function [`ui.mount(tree, options)`](../lua-api/ui.md#uimounttree-options) turns the tree into components and returns a [`Gui`](../lua-api/ui.md#gui). From then on, the engine draws it over the app every frame. This module holds the scene of a pause screen, which a level shows with `scene.push(require('scenes.pause'))`:

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Pause = {}

function Pause:enter()
    self.gui = ui.mount(ui.column{
        justify = 'center',
        padding = 64,
        ui.panel{
            width = 640,
            align = 'center',
            ui.label{text = 'Paused', font = 'title', textAlign = 'center', align = 'center'},
            ui.button{id = 'resume', text = 'Resume', variant = 'primary', align = 'stretch', onClick = function()
                scene.pop()
            end},
        },
    }, {owner = self})
    self.gui:command('resume', 'focus')
end

return Pause
```

### A GUI lives with its owner

The option `owner = self` makes the scene own the GUI. You never close such a GUI yourself:

- The GUI closes when the scene unloads.
- It draws only while its scene shows. When another scene is pushed over it, the GUI hides and keeps its state, such as the text in its fields, until its scene shows again.
- During a scene transition, it draws into the image of its own scene. So it never flashes over the other scene.

A GUI without a scene as owner stays on screen above every scene until you call `gui:close()`, even when the scenes change. That suits the HUD of an [autoload](../core/lifecycle.md), which lives as long as the app. During an effect that shows both scenes, such as a slide, it stays in place on the screen above the effect and takes no input until the effect ends. An effect that covers the screen, such as a fade, covers it too.

### An app frame with screens

An app with bars around its screens, such as a tab bar on a phone and a sidebar on a wide window, mounts the bars once as a frame. The frame is a GUI with an empty node where the screens go. A navigation stack, tabs or a split shows the screens of the app in the area of that node, so going to another screen changes only the middle: the bars are never built again, and their state, their focus and their scroll stay as they are. The [navigation guide](navigation.md) explains screens, stacks, tabs, splits, presentations and the system back.

```lua
local haylen = require('haylen')
local ui = require('haylen.ui')

local frame = ui.mount(ui.column{gap = 0,
    ui.column{id = 'middle', grow = 1},
    ui.panel{padding = 0, ui.row{height = 96, ui.button{text = 'Back', grow = 1, onClick = ui.goBack}}},
}, {sharedFocus = true})

local Messages = haylen.class('Messages', ui.Screen)

function Messages:build()
    return ui.column{
        ui.label{text = 'Messages', font = 'title'},
        ui.button{text = 'Open a chat', onClick = function()
            self.stack:push(Messages())
        end},
    }
end

ui.newNavigationStack{gui = frame, id = 'middle', root = Messages()}
```

### Every property is checked

The engine checks every property when it builds the tree. A misspelled key or a wrong value raises an error that names the kind and the key, and nothing is mounted. For example, `width = 'big'` on a label raises `The property "width" of a "label" must be a non-negative number or "auto".`. A GUI also has limits on its depth and its node count, which the [screen format](../lua-api/ui.md#screen-format) lists.

```lua
local ui = require('haylen.ui')

local ok, problem = pcall(ui.mount, ui.label{text = 'Coins', width = 'big'})
print(ok, problem)
```

### Screens in JSON

A tree is plain data, so a screen can also live in a JSON file of the package. JSON cannot hold functions, so you attach the handlers with `set` after you mount the screen.

```json
{
    "kind": "column",
    "align": "center",
    "children": [
        {"kind": "label", "text": {"key": "menu.title"}, "font": "title"},
        {"kind": "button", "id": "play", "text": {"key": "menu.play"}, "variant": "primary"}
    ]
}
```

```lua
local assets = require('haylen.assets')
local ui = require('haylen.ui')

local menu = ui.mount(assets.json('ui/main-menu.json'))
menu:set('play', {onClick = function()
    print('Play.')
end})
```

An empty Lua table becomes an empty JSON object. List properties such as `items` accept it as an empty list, as the [screen format](../lua-api/ui.md#screen-format) explains.

## Lay out the nodes

Layout decides where each node sits and how big it is. Containers place their children, and a few common properties fine-tune every node.

### Containers

| Container | What it does |
| --- | --- |
| `column` | Places its children from top to bottom. |
| `row` | Places its children from left to right, or from right to left in a [right-to-left](#complex-scripts-and-right-to-left-interfaces) interface. With `wrap = true`, it breaks them into lines. |
| `grid` | Places its children in cells of equal width, row after row. |
| `stack` | Draws its children on top of each other, the later ones above. |
| `scroll` | Shows one child in an area that scrolls, as [scroll areas](#scroll-areas) shows. |
| `card`, `panel` | Columns on a themed surface. They keep the pointer from reaching the app behind them. |
| `splitter` | Places its children side by side, or one under the other, with a handle between each two that the player drags, as [split panes](#split-panes) shows. |

### Space, size and growth

A few properties shape almost every layout:

- The property `gap` is the space between the children of a container. It defaults to the theme metric `itemSpacing`.
- The property `padding` is the space inside a container, between its edges and its children. Give one number for every side, `{vertical, horizontal}`, `{top, right, bottom, left}`, or a table of sides such as `{top = 8, start = 24}`, as [logical sides](#logical-sides) explains.
- The property `margin` is the space around a node, on top of the `gap` of its parent. It takes the same forms as `padding`.
- The properties `width` and `height` fix a size, and `minWidth`, `maxWidth`, `minHeight` and `maxHeight` bound it. The value `'auto'` lets the content decide.
- The property `aspectRatio` keeps the width divided by the height, such as `16 / 9` for a video frame.
- The property `grow` gives a child a share of the free space of its column or row.

A growing child starts from nothing, not from the size of its content. So two children with `grow = 1` split the free space in half, and long text never pushes a row past its bounds. A child that reaches its maximum size leaves the rest of the space to the others. A row measures its growing children at the width they get. So text that wraps there reports every line, and the node below starts after it. A `spacer` takes room and draws nothing, so `ui.spacer{grow = 1}` pushes the nodes after it to the far end.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    padding = {24, 32},
    gap = 12,
    ui.row{
        gap = 16,
        ui.label{text = 'Inventory', font = 'heading'},
        ui.spacer{grow = 1},
        ui.button{text = 'Sort'},
    },
    ui.row{
        gap = 16,
        ui.card{grow = 1, ui.label{text = 'Tools'}},
        ui.card{grow = 2, ui.label{text = 'Materials, which take twice the room'}},
    },
    ui.image{image = 'ui/preview.png', aspectRatio = 16 / 9, maxWidth = 640},
})
```

### Alignment

Two properties place children. The property `justify` of a column or a row places the children along its main axis, in the space that growing children leave: `start`, `center`, `end`, `spaceBetween`, `spaceAround` or `spaceEvenly`. The property `align` of a child places it across the other axis: `start`, `center`, `end` or `stretch`. In a grid, `align` places the child inside its cell. In a stack or at the root, it works in both directions.

The property `alignItems` of a container sets the `align` of every child that sets none. Without either, each kind has a default: rows center their children, small kinds such as labels and buttons start, and big kinds such as lists stretch. The [common properties](../lua-api/ui.md#common-properties) list the default of every kind.

In a row, the value `baseline` lines up the first line of text of each child, as a form does with a label next to its field. Every kind that shows text, such as a label, a button, a text field, a check box or a badge, knows where its first line of text sits. A container passes up the baseline of its first child, so a column of text lines up by its first line. A child without text, such as an image, puts its bottom edge on the line. Outside a row, `baseline` works as `start`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    alignItems = 'baseline',
    gap = 16,
    ui.label{text = 'Name'},
    ui.textField{id = 'name', placeholder = 'Your name', width = 480},
    ui.button{text = 'Save', variant = 'primary'},
})
```

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    justify = 'center',
    alignItems = 'center',
    gap = 24,
    ui.label{text = 'Haylen Island', font = 'title'},
    ui.button{text = 'Play', variant = 'primary', width = 480},
    ui.button{text = 'Options', width = 480},
    ui.button{text = 'Credits', variant = 'link', align = 'end'},
})
```

### Lines that wrap and grids that fit

A row with `wrap = true` breaks its children into lines, like a row of tags or of shop items. A child that grows takes a line at its minimum width, and it moves to the next line when it would leave a child that grows on its line too narrow to show its content whole. So a row of cards whose titles grow with the [text size of the system](#accessibility-settings) stacks its cards on more lines instead of cutting their titles, as apps do at the largest text sizes. A child whose content is wider than the whole row stays where its minimum width fits, since no line shows it whole. The property `maxItemsPerLine` caps the children of each line, such as three cards in a line on every screen that fits them, and `alignLines` places the lines in the room left across them, at the start, the center or the end, spread between them or shared among them. A column with `wrap = true` breaks its children into lines beside each other at its height, like the columns of a newspaper. A grid with `minColumnWidth` fits as many columns as its width allows. Both follow the size of the screen, which matters on phones that turn and in the [physical scale mode](#scale-and-screen-density).

```lua
local ui = require('haylen.ui')

local items = {}
for index = 1, 12 do
    items[index] = ui.card{ui.label{text = 'Item ' .. index}}
end

ui.mount(ui.column{
    ui.row{wrap = true, gap = 8, lineGap = 8,
        ui.chip{text = 'Tools'}, ui.chip{text = 'Food'}, ui.chip{text = 'Boats'}, ui.chip{text = 'Maps'},
    },
    ui.grid{minColumnWidth = 280, columns = 6, gap = 16, children = items},
})
```

### Text that fits

Text measures in whole design units, and it draws with its lines on whole pixels of the screen, wherever its node sits and whatever the scale of the UI, so its strokes stay crisp. So a label, a button or a choice placed at its measured size always shows its whole text, whatever the scaling of the screen. It ends with an ellipsis only when its space is really too small. Text that wraps measures no narrower than its widest word, so a node too narrow for a word reports the width that the word needs, and a row that wraps moves its cards to more lines instead of breaking the word. A word breaks between its characters only where its node still gets less room, such as a word wider than its whole column or row, and the node is as tall as the lines that the word then takes. A label with `minScale` draws smaller instead, which suits a translation that runs long. A button whose label is too wide wraps it and grows taller.

Cards and panels add padding from two places. Their own `padding` applies when it is set, and otherwise the theme metric `panelPadding` applies. The `padding` of their [theme surface](#surfaces) always adds on top, so the content clears thick frame borders.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{width = 320, gap = 12,
    ui.label{text = 'A long name of a quest that wraps onto the lines it needs'},
    ui.label{text = 'A long name of a quest kept on one line', wrap = false},
    ui.card{padding = 16, ui.label{text = 'A card with its own padding'}},
})
```

### A HUD layout

The Haylen Island HUD shows the usual shape of a game HUD. A padded root column holds a top row. The row has the survivor panel with its meters on the left, a growing spacer, and the day panel and the pause button on the right. A second growing spacer pushes the touch controls to the bottom. The notices of the run are [messages](navigation.md#messages) at the top, which float over the HUD without taking room in it.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    padding = 32,
    ui.row{
        align = 'stretch',
        gap = 24,
        ui.panel{width = 620, align = 'start', gap = 10,
            ui.label{text = 'Survivor', font = 'heading'},
            ui.progress{id = 'health', value = 0.8, tone = 'success', text = 'Health'},
            ui.progress{id = 'food', value = 0.6, tone = 'warning', text = 'Food'},
        },
        ui.spacer{grow = 1},
        ui.panel{width = 420, align = 'start', gap = 8,
            ui.label{id = 'day', text = 'Day 1', font = 'heading'},
            ui.label{id = 'phase', text = 'Morning'},
        },
        ui.button{id = 'pause', icon = 'ui/pause.png', variant = 'icon', accessibilityLabel = 'Pause', align = 'start'},
    },
    ui.spacer{grow = 1},
    ui.row{id = 'touch', align = 'stretch',
        ui.touchStick{action = 'move', mode = 'floating', touchOnly = true, width = 760, height = 420, align = 'end'},
        ui.spacer{grow = 1},
        ui.touchButton{action = 'attack', image = 'ui/attack.png', accessibilityLabel = 'Attack', size = 190, touchOnly = true, align = 'end'},
    },
})
```

### Logical sides

The property `padding`, the property `margin` and the property `inset` of an absolute node take their sides in several forms:

- One number for every side, such as `padding = 16`.
- Two numbers, `{vertical, horizontal}`, or four numbers, `{top, right, bottom, left}`.
- A table that names the sides it sets: `top`, `bottom`, `left`, `right`, `start`, `end`, `horizontal` and `vertical`. A side of its own wins over the axis that holds it, so `{horizontal = 24, start = 40}` gives 40 at the start and 24 at the end.

The sides `start` and `end` are logical. In a left-to-right interface, `start` is the left side and `end` the right side. In a [right-to-left](#complex-scripts-and-right-to-left-interfaces) interface they swap, so a list row keeps its indent on the side where reading starts. The sides `left` and `right` never move. One table takes either `left` and `right` or `start` and `end`, never both.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    padding = {top = 24, bottom = 24, start = 48, ['end'] = 24},
    gap = 12,
    ui.label{text = 'Settings', font = 'heading', margin = {start = 8}},
    ui.toggle{text = 'Music', margin = {vertical = 4}},
})
```

### Absolute position and stacking order

A node with `position = 'absolute'` leaves the flow of its container. It takes no room there, and its siblings lay out as if it were not there. It lies over its container, at the distances that its `inset` gives from the edges of the container. Give `top` and `end` to pin a badge to the top end corner of a card. Give both sides of an axis, such as `left` and `right`, to stretch the node between them, unless it has a `width` or `height` of its own. A side that is not set leaves the node free there, and a node with no side of an axis sits at the start of it. Negative distances move the node past the edge, such as a badge that hangs over the corner of a card. Absolute nodes suit badges, close buttons, ribbons and overlays inside one container, while [anchors](#anchors) place nodes against the safe area or the screen.

The property `zIndex` orders a node among its siblings. A sibling with a higher `zIndex` draws above the ones with a lower one, and it takes the pointer first where they overlap. Siblings with the same `zIndex` keep the order of the tree, so a later one draws above an earlier one. The order never moves a node, and it works in a `stack` as well as in a row or a column. The nodes out of the flow, the absolute and anchored ones, draw above the children in the flow, in the order of their own `zIndex`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.card{width = 360, padding = {vertical = 24, start = 24, ['end'] = 96},
    ui.label{text = 'Daily chest', font = 'heading'},
    ui.label{text = 'Open it before midnight.'},
    ui.badge{text = 'New', tone = 'accent', position = 'absolute', inset = {top = -12, ['end'] = -12}},
})

ui.mount(ui.stack{width = 400, height = 240,
    ui.card{zIndex = 1, width = 260, height = 160, align = 'start', ui.label{text = 'On top'}},
    ui.card{width = 260, height = 160, align = 'end', ui.label{text = 'Below, though later in the tree'}},
})
```

### Overflow

A node draws its content even where it reaches past its bounds, such as a child with a negative `inset` or a child with a fixed size larger than the node. Set `overflow = 'clip'` to cut what the node and its children draw at the edges of the node, such as a small window onto a larger map. A card, a panel and a scroll always cut the children of their flow, while their absolute and anchored children lie over them uncut unless they set `overflow = 'clip'`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{width = 240, height = 160, overflow = 'clip',
    ui.image{image = 'ui/map.png', width = 480, height = 320, align = 'center'},
})
```

### Split panes

A `splitter` shows two or more panes with a handle between each two, such as a list beside its details or an editor beside its preview. Its `sizes` give each pane its share of the room that the handles leave, so `{1, 3}` gives the first pane a quarter. Dragging a handle moves only the two panes beside it, and the arrow keys move the handle that has the focus by a twentieth of the room, while the arrows across the axis pick the other handles. Every pane keeps at least its size in `minSizes`, or its own `minWidth` or `minHeight` when `minSizes` names none. When the player lets go of a handle, the splitter reports `resize` with the new shares, which an app keeps to restore the panes at the next start.

On a phone or a tablet, a finger takes a handle across a touch target, wider than the line it draws, so a handle stays easy to catch. A splitter with a `collapse` width shows only its first pane while it is narrower than that width. It reports `collapse` in the frame its width crosses that value and hides the other panes in the next frame, so a [navigation split](navigation.md#a-list-and-its-detail) whose areas are its panes moves the detail onto the list in the frame the panes change. The test `GUI-047` of the test project shows three panes, their handles with every device and a list and its detail that collapse on a narrow window.

```lua
local ui = require('haylen.ui')

local split
local frame = ui.mount(ui.splitter{sizes = {1, 3}, minSizes = {220, 320}, collapse = 640, handle = 'grip',
    onResize = function(event) settings.panes = event.sizes end,
    onCollapse = function(event) split.collapsed = event.collapsed end,
    ui.column{id = 'list', align = 'stretch'},
    ui.column{id = 'detail', align = 'stretch'},
})
split = ui.newNavigationSplit{primary = {gui = frame, id = 'list'}, detail = {gui = frame, id = 'detail'}, root = Inbox()}
```

### How the layout works

The layout runs once per frame, before the GUIs draw, in two passes. In the measure pass, a parent asks each child how big it wants to be in the room that it offers. In the arrange pass, the parent gives each child its final rectangle, and the child places its own children inside it. Drawing then paints what the layout placed.

The room that a parent offers is a set of constraints, a smallest and a largest size along each axis. The largest size binds the child in one of three ways: the child takes exactly that size, at most that size, or any size, as a scroll offers its content along the axis that scrolls. A column offers each child at most its own width and any height, and the child answers with the size that its content needs within its `minWidth`, `maxWidth`, fixed sizes and `aspectRatio`.

Each node keeps its last four measures and the rectangle it last took. A parent that asks again with the same room gets the size from that cache without any work, and a node that keeps its rectangle and holds no change skips its arrange. So a frame where nothing changed lays out nothing, and a node that moves never measures its content again.

A change to a node, such as a new text or a new `width`, forgets the measures of that node and of the nodes around it up to the nearest relayout boundary. A relayout boundary is a node whose size never follows its content: a node with a fixed `width` and a fixed `height`, a node with one of them and an `aspectRatio`, a floating node such as a dialog or a window, and the root of a GUI. The next frame lays out only that part of the tree, in the rectangle it had, so a change inside a card of a fixed size never moves the rest of the screen. Give a fixed size to a part of the screen that changes often, such as a score or a timer, to keep its layout small. A new area of a GUI, a new screen size or density, and a change of the theme, the fonts, the text scale, the direction or the language lay out the whole GUI again. A node that changes its own `theme`, `direction`, `language` or `maxTextScale` lays out every node inside it again, the cells of its collections too, since they read these from the nodes around them.

The layout rounds the edges of every node to the nearest pixel of the screen, rather than its size. Two nodes that share an edge share its pixel too, so no gap and no overlap opens between them at a fractional scale, such as a scale of 1.5 or a UI scale that the player picked. An edge that lies in the middle between two pixels, as the edges past a padding of 10 units do at a scale of 1.25, always rounds up. So a node whose size is a whole number of pixels keeps that size wherever it sits. A node whose width is no whole number of pixels, such as a `maxWidth` of 260 units on a screen of 1.07 pixels in a unit, may lose the last fraction of a pixel to the rounding, so it breaks the lines of its own text at its whole pixels alone, and a text that only just fits always draws as many lines as its node has room for. The nodes that it holds share its exact width, so a row of three tiles that fills its panel to the unit keeps them on one line at every scale.

The children of a row or a column that share its length with `grow`, and the cells of a `grid`, keep the fractions of a pixel of their lengths until that rounding. Each one starts on the pixel where the one before it ends, and the last one ends at the edge of the container. The rounding always starts from the exact place of a node in its GUI and never from the rounded edge of its container, so a node lies within half a pixel of its place through any number of containers inside one another. So three equal children in 100 pixels are 33, 34 and 33 pixels wide, with no gap between them. Icons, marks and the text beside them center on the nearest pixel.

The function [`debug.stats()`](../lua-api/debug.md#debugstats) returns the counters of the layout of the last frame in its `layout` table, and the statistics window shows them, so a part of the screen that lays out more than it should shows at once. The test `GUI-038` of the test project shows text lined up by its baseline, an absolute badge, siblings ordered by `zIndex`, a row that wraps as it narrows and these counters.

```lua
local debug = require('haylen.debug')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local gui = ui.mount(ui.column{gap = 12,
    ui.card{width = 320, height = 120, ui.label{id = 'score', text = 'Score 0'}},
    ui.label{text = 'The score changes in a card of a fixed size, so the rest of the column keeps its layout.'},
})

local score = 0
timer.every(1, function()
    score = score + 10
    gui:set('score', {text = 'Score ' .. score})
    local layout = debug.stats().layout
    print(layout.measures .. ' measures, ' .. layout.cacheHits .. ' from the cache, ' .. layout.roots.change .. ' parts laid out again')
end)
```

### The layout contract

Every GUI keeps the same rules wherever its nodes sit, so containers nest in any order and a part of the screen never breaks the parts around it:

- Clips nest. A node inside a card, a scroll or a node with `overflow = 'clip'` is cut by every clip around it, and it takes the pointer only where it shows.
- A GUI lays out in the safe area, unless it mounts with `placement = 'screen'` or a node anchors to the screen with `anchorTo = 'screen'`.
- Scroll areas inside scroll areas share a finger, the wheel and the trackpad by their axis. A gesture goes to the innermost area under it that moves along its axis, a finger that passes the end of an area moves the area around it, and a control that follows the finger, such as a slider or the handle of a splitter, keeps it from the areas around it.
- The keyboard of the system never hides the field being edited. The GUIs move up together until the field shows, and every scroll area gains the room that the keyboard covers of it, as [text entry](#text-entry) explains.
- A modal presentation fits a compact screen: a popover becomes a sheet, and a sheet fills the width.

## Place it on the screen

Sizes and positions are design units of the `design` resolution in `haylen.json`, which is 1920 by 1080 in Haylen Island and by default. The metrics of the built-in themes suit that resolution. The [rendering guide](../graphics/rendering.md) explains the scaling policies that map design units to the screen. The functions [`viewport.setScaling`](../lua-api/viewport.md#viewportsetscalingpolicy) and [`viewport.setDesignSize`](../lua-api/viewport.md#viewportsetdesignsizewidth-height) change them while the app runs, and every GUI lays out in the new areas from the next frame on.

### The safe area

The app draws over the whole screen on every platform, under notches, dynamic islands, rounded corners and gesture bars. The safe area is the part of the screen that they leave free. By default, `ui.mount` lays out the root of a GUI inside the safe area, so its controls are never hidden. Every Haylen Island screen, the HUD included, keeps that default.

A round screen, such as the screen of a watch, shows nothing in its corners. Its safe area is the largest square inside its circle, so the GUIs of a phone keep clear of the curve, and [`window.round`](../lua-api/window.md#windowround) tells an app that lays its content out along the circle itself.

A GUI that paints a background to the edges of the screen mounts with `placement = 'screen'`. It then keeps its controls inside the safe area with a `safeArea` node or with anchors. Toasts, snackbars and banners always appear at the top or the bottom edge of the safe area, stacked so they never cover each other.

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{
    ui.image{image = 'ui/title.png', fit = 'cover', align = 'stretch'},
    ui.safeArea{ui.column{justify = 'end', padding = 32, ui.button{text = 'Start', variant = 'primary', align = 'end'}}},
}, {placement = 'screen'})
```

### Anchors

An [anchor](../lua-api/ui.md#anchors) takes a node out of the layout of its parent and pins it to an area: the safe area, the whole screen, or the bounds of its parent. A node can sit at a corner, at the middle of an edge or at the center, or it can stretch along an edge, a band or the whole area. The property `margin` keeps it away from the edges. Anchored nodes follow the safe area when it changes, such as when a phone turns.

An anchored node draws over the nodes that stay in the layout and takes a press before them. So the HUD over a play area that stretches along the screen takes an anchor too, such as `anchor = 'stretch'`, which keeps its buttons above the play area and inside the safe area.

A node anchored with `anchorTo = 'parent'` moves and resizes with its parent. That suits touch controls in the corners of a play area that shares the screen with panels.

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{
    ui.image{image = 'ui/sky.png', fit = 'cover', anchor = 'stretch', anchorTo = 'screen'},
    ui.button{id = 'pause', icon = 'ui/pause.png', variant = 'icon', anchor = 'topRight', margin = 16},
    ui.panel{anchor = 'stretchBottom', height = 120, margin = {0, 24}, ui.label{text = 'Wood 12'}},
}, {placement = 'screen'})

ui.mount(ui.row{
    ui.stack{grow = 1, align = 'stretch',
        ui.playArea{id = 'stage', align = 'stretch'},
        ui.touchStick{action = 'move', mode = 'floating', touchOnly = true, width = 360, height = 300, anchor = 'bottomLeft', anchorTo = 'parent', margin = 24},
    },
    ui.panel{width = 420, ui.button{text = 'Restart'}},
})
```

### How the GUI paints

Each node records what it paints into a draw list of its own: a short list of commands, such as a shape, a text, a picture, a nine-slice, a clip or a fade, in the coordinates of its layout. A node records its list only in a frame that changed its paint, such as a new property, a new layout, a new theme, a new density of the screen or a picture that arrived. Every other frame replays the list as it is through the 2D renderer, with the transform and the tint of the node and the scrolls around it. So a frame that shows what the frame before showed records nothing and allocates nothing, a scroll moves its content without recording it, what a scroll holds outside its view sends nothing to the GPU, and a node whose `scale` or `opacity` a tween animates keeps its list and changes only how it replays. A node that stops drawing, such as one that hides, lets go of the pictures it painted, so they leave the GPU once nothing else uses them, and records its list again when it shows.

The parts of a node that follow the player live in small lists of their own, its layers, which the node records apart from its paint:

- The highlight holds what follows the pointer and the presses, such as the fill of a hovered button or the knob of a slider. A hover records the highlight alone, so it never records the text of the node.
- The selection and the caret of a field record when they move or blink, and never the text of the field.
- The focus ring records when the focus moves to the node or away from it.

The highlight replays under the paint of the node, and the selection, the caret and the focus ring replay over it, under the children of the node. The function `Component::getPaintRecords` counts how many times a node recorded its paint, so a test or a tool can check that a frame records only what changed.

A kind of C++ records its paint by overriding `paint` and, for what follows the player, `paintHighlight`. Both receive a `ui::PaintContext` with the bounds of the node, its content inside the padding of its style (`getContent`) and a `ui::Painter` that records into its list. A kind paints its own surface on the bounds and everything it holds on the content. The method `render` receives the content too and runs only the items of the node, which take the pointer, the keyboard and the focus, and calls `invalidatePaint` or `invalidateHighlight` when something that its properties do not tell changes what it paints, such as a value that a drag moves.

```cpp
// The gauge draws its children, such as a label, between its track and its frame. A change of its `level` property invalidates its paint, so the gauge records its list again in that frame alone.
void Gauge::render(ui::Context& context, const math::Rect2D&) {
    drawChildren(context);
}

void Gauge::paint(ui::PaintContext& paintContext, ui::Painter& painter) {
    const math::Rect2D& bounds = paintContext.getBounds();
    const math::Rect2D filled{bounds.x, bounds.y, bounds.width * static_cast<float>(level), bounds.height};
    painter.drawShape({.bounds = bounds, .radii = {8.0F, 8.0F, 8.0F, 8.0F}, .color = math::Color::fromHex(0xFF20242A)});
    painter.drawShape({.bounds = filled, .radii = {8.0F, 8.0F, 8.0F, 8.0F}, .color = math::Color::fromHex(0xFF4CAF50)});
    painter.drawChildren();
    painter.drawOutline(bounds, 8.0F, 2.0F, math::Color::white());
}
```

### GUIs that follow the world

A GUI can follow something that moves in the world instead of a place of the screen, such as a name over a character or the marker of an objective. The method [`gui:anchorTo(anchor)`](../lua-api/ui.md#guianchortoanchor) gives the GUI an anchor, and in every frame the anchor says where the GUI goes, at which scale and opacity, and how far it is from the viewer. The UI knows nothing of what the anchor follows. The 3D renderer makes anchors with [`graphics3d.newAnchor`](../lua-api/graphics3d.md#graphics3dnewanchorcamera-target-options), as the [anchors guide](../3d/anchors.md) explains, and a plugin can make anchors of its own. A plugin of any language implements the interface `haylen.ui.GuiAnchor` and gives it to a GUI with `setAnchor` of `haylen.ui.Guis`, such as for the pins of a map that it draws.

An anchored GUI draws under the other GUIs of its layer, so the HUD and the menus stay on top. Anchored GUIs draw from the farthest to the nearest, so a nearer label covers a farther one and takes the pointer and the taps from it. They keep the focus rules of every GUI and draw at the resolution of the UI, so their text stays sharp at every scale. Each one draws cut to the view of its anchor, such as the part of the screen that the camera of one player of a split screen covers. A GUI that the anchor keeps to the screen stays inside the view of the anchor within the safe area. Once its point leaves the view it slides along the edge toward the point, with an arrow in the accent color of the theme.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local camera = graphics3d.newCamera({position = m.vec3(0, 3, 8)})
local goal = graphics3d.newAnchor(camera, m.vec3(-20, 0, 15), {clampToScreen = true})
local marker = ui.mount(ui.panel{padding = 8, ui.label{text = 'Objective'}})
marker:anchorTo(goal)
```

### GUIs on surfaces

A GUI can draw somewhere other than the screen, on a surface. A surface is a place with its own size, pixel density, safe area, focus and input. A surface of a render target, such as the screen of a console in a game, is a texture that the app shows anywhere, on a sprite, on a quad of 2D or on a material of 3D. A flat or curved sheet in a 3D world, such as a terminal on a wall, needs none of this by hand: the [panels of 3D worlds](../3d/world-guis.md) bring a surface that takes its pointers, its size in pixels and its place for screen readers by itself. A surface of an [output](../platform/displays.md#content-on-another-display) shows GUIs on another display, such as a scoreboard on a TV, with the size, the pixel density and the work area of the output. The function [`ui.newSurface`](../lua-api/ui.md#uinewsurfaceoptions) makes one, and the `surface` option of `ui.mount` mounts a GUI on it.

The GUIs of a surface lay out in its area in UI units, where the pixel density of the surface says how many pixels one unit covers, and draw into its target in every frame before any view draws, so a mesh that shows the target shows what they drew in that frame. The UI hands a surface of an output the pointer over the window of the output, in its points. The app hands a surface of a render target its pointer with [`surface:pointer`](../lua-api/ui.md#surfacepointerkind-x-y-options), at the place in UI units where the pointer meets the picture, such as where a ray from the camera meets a mesh, so the UI never guesses how the app shows the texture. The method answers whether the GUIs took the pointer, so the app hands the others to what lies behind. When the place that shows the texture changes its size, [`surface:reshape`](../lua-api/ui.md#surfacereshapeoptions) gives the surface its new size, scale or safe area. Every surface keeps a focus of its own. The keys, the text and the navigation of the player go to the screen, or to the one surface that [`surface.focused`](../lua-api/ui.md#surfacefocused) names, such as a terminal that the player walked up to, while the focus of the screen waits where it was. The bounds and the hit tests of a GUI on a surface are in the UI units of the surface, the same places that `surface:pointer` takes.

A surface shares the themes, the pictures, the fonts and the drag and drop of the UI. A surface of an output shows the [native views](native-views.md#views-on-surfaces) of its GUIs in the window of the output, as the window of the app shows them, and a surface of a render target, which lies in no window, shows a native view only as the picture of the `texture` or the `stream` mode. Screen readers read the GUIs of a surface of a render target where the app shows its target on the screen, which the app tells with [`surface.screenCorners`](../lua-api/ui.md#surfacescreencorners), such as the corners of a quad that the camera projects, or with [`surface:setScreenMap`](../lua-api/ui.md#surfacesetscreenmapmap-options) for a bent shape, so a person who listens finds the buttons of a terminal on a wall where they show and presses them through the focus of the surface. The GUIs on the surface of an output form a tree of their own in the window of the output where the platform holds elements there, as the [guide of screen readers](../lua-api/accessibility.md#screen-readers) lists. A surface that only decorates, such as a poster, says so with its [`decorative`](../lua-api/ui.md#surfacedecorative) option and gives screen readers nothing. One that nobody sees for a while stops drawing with [`surface.visible`](../lua-api/ui.md#surfacevisible) set to `false`, and one that shows small or from the side keeps mipmaps with the option `mipmaps`. A surface ends when its owner ends, when the app closes it or when its output closes, and its GUIs unmount in the next update.

The example shows a surface on a mesh of the app and does by hand what a panel does by itself.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')

local screen = ui.newSurface({width = 512, height = 320, pixelDensity = 2, mipmaps = true, clearColor = '#FF1B2430'})
ui.mount(ui.column{
    padding = 12,
    gap = 8,
    ui.label{text = 'Door control'},
    ui.button{id = 'open', text = 'Open', onClick = function() print('The door opens.') end},
}, {surface = screen})

local world = graphics3d.renderWorld(nodes.newWorld())
local quad = graphics3d.newMesh(graphics3d.primitives.quad({size = m.vec2(1.6, 1)}), {pickable = true})
local material = graphics3d.newMaterial({model = 'unlit', baseColorTexture = screen.target.texture})
local panel = world:add({mesh = quad, materials = {material}, transform = m.compose({0, 1.5, -2})})

-- The texture coordinates of a hit on the panel run from its top left corner, so times the size of the surface in UI units they give the place of the pointer.
local Door = {}

function Door.press(ray, kind)
    local hit = world:raycast(ray)
    if hit and hit.instance == panel then
        screen:pointer(kind, hit.uv.x * screen.width / screen.scale, hit.uv.y * screen.height / screen.scale)
    end
end

-- Screen readers find the buttons of the panel where its corners land on the screen, which follow the camera in every frame.
function Door.place(camera)
    local corners = {}
    for index, corner in ipairs({m.vec3(-0.8, 2, -2), m.vec3(0.8, 2, -2), m.vec3(0.8, 1, -2), m.vec3(-0.8, 1, -2)}) do
        local x, y, depth = camera:project(corner)
        if depth <= 0 then
            screen.screenCorners = nil
            return
        end
        corners[index] = m.vec2(x, y)
    end
    screen.screenCorners = corners
end
```

C++ code makes a surface with `ui::Ui::createSurface`, from `ui::Surface::Options` or from a `std::shared_ptr<platform::Output>`, mounts a GUI on it with the `surface` of `ui::Ui::MountOptions`, hands it a pointer with `ui::Ui::pointer`, which returns whether its GUIs took it, gives it the keys with `ui::Ui::setFocusedSurface` and tells screen readers where it shows with `ui::Surface::setScreenCorners` or `setScreenMap`, or that it decorates with `setDecorative`, and draws into a target of its own with `setSharedTarget`.

A plugin of any language makes a surface with `create` of the service `haylen.ui.Surfaces` and mounts a GUI on it with the field `surface` of `Guis.Mount`. The function `getTarget` hands out the render target, whose texture a material of 3D or a picture of 2D shows, `sendPointer` hands the surface what meets it there and tells whether its GUIs took it, and `focus` gives it the keys. The function `createOnOutput` makes the surface of an [output](../platform/displays.md) on another display instead, whose window hands it the pointer itself, and `getSurface` of `haylen.graphics3d.GuiPanels3D` returns the surface of a [panel of a 3D node](../3d/world-guis.md#on-nodes). The function `fromInstance` shares a surface that a script or another plugin hands over. The surface and its GUIs leave with the handle or its owner, while a shared surface stays with who made it. The [contract](../reference/contract.md) lists every function.

### Layers and drawing order

GUIs draw in the order of their `layer` option, and GUIs on the same layer in the order you mounted them. So a later GUI covers an earlier one, with everything it holds. Inside a GUI, nodes draw in the order of the tree, and the [`zIndex`](#absolute-position-and-stacking-order) of a node moves it above or below its siblings. A scroll draws its content at the place of its node, so the nodes after it cover what scrolls, such as a sheet anchored to the bottom.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.row{ui.label{text = 'Coins 12'}}, {layer = 1})
local pause = ui.mount(ui.panel{align = 'center', ui.label{text = 'Paused'}}, {layer = 2})
```

### Popups float over every GUI

The list of a combo box, a menu, a context menu, a picker and a tooltip are popups. A popup draws over every GUI, whatever the layer of the GUI that opened it, and stays inside the safe area above the on-screen keyboard. It hangs below its control, or above it when only the room above fits it, and its content scrolls when it is taller than the room. A press outside the popups closes them and presses nothing under them, so a tap that closes a menu never also presses the button under it. The action `uiCancel` and the system back close the popup on top, and the focus goes back to the control that opened it. The rows of lists and menus are at least as tall as a button, so they are easy to tap. The popup of a `combo`, a `menuButton`, a `contextMenu`, a `colorField`, a `datePicker` and a `timePicker` grows out of its control and fades in as it opens, and fades out as it closes. It draws in the part `popup` of the style of its control, whose box is its surface, and the control holds the state `expanded` while the popup is open. So the values of the part under `expanded` are the look of the open popup, and its other values are the look it grows from and fades to, through the transitions of the part. A popup that closes draws on while it fades, without input, focus or elements for screen readers, so a press on what lies under it reaches that control. The lists of a `codeEditor` and of the cells of a `dataGrid` belong to an edit, so they show and go at once in the same part. The [styles guide](styles.md#motion) explains transitions, and the [reference](../lua-api/ui.md#styles) lists the parts. The function [`ui.placePopup`](../lua-api/ui.md#uiplacepopupanchor-size-area-options) places what an app draws itself the same way.

```lua
local ui = require('haylen.ui')

ui.mount(ui.button{id = 'map', text = 'Map', onClick = function(event)
    local placed = ui.placePopup(event.gui:bounds('map'), {x = 320, y = 240}, ui.popupArea(), {side = 'top', gap = 8})
    print(placed.side, placed.frame.y)
end})
```

### Testing the safe area on a desktop

A desktop window has no notch, so Haylen can simulate one. Set `debug.safeArea` in `haylen.json`, or call [`viewport.setSafeAreaSimulation`](../lua-api/viewport.md#viewportsetsafeareasimulationvalue) while the app runs. It takes a device, such as `'iphoneNotch'`, `'iphoneDynamicIsland'`, `'ipad'`, `'androidGestureBar'`, `'television'` or `'watchRound'`, whose insets follow the window as it turns between landscape and portrait. It also takes insets in window points. The option `debug.showSafeArea`, or [`ui.setSafeAreaVisible`](../lua-api/ui.md#uisetsafeareavisiblevisible), shades what lies outside the safe area and prints its insets where they cover no interface.

```json
{
    "name": "Notch Test",
    "debug": {"safeArea": "iphoneDynamicIsland", "showSafeArea": true}
}
```

## React to the player

Components report what the player does as events, such as `click` for a button or `change` for a slider. Your code answers them with handlers.

### Handlers

A handler is a key of a node that starts with `on` and an upper-case letter, and holds a function. The handler `onClick` answers the event `click`, and `onChange` answers `change`. The handler receives one table with the values of the event, plus `id`, `name` and `gui`. So a handler can change its own GUI through `event.gui:set`. The section of each kind in the [reference](../lua-api/ui.md#component-kinds) lists its events and their values.

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

ui.mount(ui.settingsForm{
    ui.settingsRow{label = 'Music', ui.slider{id = 'music', value = preferences.get('music', 0.7), width = 440, showValue = true, onChange = function(event)
        preferences.set('music', event.value)
    end}},
    ui.settingsRow{label = 'Subtitles', ui.toggle{checked = preferences.get('subtitles', true), onChange = function(event)
        preferences.set('subtitles', event.checked)
    end}},
})
```

Handlers run once per frame, in the update after the GUI drew, before the scenes update. A node with handlers and no `id` gets an id from the engine, such as `#1`. An error inside a handler stops the app and shows the error screen with the message and its Lua stack trace. Handlers leave with their node, or earlier with [`gui:removeHandler(id, event)`](../lua-api/ui.md#guiremovehandlerid-event).

### Change a mounted GUI

You change a mounted GUI by node id instead of building it again:

- [`gui:set(id, properties)`](../lua-api/ui.md#guisetid-properties) changes some properties of a node and keeps the others. It checks the merged result first, so a bad value leaves the node as it was. Its `onX` keys add or replace handlers.
- [`gui:replaceChildren(id, children)`](../lua-api/ui.md#guireplacechildrenid-children) replaces every child of a node, such as the rows of a shop.
- [`gui:get(id)`](../lua-api/ui.md#guigetid) and [`gui:has(id)`](../lua-api/ui.md#guihasid) read the properties of a node and tell whether it exists.
- [`gui:bounds(id)`](../lua-api/ui.md#guiboundsid) returns where a node last drew, which suits a tutorial that points at a button. In the frame where the window changes, it already answers for the new window.
- [`gui:states(id)`](../lua-api/ui.md#guistatesid) tells the states of a node as it last drew, such as `hovered`, `focused` or `checked`.
- [`gui:command(id, 'focus')`](../lua-api/ui.md#guicommandid-name-arguments) moves the focus to a node.

Values that the player changed, such as typed text or a moved slider, stay in the component. A `set` changes them only when it names that same property.

A `set` costs a check of the merged properties, so set only what changed. The Haylen Island HUD checks a dozen values every frame and calls `set` only when one of them changed. It compares a translation by the plain value it shows, so it sets the day label again only when the day number changes.

```lua
local ui = require('haylen.ui')

local hud = {shown = {}}
hud.gui = ui.mount(ui.column{
    ui.label{id = 'day', text = ''},
    ui.progress{id = 'health', value = 1},
})

-- Sets a property only when its value changed since the last frame.
function hud:show(id, key, value, compared)
    local shownKey = id .. '.' .. key
    compared = compared or value
    if self.shown[shownKey] ~= compared then
        self.shown[shownKey] = compared
        self.gui:set(id, {[key] = value})
    end
end

function hud:update(game)
    self:show('health', 'value', game.health)
    self:show('health', 'tone', game.health < 0.3 and 'danger' or 'success')
    self:show('day', 'text', {key = 'hud.day', arguments = {day = game.day}}, game.day)
end

hud:update({health = 0.25, day = 3})
```

### The node model

Every node of a GUI has three names. Its id is the one the app gives it, for `gui:set` and the handlers. Its key names it by that id, or by its kind and its place among its siblings under the key of its parent, so a node that the GUI builds again in the same place has the key of the node it replaces. Its handle names the object that draws it now, and a handle of a node that left the GUI finds nothing.

When `gui:replaceChildren` builds nodes again, each new node takes over what the person did to the node of its key: the focus, the place of its scroll, the sections of an `accordion` or the items of a `tree` that the person opened, and the item at the start of the view, the focused item and the selection of a `collection`. Values that the app names in the new tree win, so a new `accordion` with `expanded = {}` starts closed and a `collection` with `selected` takes that selection.

A hot reload does the same for whole GUIs. A module that mounts a GUI as it runs mounts it again when it reloads, and the new GUI takes over what the person did to the GUI that showed as the reload began, whose root has the same key. So a HUD that you edit keeps its focus, its scrolls and its selections while you work on it. A text field that is being edited goes on being edited, with the same text selected. In C++, `ui::Context::getHandover` returns the `ui::GuiHandover` that keeps the GUIs and gives their state to the GUIs that mount before the next frame.

```lua
local ui = require('haylen.ui')

local shop = ui.mount(ui.column{id = 'shop'})

-- Rebuilding the rows keeps the scroll of the list and the focus of the row the person was on.
local function showRows(items)
    local rows = {}
    for index, item in ipairs(items) do
        rows[index] = ui.button{id = 'item-' .. item.id, text = item.name}
    end

    shop:replaceChildren('shop', {ui.scroll{height = 300, ui.column(rows)}})
end

showRows({{id = 1, name = 'Sword'}, {id = 2, name = 'Shield'}})
```

A node also has states, the facts its look depends on: `hovered`, `pressed`, `focused`, `focusVisible`, `focusWithin`, `selected`, `checked`, `indeterminate`, `expanded`, `disabled`, `readOnly`, `invalid`, `editing`, `empty`, `dragging`, `dropTarget` and `loading`. The pointer, the focus and the kind of the node set them while it draws, and [`gui:states(id)`](../lua-api/ui.md#guistatesid) reads them.

Each property names what a change of it invalidates: the paint of the node, its style, its layout, its children or what screen readers hear of it. A `set` marks only that, so a new color repaints the node and lays nothing out, while a new text lays it out again. In C++, `ui::Component::getInvalidation` tells what changed in a node, `ui::Gui::getChangedNodes` lists the nodes that changed since the GUI last drew, and `ui::Gui::findNode` finds a node by its `ui::NodeHandle`.

### Screens that change

A screen that shows changing data, such as the state of a device or a list of results, mounts its GUI once and changes it in place. Each change touches only what changed:

- Values that change, such as a label, a badge, a progress value, `enabled`, `visible` or `checked`, change with `gui:set` on nodes with an `id`. Nothing is built again, so nothing moves and nothing loses its state.
- A part whose shape changes, such as the rows of a list or the page of a tab, changes with `gui:replaceChildren` on the node that holds it, and only when its shape changed. Rebuilding it for a new value only costs work. The call works on the nodes that leave and on those that come, however many others the screen has, so a chat that adds a row changes a small node that holds the new rows and not the column of all of them.
- A long list or one whose items come and go often is a [`collection`](#long-lists), which reuses its cells and keeps the place of the list as items change.

A node that a GUI builds again keeps the state of the node it replaces when it has the same kind in the same place among its siblings: the focus, the text being edited with its keyboard and the place of a scroll. So a field that the player types in keeps typing when the screen around it is built again. A node with an `id` keeps that state wherever it moves, such as a field below a notice that comes and goes, so give an `id` to every field and control whose siblings change. A press in progress goes on only with a node of the same `id` and kind, so the next row of a list never takes the click of the row that left, and it ends without a click when that node comes back disabled or hidden, or not at all. An id comes from the thing that the node shows, such as `order-1842`, and never from its place, such as `row1`, since the row that moves into that place would then take the click that was meant for the one before it. The ids that the engine gives nodes with handlers, which start with `#`, are new every time, so they keep nothing.

Children that replace others draw in the frame they arrive in, laid out and with their text and pictures, so a rebuilt screen never shows an empty frame. Still, a screen that rebuilds everything on every change moves its parts whenever their shape changes, while a screen that sets values only changes the values.

```lua
local ui = require('haylen.ui')

local screen = {}
screen.gui = ui.mount(ui.column{
    ui.label{id = 'status', text = 'Connecting'},
    ui.filterField{id = 'filter', placeholder = 'Filter devices'},
    ui.column{id = 'devices'},
})

-- Values change in place, and the rows change only when the list itself changed.
function screen:show(state)
    self.gui:set('status', {text = state.connected and 'Connected' or 'Connecting'})
    if state.devices ~= self.shownDevices then
        self.shownDevices = state.devices
        local rows = {}
        for _, device in ipairs(state.devices) do
            rows[#rows + 1] = ui.label{text = device.name}
        end
        self.gui:replaceChildren('devices', rows)
    end
end

screen:show({connected = true, devices = {{name = 'Kitchen light'}, {name = 'Front door'}}})
```

### Bind nodes to a model

A form or a panel of settings shows values that the app keeps, and the person changes them on screen. A model holds those values once, so no handler copies a value from the screen to the app and back. The function [`ui.newModel`](../lua-api/ui.md#uinewmodelfields) makes a model from a table of fields, a GUI takes it with the `model` option of `ui.mount`, and each node names the fields it shows in its common property `bind`, which maps a property of the node to a field, such as `bind = {checked = 'music'}`.

The binding works both ways. Before a GUI draws, every bound node takes the fields that changed, so writing `settings.fields.volume = 0.5` moves every slider that binds `volume`. When the person moves the slider, the slider writes its value into the field as it reports its `change` event, so the model holds what the screen shows, and the other nodes that bind the field follow it in the next frame. The listeners of `model:on('change', ...)` hear each change once the frame ends, whoever made it, which suits saving the settings. A field holds the values of JSON, so the fields of a model save and load as they are.

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

local sound = ui.newModel(preferences.get('sound', {music = true, volume = 0.7}))
ui.mount(ui.column{gap = 16,
    ui.checkbox{text = 'Music', bind = {checked = 'music'}},
    ui.slider{min = 0, max = 1, bind = {value = 'volume', enabled = 'music'}},
    ui.label{bind = {text = 'volume'}},
}, {model = sound})

sound:on('change', function()
    preferences.set('sound', {music = sound.fields.music, volume = sound.fields.volume})
end)
```

### Kinds of the app

A part that an app shows in many places, such as the card of a player or a row of a shop, becomes a kind of its own with [`ui.addComponent`](../lua-api/ui.md#uiaddcomponentkind-definition-options). The kind declares its properties with their defaults, and its function `build` returns the tree of a node from their values. A node of the kind then reads like any other node: `ui.profileCard{name = 'Ada'}` builds it, `gui:set` and the handle of the node change its properties, tweens animate them and the inspector shows them. The GUI builds the tree of the node again once a property changed, before it draws, and the nodes of the new tree keep their state by their ids and places, as in [screens that change](#screens-that-change). The tree takes no handlers, so the app hears the events of its nodes with `ui.on`.

A kind gives its nodes a look of their own with `style` and its `variants`, as a theme styles the kinds of the engine, and the theme still restyles it through `components`. Its `parts` name the pieces that the style gives a look and that its function `paint` draws.

A kind names events of its own in `events`, such as the `rate` of a row of stars, and the handle of a node reports them with [`node:emit`](../lua-api/ui.md#nodeemitevent-fields). The handler `onRate` of the node and `ui.on` hear them like the events of the engine, and the properties that `playerProperties` names reach the model that the node binds.

A kind can also draw itself with a function `paint`, which fills one list of drawings, shapes, texts, pictures, lines, polygons, the boxes of its parts and clips, in the coordinates of the node. The node draws the list under its tree and calls `paint` again only once its paint changed, such as a property or its size, so a chart or a meter of the app calls no Lua in a frame that draws what the frame before drew, and its drawings cross into C++ as one list. The [reference](../lua-api/ui.md#drawings-of-a-kind) lists every drawing.

```lua
local ui = require('haylen.ui')

ui.addComponent('profileCard', {
    properties = {name = '', online = false},
    build = function(card)
        return ui.row{gap = 8,
            ui.avatar{name = card.name},
            ui.label{text = card.name, grow = 1},
            ui.statusIndicator{text = card.online and 'Online' or 'Away'},
        }
    end,
})

local gui = ui.mount(ui.column{ui.profileCard{id = 'ada', name = 'Ada'}})
gui:set('ada', {online = true})
```

### Move, fade and animate nodes

The method [`gui:transform(id)`](../lua-api/ui.md#guitransformid) returns the transform of a node: an offset, a scale, an opacity and a tint, on top of the place that the layout gives the node. Tweens animate a transform in C++, without running Lua every frame, so menus can slide and buttons can pulse cheaply.

```lua
local math2d = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local menu = ui.mount(ui.column{align = 'center', gap = 16,
    ui.label{id = 'title', text = 'Haylen Island', font = 'title'},
    ui.button{id = 'play', text = 'Play', variant = 'primary'},
})

local title = menu:transform('title')
title.opacity = 0
title.offset = math2d.vec2(0, -40)
tween.to(title, 0.6, {opacity = 1, offset = math2d.vec2(0, 0)}, {ease = 'backOut'})
```

### Events of every node

Every node can also report its life and the pointer. The events `mount` and `unmount` tell when the node joins and leaves its GUI. The events `show` and `hide` tell when it starts and stops drawing. The events `hover`, `press`, `drag`, `release` and `scroll` report the pointer with positions and distances, which a custom control or a draggable card builds on. A node reports them only while it has a handler for them, because watching them costs a check every frame. The [reference](../lua-api/ui.md#the-events-of-every-kind) gives their values.

The function [`ui.on('event', listener)`](../lua-api/ui.md#uionname-listener-options) hears every event of every mounted GUI. It suits screens loaded from JSON, a sound for every click and analytics.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local ui = require('haylen.ui')

local click = assets.load('sfx/click.wav')
ui.on('event', function(event)
    if event.name == 'click' then
        audio.play(click, {bus = 'ui'})
    end
end)
```

## Give it a look

A theme holds every color, metric, font, surface and sound that the components use. No component draws a literal color, so a theme changes the look of every GUI at once.

### Themes

The engine ships the theme `dark`, which is active at start, and the theme `light`. The function `ui.setTheme(name)` switches every GUI at once, and `ui.setTheme(name, {transition = 'motion.medium'})` moves every color, size and shadow to the new theme over a duration of the theme instead. Only the kinds of nodes that read a value that changed draw again, and a switch keeps the focus, the scroll and the selection of every GUI.

An app adds its own theme with a JSON file and [`ui.loadTheme(path, options)`](../lua-api/ui.md#uiloadthemepath-options). The new theme starts from the theme `base`, `dark` by default, so the file lists only what it changes and follows the base when that one changes, such as a light and a dark theme over one file with the colors of a brand. Loading a file whose `name` matches a registered theme replaces that theme, and the change shows at once when it is active. A theme file is the asset `theme`, whose images and fonts load first, and hot reload builds it again whenever the file changes. Unknown keys, roles, metrics and surfaces are errors, so a typo never goes unnoticed. The [theme files](../lua-api/ui.md#theme-files) reference lists every key.

```json
{
    "name": "harbor",
    "colors": {"accent": "#FF2E9E62", "panel": "#FF1E2A3A"},
    "metrics": {"controlHeight": 72, "panelPadding": 24},
    "fontFiles": {"rounded": "fonts/rounded.ttf"},
    "fonts": {"title": {"font": "rounded", "size": 64}, "button": {"font": "rounded"}}
}
```

```lua
local ui = require('haylen.ui')

ui.loadTheme('ui/harbor.json')
ui.setTheme('harbor')
```

Haylen Island loads its theme this way at startup, in its `source/main.lua`.

A theme also holds tokens: a palette of named colors, spaces, radii, levels of elevation, durations and easings of motion, a type scale and a density. A style names a token instead of a value, such as `padding = 'space.medium'` or `background = 'palette.brand'`, and takes the value of the theme on screen, so a switch moves it. The guide [styles](styles.md#tokens-and-themes) explains every token, and the [theme schema](../../tools/haylen/schemas/theme.schema.json) describes every key of a theme file, which `tools/tests/repository/test_themes.py` checks for every theme of the repository.

```lua
local ui = require('haylen.ui')

ui.addTheme({name = 'brand', palette = {brand = '#FF2F6FDE'}, colors = {accent = 'palette.brand'}, tokens = {density = 'compact'}})
ui.setTheme('brand', {transition = {duration = 'motion.medium', ease = 'motion.emphasized'}})
local card = ui.card{style = {padding = 'space.medium', radius = 'radius.large', elevation = 'elevation.2'}}
```

### Themes of plugins

A theme lasts until its owner ends, and the theme added last under a name answers, so a plugin brings a theme of its own or replaces one of the app, or of the engine, by adding a theme under its name. The theme before it answers again once the owner of the new one ends. The UI keeps the name that the app chose: once the last theme of that name leaves, it draws the theme `dark` and the log says which theme is missing, and a theme that comes under the name shows again, so a plugin or a module that reloads never leaves the app in another theme. A node that names a theme in its `theme` property raises an error once no theme of the name is left.

A script adds a theme with [`ui.addTheme`](../lua-api/ui.md#uiaddthemedefinition-options), C++ with `ui::Ui::addTheme`, and a plugin of any language with the service `haylen.ui.Themes` of the [plugin contract](../reference/contract.md), which takes the JSON text of a theme file.

<!-- example
void example(const haylen::ui::ThemesClient& themes, HaylenOwner owner)
-->
```cpp
#include "haylen/ui/ThemesClient.hpp"

// The theme starts as a copy of "dark" and takes the image of its panels from the content of the plugin.
const HaylenHandle added = themes.add(R"({
    "name": "harbor",
    "colors": {"accent": "#FF2E9E62"},
    "surfaces": {"panel": {"image": "@harbor-kit/images/panel.png", "slice": 24}}
})", "dark", owner);
```

### Colors, metrics and fonts

Colors come in families of roles:

- The role `background` is the screen behind the GUIs, which an app paints where no game shows, and the corners around a rounded play area take it.
- The roles `window`, `panel`, `raised` and `tooltip` fill surfaces, and `overlay` dims the app behind modal dialogs.
- The roles `hover`, `pressed`, `selection` and `focus` mark states.
- The roles `border` and `borderStrong` draw lines, `scrollbar` and `scrollbarHover` draw the thumbs of scroll bars, and `scrollbarTrack` draws the grooves they run in.
- The roles `text`, `textMuted`, `textDisabled` and `onTooltip` write text.
- The accent and the four tones `success`, `warning`, `danger` and `information` each come in four roles. There is a fill, and the ink on that fill, such as `onAccent`. There is a subtle background, such as `accentBackground`, and a text color that reads on the window, such as `accentText`.

So a `progress` bar with `tone = 'danger'` fills with the `danger` color. A `badge` with the same tone uses `dangerBackground` and `dangerText`, or `danger` and `onDanger` when it is `solid`.

Metrics size the controls. The metric `controlHeight` sets the height of buttons, fields and sliders. The metric `itemSpacing` is the default gap, and `panelPadding` pads cards, panels and dialogs. More specific metrics size single parts, such as `progressHeight`, `sliderTrackHeight`, `toggleWidth` and `iconSize`.

Every part that a component draws reads its theme. The shadows of floating surfaces read `shadow`, `shadowSize` and `shadowOffset`. The caret of fields reads `caret`. Panels and popups round their corners by `panelRadius`, and the rows of a popup and the title bar of a window follow it inside. The space between a box and its text is `contentSpacing`, and the focus ring keeps `focusGap` from its control. Disabled nodes draw at `disabledOpacity`. Tooltips and context menus wait for `tooltipDelay` and `longPressDuration`. The reference lists every [color](../lua-api/ui.md#theme-colors) and [metric](../lua-api/ui.md#theme-metrics).

Labels choose a font role: `body`, `caption`, `button`, `heading`, `title` or `monospace`. Fonts are sized when drawn, so one registered font serves every role and size. The size of a role is the size of its em square, like every text size of the engine. So one type scale draws every font at the same scale, and a font with tall ascenders or deep descenders gets taller lines instead of smaller letters. A role can name a family of the font library, which `text.addFontFamily(name, family)` adds. Then the components draw the characters that its faces lack from the fallback fonts of the family, so one theme serves every language, Japanese included. A role with `bold` or `italic` draws with those faces of the family. A role with `ligatures = false` keeps a glyph for every letter, as the `monospace` role does for code, whose text also breaks only between its tokens. Each fallback draws at the size of the em square of its face, so symbols match the letters around them.

Text drawn straight over the game needs an outline to stay readable. The Haylen Island titles and captions use `color = 'onAccent'` with a dark `outline` for that reason.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{align = 'center',
    ui.label{text = 'Day 3', font = 'title', color = 'onAccent', outline = '#FF1B1E2B', outlineWidth = 4},
    ui.progress{value = 0.2, tone = 'danger', text = 'Fire'},
    ui.badge{text = 'Raiders', tone = 'danger', solid = true},
})
```

### Surfaces

A surface paints a part of a component with a nine-slice image instead of flat colors, such as the paper panels and wooden dialogs of a textured game. A nine-slice image is cut into nine pieces. The four corners keep their size, while the edges and the center stretch or tile to fill the bounds. The built-in themes have no surfaces. The reference lists [every surface and every key of an image](../lua-api/ui.md#theme-surfaces).

The key `slice` is measured in texture pixels and drawn at `scale`, while `padding` is in design units. Insets of four numbers run clockwise from the top: top, right, bottom and left. A theme may leave out the hover or pressed surface of a button, and the normal surface of the same button stands in for it. Haylen Island gives its buttons hover states with the same image and a different `tint`.

A surface image ignores the color the component would use, so every tone of a progress bar would look alike. With `colorize = true`, the image is multiplied with that color, so one light image serves every color. Haylen Island draws the fill of every HUD bar from one light image, `track-fill.png`. The tone of each `progress` node turns it green for health, orange for food and fuel, and red when one runs low.

The fill of toggles, sliders and progress bars stays inside the `padding` of the `track` surface, so a framed bar keeps its frame visible around the fill. Haylen Island pads its groove by 5 units, so the fill sits inside its outline. A toggle draws its `track` in every state. Its `trackFill` fills the groove and fades in as the `knob` slides on. So the track never moves, an empty groove means off and a full one means on.

```json
{
    "name": "island",
    "imageFilter": "linear",
    "surfaces": {
        "track": {"image": "ui/track.png", "slice": 28, "scale": 0.93, "padding": 5, "filter": "linear"},
        "trackFill": {"image": "ui/track-fill.png", "slice": 16, "scale": 1.3, "colorize": true, "filter": "linear"},
        "knob": {"image": "ui/knob.png", "colorize": true, "filter": "linear"},
        "touchButtonPressed": {"image": "ui/touch-button-pressed.png", "filter": "linear"}
    }
}
```

### One node in another look

Every node takes the common properties `theme` and `style`, which reach the node and every node inside it. The property `theme` draws the subtree with another registered theme, such as a light card in a dark screen. The property `style` replaces single values of the theme, such as one button that is rounder and greener than the others. It takes the sections `colors`, `metrics`, `fonts`, `surfaces` and `sounds` of a theme file.

Styles nest, so a value that a style leaves out comes from the style or theme around the node. A color of a style can name a theme color role, such as `'accentText'`. The UI looks that role up every frame. So a styled node follows a theme switch, higher contrast and reduced transparency without being built again. The property `cursor` sets the shape of the mouse cursor over a node.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{style = {colors = {accent = '#FF2E9E62'}, metrics = {controlRadius = 40}},
    ui.button{text = 'Rounder and greener', variant = 'primary', cursor = 'pointingHand'},
    ui.button{text = 'Selected', variant = 'toolbar', style = {colors = {text = 'accentText'}}},
    ui.card{theme = 'light', ui.label{text = 'A light card'}},
})
```

### Sounds

A theme can also decide how the UI sounds. Its section `sounds` names a sound file for each kind of interaction: `press` for buttons, rows and menu items, `focus` for each move of the focus with keys, gamepads and remotes, `toggle` for check boxes, toggles and other choices, `step` for sliders and steppers, and `type` for typing in text fields. The engine plays them itself, so the app needs no listener on every control to click. The reference lists [which components play each sound and every key](../lua-api/ui.md#theme-sounds).

Every sound loads once, in the background, when its theme registers or when a node with a style that names it first draws. A press never waits for a file. The sounds play through the [bus](../audio/audio.md#buses) `ui` of the mixer unless a sound names another bus. So a settings screen mutes all of them with one call, `audio.setBusMuted('ui', true)`, and a volume slider sets `audio.setBusVolume('ui', value)`.

Fast input never piles sounds up. Each kind of interaction plays one sound at a time, and a new one cuts the old one with a short fade. A sound also waits for its `interval`, 50 milliseconds by default, so a held arrow key that races through a list plays an even row of ticks. Raise the interval of `focus` or `type` when your ticks are long.

A style changes the sounds of one part of the screen. A style with `sounds = {press = false}` makes a button silent, and a style with another `press` sound gives a confirm button its own chime. Like every value of a style, it reaches the nodes inside the node too.

Contrast and motion settings never change the sounds: the high contrast theme plays the sounds of the theme you chose, and screen readers and reduced motion leave them on. They are sounds of the app like any other, so the [audio session](../audio/audio.md#the-audio-session) still applies, and the silent switch of an iPhone quiets them in the default `ambient` session.

```lua
local audio = require('haylen.audio')
local ui = require('haylen.ui')

ui.addTheme({name = 'clicky', sounds = {
    press = {sound = 'audio/ui/click.ogg'},
    focus = {sound = 'audio/ui/tick.ogg', volume = 0.6, interval = 0.08},
    toggle = {sound = 'audio/ui/switch.ogg'},
}})
ui.setTheme('clicky')

ui.mount(ui.column{gap = 16,
    ui.button{text = 'Start'},
    ui.button{text = 'Buy', style = {sounds = {press = {sound = 'audio/ui/coins.ogg'}}}},
    ui.checkbox{text = 'Interface sounds', checked = true, onChange = function(event)
        audio.setBusMuted('ui', not event.checked)
    end},
})
```

The test `GUI-034` of the test project plays every sound of a theme, with a silent button, a button with its own sound and a switch that mutes the bus.

### The Haylen Island theme

The file `samples/games/tiny-island/content/ui/theme.json` turns the `dark` theme into the casual fantasy look of the game, with art painted for it in high definition. It is a good model for a textured theme:

- The key `imageFilter` is `linear`, so the icons, portraits and logo of the screens stay smooth when the screen scales them. Every surface sets `"filter": "linear"` for the same reason.
- The key `fontFiles` registers the rounded display font of the game, and `fonts` gives it to every role but `monospace`.
- The key `colors` sets a slate indigo palette with white text and a royal blue accent. Green, orange and red tones color the HUD bars. A yellow `focus` color rings the navigation target and marks the chosen class name.
- The key `metrics` makes controls larger, with `controlHeight` 84. It lowers `panelPadding` to 10, because the panel image brings its own padding, and sizes bars, sliders, check boxes and the switch to the art.
- The surfaces `panel`, `card`, `dialog`, `toast` and `menu` use one panel image at different scales and paddings. The surface `banner` uses the blue ribbon with only left and right borders, so the ribbon stretches in the middle and keeps its folded ends.
- The three button variants use slate, blue and red buttons. The hover states tint the normal image. The pressed states use the pressed art, whose face sits lower on a thinner bevel.
- The surface `track` is a dark groove with `padding` for its outline. The surface `trackFill` is a light pill with `colorize`, which the accent, a tone or the toggle state colors. The surface `knob` is a light knob with `colorize`, so a held knob darkens with the `pressed` color.
- The surfaces `stickBase`, `stickKnob`, `touchButton` and `touchButtonPressed` give the touch controls a ring, a knob and a round button with its pressed state.
- The keys `check`, `checkChecked`, `field`, `fieldFocused`, `tab` and `tabSelected` are the remaining surfaces. Chips and badges keep the flat colors of the palette.

The switch of the settings screen shows how the surfaces work together. Off, it is the empty groove with the knob at its start. On, the blue fill covers the groove and the knob sits at its end. Held, the knob darkens, and focused, the yellow ring surrounds it. The same three images draw every state.

### The fantasy theme of the test project

The folder `samples/tests/content/interface/themes/fantasy/` holds an image theme in the casual fantasy look of Haylen Island, made for any app to take. It has `theme.json`, the atlas `atlas.png` with every piece of the theme, and eight icons of 128 pixels in `icons/`. Copy the folder into the `content/` folder of your app under the same path, with the font `text/fonts/lilita-one-regular.ttf` and its license, and load it on top of `dark`. The test `GUI-015` of the test project shows it next to the dark and light themes.

```lua
local ui = require('haylen.ui')

ui.loadTheme('interface/themes/fantasy/theme.json')
ui.setTheme('fantasy')
```

- Every surface names the atlas in `image` and its piece in `source`. So the whole theme is one texture of 1152 by 764 pixels, and its draws batch together. The tool `samples/tests/tools/interface/pack-fantasy-theme.py` packs the painted pieces into the atlas, writes the theme file and cuts the sheet of icons.
- The buttons of the three variants have a normal and a pressed piece, and the hover states tint the normal piece. Chips reuse the slate button at a smaller scale, the selected chip reuses the focused field, and the selected segment reuses the blue button.
- One panel piece draws `panel`, `card`, `dialog`, `window`, `menu` and `toast` at different scales and paddings. The surface `titleBar`, a blue plate, caps the window as its title bar and gives dialog titles their band. The red round `close` button closes windows and toasts, with a pressed piece and a tint for the hover.
- Fields, check boxes and radio marks have an empty piece, and a focused, checked or selected piece. The slots of slot grids reuse the field.
- Switches, sliders and progress bars share the dark groove of `track`, the light pill of `trackFill` and the light `knob`. Both light pieces use `colorize`, so the accent and every tone color them: green health, blue mana and loading.
- Tabs have a slate and a blue piece. The rows of lists, trees, tables and popups and the cells of collections take the blue selection plate of `cellSelected`, which `cellHover` and `cellPressed` tint.
- The scroll bars draw a light thumb with `colorize` in a dark groove of `scrollbarTrack`. They keep the lane and the gap of the engine, 10 units here.
- The badge is a light pill with `colorize`. So a solid badge takes the fill of its tone, and a badge that is not solid takes its background. The theme makes those backgrounds opaque dark tones, so the frame of the badge still shows. The text of a badge sits in the middle of the pill at every scale.
- The tooltip is a dark box of its own. The metrics size the controls to the art, with `controlHeight` 72 and `choiceSize` 46.

## Move the focus with every device

Players reach your interface with a mouse, a finger, a keyboard, a gamepad or a TV remote. The pointer and fingers press what they touch. The other devices act on the focus: one control at a time that a ring marks. Every GUI works with every device without extra code, as long as you give it a sensible first focus.

### The pointer

A click or a tap presses the control under it and moves the focus there. The mouse and a slider take the focus as the press goes down. A finger inside an area that scrolls gives it with its tap or its long press, so a finger that scrolls leaves the focus where it was. The function `ui.usingPointer()` returns `true` while the mouse is over something the interface owns. That is a control, an open dialog or menu, a floating window, a card, panel or touch control, or the child of a context menu. Empty space inside columns, rows and stacks lets the pointer through to the game. So gameplay that reacts to raw clicks checks `ui.usingPointer()` first. Each finger answers on its own through `ui.usingPointer(id)`: a finger that landed on a touch control or pressed on the interface is the interface's, and every other finger is the game's, so a second finger turns the camera while the thumb holds a touch stick. The function `ui.usingKeyboard()` returns `true` while a text field has the focus, so gameplay checks it before it reads raw keys. A [layer](#layers-and-the-input-router) that a plugin adds to the interface counts as well: it uses the pointer over what it covers and while it holds a press, and the keyboard while it holds a key it took.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') and not ui.usingPointer() then
            print('Walk to the clicked tile.')
        end
        if input.keyPressed('space') and not ui.usingKeyboard() then
            print('Jump.')
        end
    end,
})
```

### Keyboards and gamepads

Buttons, choices, inputs, rows, slots, play areas and the other interactive parts of a GUI take the focus. The [navigation actions](../lua-api/ui.md#navigation-actions) move it:

- The arrow keys, the directional pad and the left stick move the focus to the nearest control in that direction. A stick moves it once it leans past the press threshold, and a stick or a directional pad held repeats the move after 0.4 seconds and then 20 times a second, as Android does, so a press a little long never moves twice. A key held repeats the move as the person set the repeats of the keyboard in the system. A stick that leans along both axes moves the focus along the axis it leans the most, so a push up with a little sideways lean moves up. A node can name its neighbor with `focusLeft`, `focusRight`, `focusUp` or `focusDown`. Sliders, range sliders, steppers, segmented controls and carousel dots use left and right themselves. A control that uses a direction only while something is left to do there, such as a table that scrolls sideways or a zoomed image, lets the next press move the focus on, and a key that stays down never carries the focus out of it. Every press of a key counts, also when a slow frame lets several come at once: the UI reads one of them in each frame, in the order the person pressed them.
- Enter, Space and the south button press the focused control. Escape and the east button go back.
- The menu key and the north button open the context menu around the focus.
- Page Up, Page Down, Home, End and the shoulder buttons page through collections.
- Tab walks the controls in drawing order, also from one text field on to the next.

An app remaps any of them by defining an action with the same name in its action map, and the others keep their built-in bindings. The UI hears the gamepads that the default action map reads, so a game that hands the menus to one player sets the `devices` of the default map to the gamepad of that player, and the other players move nothing in the menus. Their presses stay with their own maps, as the [input guide](../input/input.md#local-multiplayer) explains.

A screen gives the first focus with `autofocus = true` on a node, or with `gui:command(id, 'focus')`. Every Haylen Island screen does this, so a gamepad player can start at once. A screen of the [navigation](navigation.md) that asks for no focus gives its first control to a player who navigates with a gamepad, a remote or the keyboard, so no screen leaves that player without a way in. When a GUI that had the focus shows and nothing has it any more, the next direction or accept takes it back, at the control that had it last. A GUI that never had the focus, such as a HUD, leaves the directions to the game. The focus that a GUI asks for holds only while the person chooses no other control, as in native toolkits: a press of the mouse or a finger that comes after the request and before the focus lands, which takes a frame or two, keeps the control it pressed, and the request ends. A control that takes no focus yet, such as a button that waits disabled for its data, gets it once it is enabled, unless the focus moved meanwhile, and until then the player has the control nearest to it. Set `focusable = false` to keep a HUD button out of navigation, and call `ui.clearFocus()` to drop the focus when gameplay starts. Set `focusMode = 'accessibility'` on a control that a screen reader stops on but that the arrows, the gamepad and Tab skip, such as a summary between two forms.

The focus stays inside its GUI. Modal presentations, such as dialogs, sheets and popovers, and menus keep it until they close, and then give it back to where it was. A node with `focusScope = true` keeps it the same way. A GUI that stops drawing, such as the GUI of a covered scene, remembers its focused control and gives it the focus again once it draws. The property `focusWrap` wraps the focus around the ends of a row or a column. A scroll brings the focused control into view, and keeps it there when the scroll gets smaller, such as when a bar appears under it or the window shrinks. Once the person scrolls the control away, it stays away.

The directions also read what lies between the controls. While the next control of a scroll lies more than half a view away, a direction scrolls the area by half of its view instead, and the focus moves once the control is close. An area without a control, such as a page of terms, takes the focus itself. So a person with a remote reads every page of the app, and you add no invisible buttons to a text. The reference gives the [whole rule](../lua-api/ui.md#scrolling-with-the-focus).

Going back is the job of the root of a GUI. The action `uiCancel` first closes an open popup or presentation, or puts back a carried item. Otherwise it sends `cancel` to the innermost focus scope or to the root of the GUI, where a screen goes back with an `onCancel` handler.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Menu = {}
Menu.__index = Menu

function Menu:enter()
    self.gui = ui.mount(ui.column{
        justify = 'center',
        alignItems = 'center',
        gap = 16,
        focusWrap = 'vertical',
        onCancel = function() scene.pop() end,
        ui.button{text = 'Continue', variant = 'primary', width = 480, autofocus = true},
        ui.button{text = 'New game', width = 480},
        ui.button{text = 'Options', width = 480},
    }, {owner = self})
end

scene.push(setmetatable({}, Menu))
```

### The focus ring

The focused control shows a ring in the `focus` color of the theme. It follows the corners of the control. The ring appears once the player navigates with the keyboard, a gamepad or a remote, and a click or a touch hides it again. A focus that your code moves keeps the ring as the player last saw it. It shows the ring at once when a gamepad was the last device used. So a mouse or touch player never sees a ring appear on its own. While the ring is hidden, the first direction only shows it, and the first accept shows it and presses the focused control. Dialogs give the focus to their last button that is not destructive.

```lua
local ui = require('haylen.ui')

local menu = ui.mount(ui.column{gap = 16,
    ui.button{id = 'play', text = 'Play'},
    ui.button{id = 'options', text = 'Options'},
})

-- The focus starts on Play, and the ring shows once the player navigates or when a gamepad was the last device used.
menu:command('play', 'focus')
```

### Who gets a press

The keyboard and gamepads drive both the interface and the game, so the focus decides who hears each press. A press that the interface answers never reaches the actions of the app, like a click on a button. While a control has the focus, every navigation key and button and the left stick belong to the interface. A key that closes a popup, a dialog or a carried item stays with the interface too. So an action bound to the same key, such as a `pause` bound to Escape, fires only when the interface answers nothing. The keys and buttons of the interface are those of the navigation actions, remapped or built in. While a text field edits, every key belongs to the field, as the [text input guide](text-input.md#how-a-field-edits) explains. The [input guide](../input/input.md#who-owns-the-keyboard-and-the-gamepad) describes the whole model.

A node takes keys and navigation actions of its own with its `keys` and `actions`, such as an editor panel that saves with F2 or a list that deletes its row with Delete. The keys go to the node with the focus first and then out through its parents to the root of the GUI, so the panel hears F2 while the focus is on any control inside it. The first node that takes a key keeps it until it goes up, and the focus and the game hear the keys that no node takes. The [keys of a node](../lua-api/ui.md#keys-of-a-node) lists the rules with an example.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{id = 'notes', keys = {'f2'},
    onKey = function(event)
        if event.down then
            print('Saved the notes.')
        end
    end,
    ui.textArea{id = 'text', value = 'Groceries'},
    ui.button{id = 'clear', text = 'Clear'},
})
```

### Layers and the input router

The interface is a stack of layers, and the input of the player reaches them through one router. The GUIs of the app make two layers in the middle of the stack, as [hit tests and gestures](#hit-tests-and-gestures) explains. The debug windows of the engine make the layer on top. A plugin adds layers of its own above or below the GUIs, such as a drawing canvas under the menus or a tool panel over them.

The router hears every event of the window as it arrives and keeps it until the next frame. At the start of the frame, before the scenes update, it hands the events to the layers from the top down:

- A press of the pointer, a finger, a key or a navigation action goes down the stack until a layer takes it. That layer keeps the press, so every later move and the release reach it alone. The layers above it that let the press pass hear it cancelled.
- A press that no layer takes belongs to the game. Its later moves and its release reach every layer, and their answers change nothing.
- A move of the pointer without a press, a wheel and typed text go to the first layer that takes them. A layer that the pointer leaves for a layer above it hears that the pointer left.

The GUIs take what lands on a control, a card, a panel or an open popup, and let empty space through, as [the pointer](#the-pointer) explains. So a layer under the GUIs hears what lands between the controls and on a play area, and a layer over them takes what it covers before any control sees it. The functions `ui.usingPointer()`, `ui.usingPointer(id)` and `ui.usingKeyboard()` answer for the whole stack.

Layers are a C++ extension point, as [layers of the UI](../core/architecture.md#layers-of-the-ui) in the architecture guide describes.

### Hit tests and gestures

The GUIs of the app make one layer, the layer of the GUIs, which hit tests the nodes as each GUI drew them in its last frame and hands their pointers to them. A pointer that goes down on a GUI opens a gesture arena, where the tap of a control, a long press, a drag and the scroll of the areas around it compete for the pointer. So a drag that starts on a button scrolls its list, a finger on a list that glides stops it without pressing anything, and a second finger cancels the presses of the first. A touch control claims its finger at once, so the finger stays with it until it lifts. Set `pointer = 'none'` on a node to let the pointer through it, and call `gui:hitTest(x, y)` to ask which node lies at a point. The [pointer and gestures guide](pointer.md) explains each rule.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.stack{
    ui.image{image = 'ui/vignette.png', pointer = 'none'},
    ui.button{id = 'pause', text = 'Pause', align = 'end'},
}, {placement = 'screen'})

local node = hud:hitTest(960, 540)
print(node and node.id or 'The game hears the pointer here.')
```

### TV remotes

An Apple TV and an Android TV have no pointer, so the focus ring shows from the start.

- The Siri Remote of an Apple TV moves the focus with swipes on its touch surface and with clicks on its edges. A click presses the focused control, and Menu goes back as `uiCancel`. Its play and pause button reports the pause key and the west button.
- The remote of an Android TV moves the focus with its directional pad, presses with select, and goes back with Back as `uiCancel`. Gamepads work as well.

On the root screen of an app, Menu and Back leave the app, as Apple and Google ask. On other screens, set [`window.setBackLeavesApp`](../lua-api/window.md#windowsetbackleavesappenabled) to `false` to keep them in the app. An open popup or dialog always keeps them.

```lua
local ui = require('haylen.ui')
local window = require('haylen.window')

-- A settings screen keeps Menu and Back in the app and closes itself on "uiCancel".
window.setBackLeavesApp(false)
local settings = ui.mount(ui.column{focusScope = true, onCancel = function(event)
    event.gui:close()
    window.setBackLeavesApp(true)
end,
    ui.toggle{text = 'Music', autofocus = true},
    ui.slider{value = 0.5},
})
```

### Drag and drop

Drag and drop moves a payload from the node it left to a node that takes it. A payload has a type, such as `'card'`, the id of its node and the entry of that node, such as a row of a list or the node itself. A node with an id drags with `draggable = true` and gives payloads of its `dragType`, and a node takes the payloads whose type its `accepts` names. One drag and drop serves every GUI, so a card moves from a GUI of the HUD to a GUI of a shop.

Every device moves a payload. The mouse and a pen drag it past the slop of the gesture arena, a finger after a long press, and the node, the row or the slot itself follows the pointer above every GUI until it lets go, held by the point that the press landed on. What no target takes glides back to its place, while a reorderable collection opens the place where its item lands. The keyboard, gamepads, remotes and screen readers carry it through the focus: accept picks it up, the focus moves to a target, and accept drops it there, while `uiCancel` puts it back. A dragged payload near an end of a scroll area scrolls it. The target hears `dragEnter`, `dragOver`, `dragLeave` and `drop`, the source hears `dragEnd` with whether a target took its payload, and the states `dragging` and `dropTarget` style the source and the target. A list and a slot grid drag and take their rows and slots instead of the node, with payloads of the type `'item'`. The [reference](../lua-api/ui.md#drag-and-drop) gives every property and event.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.card{id = 'letter', width = 96, height = 64, draggable = true, dragType = 'mail', ui.label{text = 'Letter'}},
    ui.card{id = 'mailbox', width = 160, height = 120, accepts = {'mail'}, style = {dropTarget = {background = '#FF2E7D5B'}},
        onDrop = function(event) print(event.source .. ' went into the mailbox.') end},
})
```

## Share the screen with the game

Many screens show the game next to their controls, such as a level with a side panel. A [play area](../lua-api/ui.md#uiplayareaproperties) marks the part of a GUI where the game shows, so the focus can go to the game too:

- While the play area has the focus, the directions, accept and menu reach the action map of the game. They never move the focus or press a control.
- Cancel, Tab and the action `uiFocus`, the View button of gamepads by default, stay with the interface. Tab and `uiFocus` move the focus to the controls and back.
- A click or a touch on the play area gives it the focus and still reaches the game.
- The method `gui:bounds(id)` tells where the play area lies, so a camera can draw the world inside it.
- The function `ui.focusOwner()` returns `'playArea'`, `'control'` or `'none'`.

A screen where the game plays next to controls gives the first focus to its play area. Then the keys play the game, and Tab, `uiFocus`, a click or a tap reach the controls. A play area with a `radius` rounds the corners of the game, with the `cornerColor` around them.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.defineAction({name = 'move', type = 'vector', up = {'key:up'}, down = {'key:down'}, left = {'key:left'}, right = {'key:right'}, bindings = {'stick:left'}})

local Level = {}
Level.__index = Level

function Level:enter()
    self.x, self.y = 0, 0
    self.gui = ui.mount(ui.row{
        onCancel = function() scene.pop() end,
        ui.playArea{id = 'world', grow = 1, radius = 16, autofocus = true},
        ui.panel{width = 360,
            ui.label{text = 'Level 1', font = 'heading'},
            ui.slider{id = 'zoom', min = 1, max = 4, value = 2},
            ui.button{text = 'Restart'},
        },
    }, {owner = self})
end

-- The hero walks while the world has the focus, and the slider takes the arrows once Tab moved the focus to it.
function Level:update(dt)
    local dx, dy = input.vector('move')
    self.x = self.x + dx * 180 * dt
    self.y = self.y + dy * 180 * dt
end

function Level:render()
    local area = self.gui:bounds('world')
    if area then
        graphics2d.beginScreen()
        graphics2d.drawCircle(area.x + area.width / 2 + self.x, area.y + area.height / 2 + self.y, 24, '#FFF2B23A')
    end
end

scene.push(setmetatable({}, Level))
```

## Scroll long content

Content taller than its room goes into an area that scrolls. Short content goes into a `scroll`. Long lists of data go into a `collection`, as [long lists](#long-lists) explains.

### Scroll areas

A [`scroll`](../lua-api/ui.md#uiscrollproperties) shows one child in an area that scrolls up and down, or sideways with `axis = 'horizontal'`. It measures as tall as its content, so it scrolls only when something bounds it. That is a `height`, a `maxHeight`, or `grow = 1` inside a column, which makes it scroll inside the room its parent leaves. With `snap = 'item'`, the content glides on to an item once the player lets go, the one nearest to where its speed takes it, and `'center'` and `'page'` land with an item in the center or on whole views, as in a collection. The command `scrollTo` scrolls it from code, to an offset or to a node inside it.

```lua
local ui = require('haylen.ui')

local entries = {}
for index = 1, 40 do
    entries[index] = ui.label{id = 'entry' .. index, text = 'Quest log entry ' .. index}
end

local cards = {}
for index = 1, 8 do
    cards[index] = ui.card{width = 360, ui.label{text = 'Level ' .. index}}
end

local journal = ui.mount(ui.column{padding = 32, gap = 24,
    ui.label{text = 'Journal', font = 'title'},
    ui.scroll{id = 'log', grow = 1, ui.column{gap = 8, children = entries}},
    ui.scroll{axis = 'horizontal', snap = 'item', height = 240, ui.row{gap = 24, children = cards}},
})
journal:command('log', 'scrollTo', {node = 'entry40', align = 'end'})
```

### Scroll bars

An area that scrolls shows no scroll bar unless the app asks for one with `scrollbar = true`, as the [design guidelines](#design-guidelines) explain. A bar that an app asks for runs in a lane of its own, beside the content. The bar never covers the content and never touches it, so text never runs under a thumb. The thumb runs in a groove of the theme color `scrollbarTrack` along the whole bar, so the bar shows how long the content is and where the view lies in it. Content that fits keeps the whole width, and the layout never jumps back and forth as the bar comes and goes. Every area that scrolls also fades its content out to transparent along each edge where it goes on, so a card cut by the edge reads as content that continues, not as a broken card. The fade works on the alpha of the content, so the card, the gradient or the image behind the list shows through it, and no shadow ever darkens the ends of a list. Each drawing fades on its own, so in the fade a little of what lies under a picture shows through it. A light card on a dark page shows it most, so give a dark picture there no card behind it. The reference describes the [lane, its metrics and the fade](../lua-api/ui.md#scroll-bars).

```lua
local ui = require('haylen.ui')

-- A log is a long document whose position matters, so it asks for a bar.
local lines = {}
for index = 1, 200 do
    lines[index] = ui.label{text = 'Line ' .. index}
end
ui.mount(ui.scroll{height = 400, scrollbar = true, ui.column(lines)})
```

### Scrolling with wheels and trackpads

Every area that scrolls follows the device that moves it:

- A trackpad, and the other precise devices of macOS, Android and the web, move the content by the points of the screen they move, at once. So the content follows the fingers.
- Each step of a mouse wheel moves the content by the theme metric `scrollLine`, 64 UI units by default, gliding there. Shift turns a mouse wheel sideways.
- Each step of the crown or the bezel of a watch moves the content by `scrollLine` too, forward for a clockwise turn, in the innermost vertical area at the center of the window, as the [input guide](../input/input.md#rotary-input) explains.
- The option `scrollSpeed` of the `input` section of `haylen.json`, 1 by default, multiplies every scroll before the UI and the app see it. The function `input.setScrollSpeed()` changes it while the app runs, which suits a setting of the player. A theme or a `style` changes `scrollLine` for its areas.

The trackpads and the mouse of macOS report the phases of their gestures, and so does the two-finger swipe of a touchpad on Android 14 and later. So a `scroll` and a `collection` move under them the way a finger moves them on a touch screen. The content follows the fingers and stretches past an end, with a resistance that grows the farther it goes. Once the fingers leave, the content flings on with the speed it had and bounces at an end, or springs back at once when it lies past one. The momentum that macOS adds after the fingers leave moves nothing there, and fingers that touch the trackpad again stop the fling. The areas without a motion of their own follow that momentum instead: the `textArea`, the body of a `dialog` and the popups. The precise devices of the web report no phases, so they move the content within its range and never stretch it.

Each gesture moves one area:

- A gesture of the wheel or the trackpad keeps the axis it starts along, the one it moves most. It goes to the innermost area under the pointer that can move along that axis in that direction, or else to the innermost one that scrolls along that axis. So a vertical gesture over a horizontal list scrolls the page around it, and only a sideways gesture scrolls the list.
- The gesture stays with that area until it pauses for a moment, until the pointer moves away while it rests, or until fingers touch the trackpad again, even while the momentum of the last swipe still moves the content. It stays even when the content brings another area under the pointer. An area at its end leaves the next gesture that scrolls further to the area around it.
- A wheel or a trackpad that reports no phases, as on the web, Windows and Linux, never tells when fingers touch it again, and its momentum fills the pause between two swipes. So its gesture also ends once its motion turns clearly to the other axis: more than twice as far across the axis as along it, by a step of a wheel or a few points of a trackpad. A vertical swipe right after a sideways one over a horizontal list then scrolls the page around it at once.
- On a touch screen, a finger that drags goes to an area once it travels past a small distance. It picks the innermost area it pressed whose axis the drag follows more than the other axis, and keeps that axis until it lifts. So a finger that drags up over a horizontal list scrolls the page, and one that drags sideways scrolls only the list. Once the area takes the finger, the content moves at once by everything the finger travelled past that distance, so the content follows the finger one to one at any frame rate. A quick flick that lifts before the area took it still gives the area the finger as it lifts, so the content flings. That distance comes off once, so a finger that turns back over the place where it landed keeps moving the content. On Android, whose touches come at times of their own between the frames, the engine reads every finger where it is at the time of the frame, so a steady finger moves the content by equal steps. The [path of a touch](../input/input.md#the-path-of-a-touch) follows a finger from the system to the display, with the times that we measured.
- Areas inside each other that scroll along the same axis share the drag of a finger, as [nested areas](#nested-areas) explains.
- A `scroll` and a `collection` fling on after the finger lets go, and go past their ends or stretch there as their [scroll physics](#scroll-physics) says. A `textArea`, a popup and the body of a `dialog` fling too and stop at their ends. A finger that lands on content that glides, after a fling, a step of the wheel or an animated `scrollTo`, stops it where it is and drags it at once, without the small distance, as on a phone. That finger presses nothing, so a tap that stops a list never opens the row under it. The focus brings the control it moves to into view at once, in every scroll around it, and a `scrollTo` to a node brings the node into view in the scrolls around its scroll too, so a list inside a page that scrolls never keeps a row out of sight below the page.
- A mouse never drags the content of an area, on any platform, the web included, as in the lists and pages of desktop apps. There a press and a drag of the mouse select text, drag an item or move a control, and the wheel and the trackpad scroll, as does a scroll bar where an area shows one. A browser that emulates a phone sends touches, which drag the content like a finger.

A touch screen tells taps from gestures. A finger that travels past that small distance, that shares the screen with another finger or that caught gliding content is a swipe, a drag or a pinch. So the button, row, chip or other control it pressed lets it go and never clicks, even when the finger lifts over it. Some controls follow the finger and keep it however far it travels. They are a `slider`, a `rangeSlider`, the handle of a `splitter`, the title bar of a `window`, a `carousel`, the picker of a `colorField`, a scroll bar, a notice swiped away and a text field being edited. A finger that the system cancels never clicks either.

An item that the player drags scrolls the area around it. That covers a node of [drag and drop](#drag-and-drop), a row of a draggable `list`, a slot of a `slotGrid` and the lifted item of a reorderable `collection`. Once the item nears an end that the innermost area under it can still move toward, the area scrolls, faster the closer the item gets. A finger picks such an item up only after a long press, so a finger that moves at once scrolls the area instead.

The `scroll` event of a node reports the same distances in UI units.

#### Nested areas

A list inside a page that scrolls the same way hands the finger to the page once the list reaches its end, as in native apps. The areas under the finger that scroll along its axis form a chain, from the innermost to the outermost:

- The finger moves the innermost area that has room. What it travels past the end of that area moves the next area out, in the same frame.
- Only the outermost area goes past its end, once no area has room. A `collection` with `refreshable` takes the pull down instead, once the page around it is back at its start, so pulling to refresh works inside a page.
- A finger that turns back first brings a stretched area back to its end, and then moves the innermost area again.
- A fling that reaches the end of an area goes on in the next area out, with the speed that it has at that moment.
- A finger that catches content that glides joins the areas around it the same way.

A wheel and a trackpad never pass a gesture on. The gesture stays with the area that it started in until it ends.

```lua
local ui = require('haylen.ui')

local rows = {}
for index = 1, 30 do
    rows[index] = ui.label{text = 'Comment ' .. index}
end

-- A drag over the comments scrolls them first and then the page around them.
ui.mount(ui.scroll{id = 'page', width = 600, height = 800,
    ui.column{gap = 16,
        ui.panel{height = 500, ui.label{text = 'The article'}},
        ui.scroll{id = 'comments', height = 400, ui.column{gap = 8, table.unpack(rows)}},
        ui.panel{height = 700, ui.label{text = 'More articles'}},
    },
})
```

The speed of a fling comes from the last tenth of a second of the finger. The UI fits a curve through the places where the finger was and the times when the system took them, so the fling is the same at every frame rate. An area with the physics `'bounce'` measures the finger as the scroll views of Apple platforms do: it leaves out the last sixtieth of a second, where a finger brakes as it lifts, and takes the mean speed of the thirtieth of a second before it. UIKit itself counts touches there. It leaves out the last step between two touches and takes the mean of the two steps before it, which are these times on a screen that reports 60 touches a second. The UI keeps to the times, so the same flick flings the same way on a screen that reports 120 touches a second and in an app that is loaded, where a table of UIKit goes a little farther or less far. A finger that rests before it lifts flings nothing. A fling counts from the moment the finger left the screen, so after a slow frame the content is already where the fling would be. A finger that lands on it catches it where it was at that moment, even when the app stood still in between, and presses nothing. The [input guide](../input/input.md#the-time-of-an-input) tells where those times come from.

### Scroll physics

Each platform has its own feel of scrolling, and people notice when an app scrolls the wrong way. So every area that scrolls takes the feel of the system by default. On an iPhone or a Mac, a list slows down gently after a flick and bounces like a rubber band at its ends. On Android, a list stops after a flick in a fixed time and stretches at its ends. On Windows, Linux and the web, a wheel stops the content at its ends, and a finger on a touch screen bounces it.

The property `scrollPhysics` of a `scroll`, a `collection` and a `textArea` picks one feel for one area, and the key `scrollPhysics` of a theme picks it for every area: `'auto'`, `'bounce'`, `'stretch'` or `'clamp'`. A game that wants the same feel on every device names one in its theme. The reference lists [what each value does](../lua-api/ui.md#scroll-physics).

```lua
local ui = require('haylen.ui')

ui.mount(ui.collection{id = 'inbox', height = 640, scrollPhysics = 'bounce', snap = 'item', types = {
    mail = {template = ui.label{height = 72, bind = {text = 'subject'}}},
}})
```

## Long lists

The kind [`collection`](../lua-api/ui.md#uicollectionproperties) shows any number of items of several types, in a vertical or horizontal list, in a grid or in a staggered grid, the way the native lists of phones do. It keeps only the cells it needs. It builds a cell from the template of a type only when no cell of that type is free. It binds the cell to the item it shows, and gives the cell to another item of the same type once it leaves the view. So a list of a hundred thousand items keeps a few dozen cells, and costs about what a list of a hundred does.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'quests', height = 640, selection = 'single', types = {
    chapter = {template = ui.sectionTitle{part = 'title', bind = {text = 'title'}}, sticky = true, interactive = false},
    quest = {template = ui.row{gap = 16,
        ui.label{part = 'name', bind = {text = 'name'}, grow = 1},
        ui.toggle{part = 'done', bind = {checked = 'done'}},
    }},
}, onSelect = function(event) print('Opened ' .. event.item .. '.') end})

local quests = {}
for chapter = 1, 20 do
    quests[#quests + 1] = {id = 'chapter-' .. chapter, type = 'chapter', title = 'Chapter ' .. chapter}
    for quest = 1, 50 do
        quests[#quests + 1] = {id = chapter .. '-' .. quest, type = 'quest', name = 'Quest ' .. quest, done = false}
    end
end
gui:collection('quests'):setItems(quests)
```

A sticky header stays whole at the start of the view. A header without a background, such as the chapters here, ends the rows at its lower edge, where they fade out, so they never show through its text, while a header with a background or glass of its own keeps the rows passing under it.

### Items, types and cells

Items are Lua tables that your app keeps. Give the collection a list of them with `setItems`, every item with a unique `id` and a `type`. The collection reads only the fields that a cell binds. It changes along with your list through `insert`, `remove`, `move` and `replace`. After you change the fields of items in place, `reload` binds them again. A second `setItems` compares the items by id, so the items that stay keep their sizes, their selection, the focus and their cells. A list too long to build at once loads in pages with `setPages`, whose loader returns a page or a promise of one.

A type has a template: a node tree in which nodes name themselves with `part`, and map their properties to fields of the item with `bind`. When the player changes a bound control, the new value writes back to the item before the handlers run. A binder, a Lua function that `setBinder` registers, fills in what a binding cannot express. Page loaders and the binders of the items ahead of the view run in one step per frame, before the GUIs draw. The binders of the items that a jump or a drag of the scroll bar brings run as the collection draws, so no row shows empty for a frame. The state that the UI keeps for a control, such as the knob of a toggle, its focus and its hover, follows the item and not the cell. That works because the ids of the components of a cell come from the item and from their place in the template. The [reference](../lua-api/ui.md#collections) describes types, templates, bindings and every method of [`UiCollection`](../lua-api/ui.md#uicollection) and [`UiCell`](../lua-api/ui.md#uicell).

### Layout, sizes and anchoring

A list places one item per line. A grid fills `lanes` cells across its axis, or as many as fit at `minCellSize`, and a type with a `span` takes several lanes or the whole line. Every line is as long as its longest cell. An item that was never laid out takes the `estimatedSize` of its type, which the measured items of the type teach when the type declares none. The lines keep their lengths in a Fenwick tree. This structure finds the line at an offset, and the offset of a line, in steps that grow only with the logarithm of the line count. With `cellAspect`, grid cells take their length from their width and need no measuring.

A staggered grid, the layout `'staggered'`, has no lines. Each item goes to the end of the lane that ends first, at its own length, so pictures of different heights fill their lanes without holes, and a type with a `span` other than one takes the whole line below the longest lane, as a section header does. The items join the lanes in their order, so their starts only grow, and the collection finds the items at an offset with binary searches over the starts and the farthest ends. The focus moves to the next item of the same lane, a drag lifts a cell in both directions, and the cells in view always include the next item of every lane on each side. A length that a frame measures places the items after it again once in that frame, and an item before the view whose length changed keeps what shows in place, as in a list.

```lua
local gui = ui.mount(ui.collection{id = 'photos', layout = 'staggered', minCellSize = 160, grow = 1, types = {
    photo = {template = ui.image{part = 'picture', bind = {image = 'picture', height = 'height'}}},
}})
gui:collection('photos'):setItems(photos)
```

The view holds what the player sees while the items or their sizes change. Before a change, it keeps the focused item, or the first measured item in view. After the change, it puts that item back where it was. So items inserted above, items measured above for the first time and a reordered list never move what shows. The same holds for a change of the layout, so a person who turns the phone, or widens a window until a grid fits more lanes, goes on at the item they were at. When that item leaves, the item that takes its place stands where it stood, such as the same message once it has the id that the server gave it. A collection with `stickToEnd` that showed its end keeps showing it. The method `scrollTo` aims again every frame while the items on the way are measured. The methods `save` and `restore` keep a place by item rather than by offset.

Code asks the collection what it shows: [`visibleRange()`](../lua-api/ui.md#collectionvisiblerange) returns the first and the last item in view, such as to load the thumbnails around them, `indexOf(id)` the place of an item, and `cellOf(target)` the cell that shows it, or `nil` while none does. The method `scrollBy` scrolls by a distance, such as one page from a button.

### Scrolling and the focus

A collection scrolls like a `scroll`: with the wheel, the trackpad, a finger that flings it, and the scroll bar it asks for. With `snap`, it lands on items or whole views. The place is chosen as the finger lifts, so the content goes there in one motion that starts at the speed of the finger. A flick, a release at 400 points of the screen per second or more, reaches at least the next item however short it is. A page turns one at a time, however hard the flick is. Content that comes to rest elsewhere, such as under a wheel, glides to the nearest place a moment later.

The keyboard, gamepads and TV remotes move the focus between items with the directions. The actions `uiPagePrevious`, `uiPageNext`, `uiFirst` and `uiLast`, on Page Up, Page Down, Home, End and the shoulder buttons, page through the innermost collection around the focus. The collection binds the items around the focused one, so the focus moves on to items that do not show yet and scrolls them in. The property `focusAlign = 'center'` keeps the focused item in the middle of the view, as TV lists do. An item whose cell the wheel or a finger took out of view keeps the focus, and the next direction brings it back first. With `rememberFocus`, the focus that enters the collection lands on its last focused item. With `focusWrap` along the axis, the focus wraps from the last item to the first.

```lua
local ui = require('haylen.ui')

-- A TV row keeps the focused poster in the middle and settles on whole items.
local gui = ui.mount(ui.collection{id = 'posters', axis = 'horizontal', height = 300, snap = 'item', focusAlign = 'center', types = {
    poster = {template = ui.button{part = 'title', bind = {text = 'title'}, width = 220}},
}})
gui:collection('posters'):setItems({{id = 'a', title = 'Harbor'}, {id = 'b', title = 'Lighthouse'}, {id = 'c', title = 'Reef'}})
```

### Pull to refresh

A list with `refreshable = true` refreshes as people know it from their phones. A finger pulls the list down past its start, and the rows give way like a rubber band. A ring fades in above them as soon as the gap has room for it, and closes as the finger goes. Once it is closed, letting go reports `refresh`. A finger that goes back up before it lets go refreshes nothing.

The list then rests under the turning ring until the app sets `refreshing` back to `false`. Then the rows glide back up. The app may set `refreshing` to `true` as well, such as for a button that refreshes, since a mouse, the keys, a gamepad and a remote pull nothing.

```lua
local timer = require('haylen.timer')
local ui = require('haylen.ui')

-- The timer stands for the answer of a server.
local gui
gui = ui.mount(ui.collection{id = 'news', height = 640, refreshable = true, types = {
    story = {template = ui.label{part = 'title', bind = {text = 'title'}}},
}, onRefresh = function()
    timer.after(1.5, function()
        local news = gui:collection('news')
        news:insert(1, {{id = 'n' .. news.count + 1, title = 'Story ' .. news.count + 1}})
        gui:set('news', {refreshing = false})
    end)
end})
gui:collection('news'):setItems({{id = 'n1', title = 'Story 1'}})
```

- The theme metric `refreshDistance` says how far the finger goes until the ring closes. It counts the finger, so it is the same on every system, whatever the [scroll physics](#scroll-physics) do past the ends.
- A refresh that ends at once still shows its ring for half a second, so it never flickers.
- Rows that the person scrolled to stay where they are as a refresh begins or ends. Only a list at its start glides.
- Items that a refresh inserts at the start of a list that rests there show under the ring at once, in whichever order the app inserts them and ends the refresh. A list that the person scrolled away keeps the rows that show, as every insert does.
- An empty list pulls too, together with the child that it shows without items.
- With reduced motion, the ring comes and goes at its full size, and the rows move without a glide.
- Screen readers hear that the list is busy while it refreshes.

### What a long list costs

The command `haylen engine bench --suite ui` runs the UI benchmark, `engine/bench/UiBenchmark.cpp`, on the headless platform. A list and a grid of a hundred thousand items take a fling every 45 frames for 900 frames, and then rest for 300 frames. The items have three types: a sticky header, a plain type and a type with a binder. For each phase, the benchmark prints the average and the worst CPU time of a frame, the items bound, the binder calls and the cells created. At its end, it prints the cells alive. These are the numbers of an Apple M5 Pro in Release:

| Layout | Phase | Frame ms | Worst ms | Binds | Binder calls | Cells created | Cells alive |
| --- | --- | --- | --- | --- | --- | --- | --- |
| List | Fling | 0.063 | 0.365 | 1174 | 385 | 33 | 37 |
| List | Rest | 0.046 | 0.247 | 0 | 0 | 0 | 37 |
| Grid | Fling | 0.088 | 0.481 | 817 | 683 | 93 | 37 |
| Grid | Rest | 0.067 | 0.318 | 0 | 0 | 0 | 35 |

A change of the items costs only the items it touches. The methods `reload` and `replace` check only the ids they add against the set of ids that the collection holds. They rebind only their items, and leave the lines alone while the type of the item stays. The methods `insert`, `remove` and `move` arrange the lines again only from the first item they change. So appending a page to a list of a hundred thousand items costs the items of the page. The one part that grows with the item count is the shift of the Lua list itself, which `table.insert` makes the same way.

A frame at rest binds nothing, calls no binder and creates no cell. The engine tests check that it calls no Lua and that the collection allocates nothing in it. A frame of a fling binds only the items that enter the window. The rows that stay in view keep their layout and their paint, since the list draws them moved by its scroll, and every row moves by the same whole pixels of the screen, so a slow scroll stays smooth and the gaps between the rows never change. The cells stay bounded by the window, its `cacheAhead` and `cacheBehind` and the pools of the types. The components inside a cell measure and record their paint again when an item binds into the cell, and cost nothing more while it stays. So cells with few parts keep a fling cheapest.

### What a screen costs

The same benchmark measures the other parts of an interface that people notice: how soon a screen shows, how smooth it scrolls and how much memory its nodes take. It opens a settings screen of eight sections, each with a toggle, a slider, a combo box, a stepper and a segmented control. It also flings a list whose every row shows a [native view](native-views.md), on a platform that only counts the views, so the time is that of the engine alone.

| Row | What it measures |
| --- | --- |
| `settings, first complete frame, cold` | The time from making the settings screen to the first frame that shows it complete, as the first screen of the app, while the fonts and the caches of the engine are still empty. The splash screen gives way at this frame. |
| `settings, first complete frame, warm` | The same time when the screen opens again. |
| `settings, scroll` and `settings, rest` | The time of a frame while a finger flings the screen down and back up in turns, every 45 frames, and while nothing moves. |
| `native views, fling` and `native views, rest` | The time of a frame of a list of a hundred thousand rows with a native view each. Two lines under the rows tell how many views the engine made and how many times it placed one. |
| `table of 20 rows, scroll`, `table of 10000 rows, scroll` and the same rows of `tree` and of `rest` | The time of a frame while a finger flings a `table` or a `tree` inside a `scroll`, and while nothing moves. Both kinds draw only the rows near the view, so a long one costs what a short one costs, besides while a screen reader reads every row. |
| `screen of 50 nodes, call`, `screen of 5000 nodes, call` and the same rows of `frame after` and of `rest` | The time to replace the one child of a small node, of the frame that shows it and of a frame in which nothing changes. |
| `Plain node, made, heap bytes` | The heap memory of one empty `column` in a GUI that was made and never drew. |
| `Plain node, drawn, heap bytes` | The heap memory of the same node once it drew, with its style and its layout. |
| `Resolved style of a plain node, heap bytes` | The part of that memory that the resolved style takes. |

A screen shows sooner when it has fewer nodes, and a long screen of rows alike shows sooner as a collection, which makes only the rows in view.

### Data grids and tree tables

Two kinds build on the collection and add a header of columns above the rows, which the [tools guide](tools.md) explains. A [`dataGrid`](../lua-api/ui.md#uidatagridproperties) shows the list of the app, which it gives with `setItems` or `setPages` as it gives a collection its items, and a [`treeTable`](../lua-api/ui.md#uitreetableproperties) shows nested items that open and close. Every column names the field of an item that it shows with its `key`, so the app writes no template.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.dataGrid{id = 'scores', height = 640, columns = {
    {key = 'player', text = 'Player'},
    {key = 'points', text = 'Points', type = 'number', width = 140},
}})
gui:collection('scores'):setItems({{id = 'p1', player = 'Ada', points = 120}, {id = 'p2', player = 'Ben', points = 95}})
```

## Redraw only when something changes

A screen of forms, lists and pages looks the same in most of its frames, and drawing it again in every frame costs the GPU and the battery as much as a frame that scrolls. An app made of such screens sets `window.redraw` to `"onChange"` in `haylen.json`, and then updates and draws only the frames that something changed in, while the picture of the last one stays on the screen. A game keeps the default `"always"`, since its world moves in every frame, and a game can switch to `"onChange"` for its menus with [`window.setRedraw`](../lua-api/window.md#windowsetredrawvalue).

```json
{
    "window": {"redraw": "onChange"}
}
```

The UI keeps drawing while something of it moves, without any code of the app: an area that glides, springs back or snaps, a collection whose cells slide or fade, the knob of a toggle, a carousel that turns, a spinner, rich text with effects, a message that comes in, leaves or moves, and every transition and presentation of the [navigation](navigation.md). Input, timers, tweens, replies of the platform and of the network, assets that arrive and scene changes draw their frames too, and a couple of frames after each of them draw so the hover and the focus settle. A part that rests until a known moment draws only the frame of that moment: a caret that blinks, a tooltip that waits for its delay, a carousel that waits to turn and a message that waits for the end of its time, so an app that rests with a field open draws a few frames each second. So an app that moves its nodes with tweens and changes them from its handlers needs nothing more. Code that moves something by itself in an `update` hook asks for the frames it needs with [`window.requestRedraw`](../lua-api/window.md#windowrequestredrawoptions), and the [architecture guide](../core/architecture.md#redraw-on-change) lists every reason for a frame.

## Text entry

The text kinds `textField`, `secretField`, `textArea`, `filterField` and `numberField` let the player type. They edit through the native text input of the platform. So phones, tablets, TVs and mobile browsers open their on-screen keyboard. Every platform also brings what its own fields have, such as input methods for Japanese and Chinese, dictation, the emoji picker and paste. Autocorrection is off unless the field asks for it with `autocorrect`. The properties `keyboard`, `returnKey`, `autocorrect`, `autocapitalize` and `maxLength` choose the keyboard, as the [reference](../lua-api/ui.md#uitextfieldproperties) lists.

The native field stays hidden, and the field of the UI draws the text, the caret and the selection itself. The suggestions of the keyboard stay in the keyboard. A finger starts editing a field when it taps it, as on a phone, and the caret goes where the tap lifted. A finger that presses a field and drags scrolls the area around it instead. A finger that drags over the field being edited, or anywhere else, also scrolls the area, while the field keeps editing, since a finger selects no text by dragging. Only a tap outside the field ends the editing, and it presses what it tapped once the finger lifts. The mouse places the caret and selects text by dragging, as on desktops. A field that a key, a gamepad or the app opens selects its text, so the first letter replaces it. On a TV it opens with the caret after its text, as the fields of the system do there, so a letter joins the text. A finger held still on a word selects it and opens the edit menu with cut, copy, paste and select all, and so does a right click, at the pointer. The menu is the one of the system where the system has one, and the one of the UI elsewhere.

When the on-screen keyboard would cover the focused field, every mounted GUI moves up together until the field shows, and moves back when the keyboard closes. Every area that scrolls gains at its end the room that the keyboard covers of it, so what lies under the keyboard scrolls above it, as the [text input guide](text-input.md) explains. The GUIs hold their place while a press is down and until its release reaches the UI. So a tap on a send button next to the field still lands on the button, even when it ends the editing and closes the keyboard. The events `keyboardShown` and `keyboardHidden` of [`haylen.events`](../lua-api/events.md) tell the app where the keyboard is. The [text input guide](text-input.md) explains how each platform does all this.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 16,
    ui.formField{label = 'Email', ui.textField{placeholder = 'you@example.com', keyboard = 'email', returnKey = 'next'}},
    ui.formField{label = 'Password', ui.secretField{returnKey = 'go', onSubmit = function(event)
        print('Signing in.')
    end}},
    ui.formField{label = 'About you', ui.textArea{rows = 4, maxLength = 500}},
})
```

## Text and translations

Every text property takes a string, a number or a translation such as `{key = 'hud.day', arguments = {day = 3}}`. The UI resolves a translation through [`haylen.localization`](../lua-api/localization.md) every time it draws the text. So switching the language changes every mounted GUI at once, without building anything again. Plural forms pick their `zero`, `one` or `other` text from the `count` argument.

Once a GUI has drawn, a frame that draws what the frame before it drew allocates no memory. A literal text reaches the renderer without a copy. The texts that a frame makes, such as the bullets of a password field or a line shortened with an ellipsis, live in storage that the next frames reuse. A translation is the exception, since the catalog formats it again, with its arguments, every time the text draws.

Haylen Island wraps translations in a small helper, `widgets.text`, and its settings screen switches the language live through `localization.setLanguage`.

```lua
local ui = require('haylen.ui')

local widgets = {}

function widgets.text(key, arguments)
    return {key = key, arguments = arguments}
end

ui.mount(ui.column{
    ui.label{text = widgets.text('menu.best', {count = 12})},
    ui.button{text = widgets.text('menu.play'), variant = 'primary'},
})
```

Styled text goes in a [`richText`](../lua-api/ui.md#uirichtextproperties) node. It reads the BBCode markup of the [text guide](../graphics/text.md). The markup gives bold and italic, colors, outlines and shadows, lists and tables, and inline images and input prompt icons. It also gives links that the player can focus and activate, and animated effects with a typewriter reveal for dialogue.

```lua
local ui = require('haylen.ui')

ui.mount(ui.richText{id = 'npc', text = 'The [b]old sailor[/b] says: [i]"Mind the [color=#FF6A6A]crabs[/color]."[/i] [url=more]Ask more[/url]', revealSpeed = 30, onLink = function(event)
    print('The player asked for ' .. event.link .. '.')
end})
```

A dialogue sets the text of each line and `visibleCharacters = 0` in one call, as in `gui:set('npc', {text = line, visibleCharacters = 0})`. The `0` starts the reveal, so a character who says "No." twice reveals the second one too, although the text stays the same. The call `gui:set('npc', {visibleCharacters = -1})` shows the rest of the line at once.

## Complex scripts and right-to-left interfaces

Every component measures its text with the shaped layout of the font family of its role. It records the text into its draw list, which replays through the 2D renderer at its place in its pane and inside the clip around it, moved, scaled and tinted by the transforms around it. So labels, buttons, fields, lists, tables, tooltips, dialogs and rich text show Arabic, Hebrew, Persian, Urdu, Hindi, Thai and every other script that the fonts of the family cover. They join letters, build conjuncts, place marks and order mixed text in both directions, as the [text guide](../graphics/text.md#scripts-and-directions) describes. The UI caches layouts by text and style, so a label that stays the same shapes once.

Every paragraph of the UI reads in the direction of its first strong letter. So an Arabic label reads from the right and an English one from the left, in any interface. The direction of the layout is separate, and it is left to right unless the app changes it. The call `ui.setDirection('rightToLeft')` mirrors every GUI. Rows start from the right, check boxes put their box on the right and sliders fill from the right. The arrow keys move sliders the way they point. A node with `direction = 'rightToLeft'` or `'leftToRight'` sets the direction of its own subtree. The property `language` sets the language that its text is shaped for, which is otherwise the current language. The reference lists [everything that mirrors](../lua-api/ui.md#right-to-left-interfaces).

A language declares its direction in its catalog with `"@direction": "rightToLeft"`, as [`haylen.localization`](../lua-api/localization.md) describes. The call `ui.setDirection('auto')` makes the UI follow it. Then switching to Arabic or Hebrew mirrors every mounted GUI from the next frame, and switching back restores it. Apps opt in, because a game may prefer to keep its HUD in one layout whatever the language. Anchors and the sides `left` and `right` stay where they are, while the sides `start` and `end` of a padding, a margin or an inset follow the direction, as [logical sides](#logical-sides) explains. Images never flip.

```lua
local assets = require('haylen.assets')
local localization = require('haylen.localization')
local text = require('haylen.text')
local ui = require('haylen.ui')

text.addFontFamily('world', text.newFontFamily({regular = assets.font('fonts/body.ttf'), fallbacks = {assets.font('fonts/noto-sans-arabic-regular.ttf'), assets.font('fonts/noto-sans-devanagari-regular.ttf')}}))
local role = {font = 'world'}
ui.addTheme({name = 'world', fonts = {body = role, caption = role, button = role, heading = role, title = role}})
ui.setTheme('world')
ui.setDirection('auto')
localization.setLanguage('ar')
ui.mount(ui.card{
    ui.label{text = {key = 'menu.welcome'}},
    ui.row{ui.button{text = {key = 'menu.play'}, variant = 'primary'}, ui.button{text = {key = 'menu.quit'}}},
    ui.column{direction = 'leftToRight', ui.label{text = 'v1.4.2'}},
})
```

Text fields show complex scripts and right-to-left text the same way, and their caret moves over whole characters in the order they show, as the [text input guide](text-input.md#complex-scripts-and-right-to-left-text) explains.

## Pictures

Pictures, such as the `image` of `ui.image`, `ui.icon`, `ui.avatar` and list items, and the `icon` of buttons, are image files or SVG documents of the package. Prefer SVG for icons and illustrations. The UI rasterizes an SVG document on the job system for the pixels it covers on the screen, in steps a quarter of an octave apart. Until a new raster arrives, it draws with the nearest raster it has. So icons stay sharp on every density, at every UI scale and while they animate, from files of a few hundred bytes.

The color `currentColor` of an SVG document paints white, so the UI can tint it. The `color` of `ui.icon` tints an icon drawn with it. Toolbar and icon buttons tint it like their text, and the `iconColor` of a button tints it in every variant. The pictures of the items of lists, trees and menus take the color of the text of their item in every theme and state. So a line icon stays readable on a light theme and on a dark one. An item names another theme color with `iconColor`, or keeps the colors of a painted picture with `iconColor = false`.

A picture that no screen shows anymore stays in memory for the next screen that shows it, while such pictures fit a budget, `ImageLibrary::kSpareBudget` in `engine/include/haylen/ui/ImageLibrary.hpp`. Past the budget, the ones shown longest ago go first, and a low memory warning of the system takes them all. So an app that goes from screen to screen keeps the memory of the pictures in view and a bounded rest. An SVG document that changes during hot reload shows once the app restarts. The property `radius` of `ui.image` rounds the corners of a picture, such as a photo on a card.

An image made while the app runs, such as a minimap from a render target, takes a name that starts with `@` and holds no `/` through [`ui.addImage`](../lua-api/ui.md#uiaddimagename-source-options). Every picture of the UI then shows it like a file.

```lua
local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

ui.addImage('@minimap', graphics.newRenderTarget(240, 160))
ui.mount(ui.row{gap = 16,
    ui.icon{image = 'icons/heart.svg', size = 48, color = 'danger'},
    ui.image{image = 'ui/photo.jpg', width = 320, height = 200, fit = 'cover', radius = 16},
    ui.image{image = '@minimap', width = 240, height = 160},
    ui.button{text = 'Settings', icon = 'icons/gear.svg', iconColor = 'accentText'},
})
```

## Touch controls

The kinds [`touchStick`](../lua-api/ui.md#uitouchstickproperties) and [`touchButton`](../lua-api/ui.md#uitouchbuttonproperties) put on-screen controls in a GUI. They drive the virtual sticks and buttons that the [action map](../input/input.md#the-action-map) reads. A stick with `action = 'move'` feeds every action bound to `virtualStick:move`. A button with `action = 'attack'` feeds every action bound to `virtual:attack`. So gameplay code reads `input.vector('move')` and `input.pressed('attack')` the same way for keyboards, gamepads and touch.

- Each control follows its own finger, so a stick and several buttons work at the same time.
- A finger that lands on a control belongs to it until it lifts, as on the touch controls of every mobile game. It slides anywhere on the screen without reaching anything else: the app never sees it in `input.touches`, gestures or the mouse that fingers drive, and no other control takes it. So the thumb on a stick never turns the camera, while a second finger on the world still does.
- A stick reports a vector of length 0 to 1, without its dead zone. A stick with `mode = 'floating'` centers where the finger lands inside its area, and one with `mode = 'following'` also follows a finger that leaves its ring. So give them a generous `width` and `height`.
- With `touchOnly = true`, a control shows only while the last input came from a touch screen, as `input.lastDevice()` reports it. Keyboard and gamepad players never see it.
- A control that stops drawing lets go of what it held. The actions read the values of the controls at the start of the next frame.
- A `touchButton` also reports `press` and `release`, for feedback such as sounds. With `slideIn = true`, it also takes a finger that slides onto it, so a thumb that rolls from one button to the next types sequences the way action games read them.
- A `touchButton` that shows a picture alone takes an `accessibilityLabel`, the name that screen readers say, such as `Attack`.

The Haylen Island HUD puts a floating stick in a large area at the bottom left, and three buttons at the bottom right, all touch-only. They sit inside a row whose visibility follows the touch controls setting of the player. The buttons show the icons of the attack and the special move of the chosen class.

```lua
local input = require('haylen.input')
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

input.loadActions({actions = {
    {name = 'move', type = 'vector', bindings = {'virtualStick:move', 'stick:left'}},
    {name = 'attack', type = 'button', bindings = {'virtual:attack', 'key:j', 'button:south'}},
    {name = 'special', type = 'button', bindings = {'virtual:special', 'key:k', 'button:west'}},
    {name = 'interact', type = 'button', bindings = {'virtual:interact', 'key:e', 'button:north'}},
}})

ui.mount(ui.row{
    id = 'touch',
    align = 'stretch',
    visible = preferences.get('touch', true),
    ui.touchStick{action = 'move', radius = 140, mode = 'floating', touchOnly = true, width = 760, height = 420, align = 'end'},
    ui.spacer{grow = 1},
    ui.column{
        gap = 20,
        align = 'end',
        ui.row{
            gap = 24,
            ui.touchButton{action = 'interact', image = 'ui/log.png', accessibilityLabel = 'Feed the fire', size = 120, touchOnly = true},
            ui.touchButton{action = 'special', image = 'ui/special.png', accessibilityLabel = 'Special', size = 140, touchOnly = true},
        },
        ui.touchButton{action = 'attack', image = 'ui/attack.png', accessibilityLabel = 'Attack', size = 190, align = 'end', touchOnly = true},
    },
}, {placement = 'screen'})
```

The theme surfaces `stickBase`, `stickKnob`, `touchButton` and `touchButtonPressed` give the controls their art, and a `style` gives art to one control. Without them, the controls draw flat in the theme colors.

```lua
local ui = require('haylen.ui')

local art = {
    stickBase = {image = 'ui/stick-base.png', filter = 'linear'},
    stickKnob = {image = 'ui/stick-knob.png', filter = 'linear'},
}
ui.mount(ui.touchStick{action = 'move', mode = 'following', radius = 130, width = 600, height = 420, style = {surfaces = art}}, {placement = 'screen'})
```

## Scale and screen density

A GUI lays out in UI units, and the scale mode decides how big a UI unit is:

- In the default mode `'design'`, a UI unit is a design unit. The interface grows and shrinks with the screen like the rest of the app. That suits games drawn for one screen shape, and televisions.
- In the mode `'physical'`, a UI unit keeps the same physical size on every screen, from the density that the platform reports. So buttons and text are as large on a phone as on a desktop monitor. The shorter side of the visible area always holds at least 480 units. The room that the UI has then changes with the screen, and layouts that grow, wrap and fit their columns follow it.

Set the mode with `ui.setScaleMode('physical')`, or with `"ui": {"scaleMode": "physical"}` in `haylen.json`. The factor of `ui.setScale`, such as a size setting of the player, multiplies both modes. The function `ui.scale()` returns the factor, and `ui.scaling()` tells the design units and the points of the screen that a UI unit spans. The reference describes [the scale functions](../lua-api/ui.md#scale).

```lua
local preferences = require('haylen.preferences')
local system = require('haylen.system')
local ui = require('haylen.ui')

if system.info().deviceKind == 'phone' then
    ui.setScaleMode('physical')
end
ui.setScale(preferences.get('interfaceSize', 1))
```

## Smooth edges

Every curve of the components fades over one pixel of the screen, in both scale modes, at any scale factor, screen density and graphics API. The components draw their rounded surfaces, borders, focus rings, shadows, circles, rings, arcs, pills, check marks, arrows, crosses, lines, selections and carets as [shapes](../2d/graphics.md#shapes-and-smooth-edges) of the 2D renderer. The shader of a shape covers it exactly from the distance to its edge. So the shapes stay smooth however much the UI or the transform of a node scales them, and inside the image of a transition.

- A surface paints its fill and its border in one shape. So the border runs inside the same edge, follows its corners and meets the fill without a seam.
- The focus ring is the border of a shape, `focusGap` away from its control, with corners that are concentric to the corners of the control.
- The shadow of a floating surface is the shape of the surface, moved down by `shadowOffset` and blurred by `shadowSize`. It starts at half the `shadow` color along its edge and is almost gone `shadowSize` away from it. It draws only around the surface and never under it. So the shadow costs nothing under a large dialog, and a surface that fades in or lets what lies behind it through never shows its own shadow. A message floats lower than dialogs, windows and popups. So its shadow is smaller, nearer and lighter, and the messages of a stack never darken each other.
- The highlight of a selected, hovered or pressed row of a list or a collection inside a card or a panel rounds its corners to match. The corners that meet the corners of the card take the radius of the card less the space between them, and the other corners keep the radius of the rows.
- The draw list of each node replays through the 2D renderer where the pane it painted into stacks, inside the clip of the nodes around it. The focus of the GUIs and what accept presses live in the focus navigator. The shapes of neighboring controls merge into one draw call, and each frame keeps its replays in storage that later frames reuse, as [how the GUI paints](#how-the-gui-paints) explains.

The rounded pictures of the components, such as the portrait of an avatar, draw as shapes that the picture fills, so their corners fade over one pixel too. The nine-slice images of a [theme surface](#surfaces) keep the edges of their art, sampled with the `filter` that the surface asks for, such as `linear` for painted art. The test `GUI-031` of the test project shows every curved component and shape at the design and physical scales, next to the pixels of their edges magnified.

## Accessibility

The UI works with the accessibility features of each platform on its own. You add only what a component cannot know.

### Screen readers

The GUIs describe themselves to the screen readers of each platform. Every control, text and heading becomes an element with its role, label, value and state. The focus of the screen reader and the focus of the UI stay in step. Screen readers press and adjust controls through the same paths as the keyboard and gamepads: the control takes the focus, and then accept, or left or right to adjust it, goes down and up through the layers and the nodes from the focus out, before the GUIs lay out. So a control of a plugin hears it in `handleAction`, a layer that keeps the keys keeps it too, and a scene transition drops it as it drops a key. A row of a collection is one element whose descendants' labels merge into its own, so a screen reader reads and activates the row whole. The common properties `accessibilityLabel`, `accessibilityHint`, `accessibilityRole`, `accessibilityRoleDescription` and `accessibilityHidden` say what a kind cannot know, such as the name of an icon button or a role of its own, such as a gauge that behaves as a slider. The page of [`haylen.accessibility`](../lua-api/accessibility.md#screen-readers) lists what each kind says and where each platform reads it.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.button{icon = 'icons/bag.svg', variant = 'icon', accessibilityLabel = 'Inventory'},
    ui.button{icon = 'icons/map.svg', variant = 'icon', accessibilityLabel = 'Map', accessibilityHint = 'Shows the whole island'},
})
```

The tree reaches the platform in small updates. Each element keeps its id while its node lives, since the id comes from the handle of the node in its GUI and from the id that the node gives each of its parts, such as the options of a radio group. After the first tree, the platform receives only the elements that changed and the ids of the elements that went away. An area that scrolls, such as a `scroll` or a `collection`, clips the elements of its content and tells the screen reader how far it scrolled. Its content keeps its place inside the area, so a scroll changes one element, and the screen reader cuts the content to what the area shows.

A node that draws what it shows itself, such as a `playArea` of a game or a kind of the app that paints, has no nodes for screen readers to read. The app describes what it draws with [`gui:describeElements`](../lua-api/ui.md#guidescribeelementsid-elements), a list of elements with ids of its own, bounds in the content of the node, roles, labels, states and actions, which may change every frame. The UI compares the list with the one before, so the same pieces change nothing, and a screen reader that activates a piece reaches the node as its event `accessibilityAction`. In C++, `Gui::describeElements` and `Component::describeElements` take the same list as `ui::DrawnElements::Element` values.

```lua
local ui = require('haylen.ui')

local game = ui.mount(ui.column{ui.playArea{id = 'board', accessibilityLabel = 'Board', grow = 1, onAccessibilityAction = function(event)
    print('The screen reader asked "' .. event.action .. '" of ' .. event.element .. '.')
end}})

game:describeElements('board', {
    {id = 'rook', bounds = {x = 16, y = 16, width = 48, height = 48}, role = 'button', label = 'White rook', actions = {'activate'}},
    {id = 'knight', bounds = {x = 80, y = 16, width = 48, height = 48}, role = 'button', label = 'White knight', selected = true, actions = {'activate'}},
})
```

A C++ plugin whose part of the UI draws without nodes, such as a layer that draws a map, describes it with a `ui::AccessibilityProvider`. The layer grafts the elements of its provider under an element of its own in its `describeAccessibility`, and the screen reader reaches the provider with its actions on those elements.

```cpp
class MapProvider final : public haylen::ui::AccessibilityProvider {
  public:
    void describe(haylen::ui::AccessibilityTree& tree, const haylen::ui::Context& context) override {
        tree.addProvided(context, {.id = 1, .bounds = {120.0F, 120.0F, 40.0F, 40.0F}, .role = haylen::platform::AccessibilityElement::Role::Button, .label = "Harbor", .actions = haylen::platform::AccessibilityElement::Activate});
    }

    bool perform(std::uint64_t element, haylen::platform::AccessibilityElement::Action action) override {
        return element == 1 && action == haylen::platform::AccessibilityElement::Activate && sailToHarbor();
    }
};

void MapLayer::describeAccessibility(haylen::ui::AccessibilityTree& tree, const haylen::ui::Context& context) {
    tree.graft(context, provider, 1, area, haylen::platform::AccessibilityElement::Role::Group, "Map");
}
```

### Accessibility settings

The UI follows the [accessibility settings](../lua-api/accessibility.md) of the system without any code:

- While the system asks for higher contrast, the UI draws the high contrast theme that the chosen theme names. The engine ships `darkHighContrast` and `lightHighContrast`, with white or black text, borders of full contrast, and a yellow or deep blue focus ring.
- While the system asks for reduced transparency, the UI draws the colors `window`, `panel`, `raised`, `tooltip` and `glass` of the theme opaque. So panels, cards and dialogs of glass draw as plain surfaces, which show nothing behind them.
- While the system forces its own colors, such as a contrast theme of Windows or the forced colors of a browser, the UI draws every color role of the theme in one of those colors by the meaning of the role: surfaces in `canvas`, text and borders in `canvasText`, accents, selections and the focus in `highlight`, text on them in `highlightText`, links in `linkText` and disabled controls in `grayText`. A theme changes that mapping in its `forcedColors`, and a style block of the condition `forcedColors` changes a node. An app gives its own colors with [`ui.setForcedColors`](../lua-api/ui.md#uisetforcedcolorscolors), such as for a contrast mode of its own.
- The text scales with the text size of the system, along the curve of the system: iOS and Android grow small text more than large text, so every font role grows by its own factor, the body text by the factor that the system reports. The controls around the text grow with it. A node bounds the growth of its text and of the text inside it with `maxTextScale`, such as a title that would no longer fit at the largest sizes. That lasts until the app sets a scale of its own with [`ui.setTextScale`](../lua-api/ui.md#uisettextscalescale), such as from a setting of the player, which grows every font role by the same factor.

The function `ui.theme()` keeps returning the theme that the app chose. The function `ui.themeColor` and the other readers of the theme return what the UI draws.

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

-- The player may pick a size, or keep the size of the system.
ui.setTextScale(preferences.get('textScale'))
```

### From C++

The class `platform::Accessibility`, which `engine.getAccessibility()` returns, holds the settings and the tree.

| Member | Meaning |
| --- | --- |
| `getSettings()` | The settings, as `platform::AccessibilitySettings`. The class publishes `accessibilitySettingsChanged` when they change. Its `textCurve` is the `platform::TextCurve` of `scaleText`, whose `apply(family, points)` gives the size of text, and its `forcedColors` holds the `platform::SystemColors` of the forced colors, whose `get(role)` gives the color of a role, or nothing while they are off. |
| `getElements()`, `getFocused()` | The last tree of `platform::AccessibilityElement` records, and the id of the element with the focus. |
| `announce(text, interrupt)` | Says an announcement. |
| `perform(request)` | Queues an action of a screen reader, from any thread, as a `platform::Accessibility::Request` with the element, the action, the selection in characters and the text of `replaceText`. |
| `setTreeEnabled(enabled)` | Turns the building of the tree on or off. |

The platform reports the settings through the service `haylen.platform.SystemState` from any thread, and the engine reads the last report once per frame. The UI builds the tree in `ui::AccessibilityTree`. Components join it through `Component::describe`, and parts of components through `addPart`. A part that holds others, such as a menu around its items, wraps them in `beginGroup` and `endGroup`, so they become its children. A part that is one element whose descendants' labels merge into its own, such as a row of a collection, wraps them in `beginMerged` and `endMerged`, so the texts and the named pictures inside it make no elements of their own. A kind built on the collection core adds states to its cells through `Collection::describeCellAccessibility`. The engine hands the tree to the screen reader of the platform through the service `haylen.platform.Accessibility` of the [plugin contract](../reference/contract.md), whole once and then only the elements that changed and the ids of those that left, each with its bounds in the content of its parent, its live setting and the `TextRuns` of its text. The host of each platform hands its screen reader only those changes and places each element on the screen through its ancestors when the screen reader asks, so a window that moves sends only itself and its children follow it. The screen reader answers with the actions of `performAccessibility` of `haylen.platform.SystemState`. The hosts of Android and the web take the changes as little-endian records instead of a text format, with the start of each character in the UTF-16 units that Java and JavaScript count, and a host whose screen reader has no live regions says the changes of live elements as announcements.

```cpp
const haylen::platform::AccessibilitySettings& settings = engine.getAccessibility().getSettings();
if (settings.reducedMotion) {
    skipIntroAnimation();
}

const float titleSize = settings.textCurve.apply(haylen::platform::TextCurve::Family::Display, 34.0F);
if (settings.forcedColors) {
    drawBackground(settings.forcedColors->get(haylen::platform::SystemColors::Role::Canvas));
}
```

## Design guidelines

These guidelines keep the interfaces of Haylen apps calm and familiar. The defaults of the engine follow them, and so do the samples.

### Scroll bars only where they help

Most lists read naturally without a scroll bar. A finger, the wheel, the trackpad and the focus of the keyboard, gamepads and remotes scroll them, and the fades at their edges show that more content follows. So every area that scrolls shows no bar by default, and its content takes the whole area. Ask for a bar with `scrollbar = true` only where the position in the content matters to the person, such as a long document, a log or a code viewer. There the thumb tells how far they are and lets them jump to any place. A feed, a menu, a settings screen, a shelf of cards or a list of products scrolls without one. The popups of the controls and the body of a dialog never show a bar. The debug windows of the engine keep theirs, since they are tools with long lists.

```lua
local ui = require('haylen.ui')

local posts = {}
for index = 1, 50 do
    posts[index] = ui.card{ui.label{text = 'Post ' .. index}}
end

ui.mount(ui.row{gap = 24,
    -- A feed reads naturally without a bar.
    ui.scroll{grow = 1, height = 600, ui.column{gap = 12, children = posts}},
    -- A log is a place where the position matters.
    ui.textArea{id = 'log', grow = 1, rows = 20, scrollbar = true},
})
```

## Component catalog

The engine ships 82 component kinds, and `ui.kinds()` lists them. This table groups them by purpose, and each group links to its section of the reference.

| Purpose | Kinds |
| --- | --- |
| [Containers](../lua-api/ui.md#containers) | `column`, `row`, `grid`, `stack`, `scroll` (vertical or horizontal, with snapping), `card`, `panel`, `spacer`, `divider`, `tabs`, `accordion`, `carousel`, `form`, `formField`, `splitter`, `safeArea` |
| [Text](../lua-api/ui.md#text) | `label`, `richText` (markup with links, effects and a typewriter reveal), `pageHeader`, `sectionTitle`, `emptyState`, `alert` |
| [Buttons](../lua-api/ui.md#buttons) | `button` (variants `default`, `primary`, `destructive`, `toolbar`, `icon` and `link`), `imageButton`, `chip`, `menuButton`, `xrButton` |
| [Choices](../lua-api/ui.md#choices) | `checkbox`, `toggle`, `radioGroup`, `combo`, `segmentedControl` |
| [Inputs](../lua-api/ui.md#inputs) | `textField`, `secretField`, `textArea`, `textEditor`, `codeEditor` and `richTextEditor` (long texts, code and styled text, as the [text editor guide](text-editor.md) explains), `filterField`, `numberField`, `slider`, `rangeSlider`, `stepper`, `colorField`, `datePicker` and `timePicker` (a date or a time in the patterns, the calendar and the clock of the language), `keyCapture` |
| [Indicators](../lua-api/ui.md#indicators) | `badge`, `statusIndicator`, `busyIndicator`, `progress`, `circularProgress`, `chart` (lines, areas, bars, points and histograms of series of numbers), `icon`, `image`, `avatar` |
| [Native views](../lua-api/ui.md#native-views) | `nativeView` (a view of a plugin, such as a map or a web page, that the platform places where the node lies, as the [native views guide](native-views.md) explains) |
| [Lists and grids](../lua-api/ui.md#lists-and-grids) | `list` (with draggable rows), `tree`, `table`, `slotGrid`, `collection` (any number of items of several types, as [long lists](#long-lists) explains), `dataGrid` and `treeTable` (rows of values under a header of columns, as [data grids and tree tables](#data-grids-and-tree-tables) explains) |
| [Tools](../lua-api/ui.md#tools) | `timeline` (clips and keys along tracks of time under a playhead, as the [tools guide](tools.md#timelines) explains), `inspector` (the properties of an object in the editors of their types, with undo and redo, as the [tools guide](tools.md#inspectors) explains), `commandPalette` (a field that finds commands by a few of their letters and runs them, as the [tools guide](tools.md#command-palettes) explains) |
| [Media](../lua-api/ui.md#media) | `imageView` (an image to look at closely, with zoom, the pixel under the pointer and its channels), `soundView` (a sound file with its waveform that plays and seeks), `videoView` (a video file with its sound and a bar of controls), `modelView3d` (a 3D model that plays its animation and that the person turns and zooms), `filePreview` (any file of the package with the view of its asset type), as the [tools guide](tools.md#media-views) explains, and `runtimeView` (an app that runs inside the app, with the input of the player, as the [embedded apps guide](../platform/embedded-apps.md#showing-it-in-a-gui) explains) |
| [Settings](../lua-api/ui.md#settings) | `settingsForm`, `settingsRow`, `settingsActions` |
| [Overlays](../lua-api/ui.md#overlays) | `dialog`, `window`, `contextMenu` |
| [Touch controls](../lua-api/ui.md#touch-controls) | `touchStick`, `touchButton` |
| [Play areas](../lua-api/ui.md#play-areas) | `playArea` |

Games reach for a few kinds often:

- A `circularProgress` with `variant = 'cooldown'` shades an ability icon while it recharges.
- A `stepper` and a `segmentedControl` pick settings with left and right, the way console menus do.
- A `slotGrid` holds inventories and hotbars. It moves items between slots, draggable lists and other GUIs, with the pointer, and by carrying them with a gamepad or a remote.
- A `keyCapture` reads the next key, mouse button, gamepad button or stick for a controls screen, and returns a binding that the action map takes.
- A `window` floats a draggable panel over the game, and a `contextMenu` opens actions on a right click, a long press or `uiMenu`.

The Haylen Island screens use a small part of the catalog. The menu is the logo as an `image` over a column of buttons. The class selection screen uses a `pageHeader` with `banner = true`, `imageButton` portraits whose `tint` dims the classes that are not chosen, and `progress` bars for the stats. The settings sheet is a `panel` with a `settingsForm` of `settingsRow` nodes that hold sliders, a combo and toggles. The HUD uses panels, icons, labels, progress bars, an icon button and the touch controls, and shows its notices as toasts of `ui.showMessage`.

## A GUI of your own in Lua

An app can also draw a GUI of its own from Lua, every frame or retained, on the same APIs that the built-in UI uses:

- Drawing takes rectangles, circles, lines, polygons, meshes, nine-slices, textures and text from [`haylen.graphics2d`](../lua-api/graphics2d.md). Use `text.measure` of [`haylen.text`](../lua-api/text.md) to measure text, `pushClip` to keep a list inside its box, and render targets and shaders for masks and effects.
- Input takes the mouse, the fingers, the keys, typed characters and gamepads from [`haylen.input`](../lua-api/input.md). The function [`input.editText`](../lua-api/input.md#text-fields-of-the-app) edits a field through the native text input, with the on-screen keyboard and input method composition.
- The cursor comes from `window.setCursor`, the safe area from `viewport.safeRect` and the scale from `ui.scale`.

The test `GUI-027` of the test project is such a GUI. It has buttons, a check box, a slider that holds the pointer while it drags, a text field, a clipped scrolling list, and focus that keys, gamepads and remotes move.

## From C++

C++ code reaches the same system through `haylen::ui::Ui` (`haylen/ui/Ui.hpp`), the UI of the app, which the built-in plugin `haylen.ui` owns and provides as the source-only service `haylen.ui.Ui`, so `engine.getService<ui::Ui>()` returns it. The [architecture guide](../core/architecture.md) explains plugins, and the [Lua guide](../core/lua.md) explains the scripting model.

A plugin of any language reaches the GUIs, the themes and the navigation through the services `haylen.ui.Guis`, `haylen.ui.Themes` and `haylen.ui.Navigation` of the [plugin contract](../tools/contract.md), whose C++ clients are `haylen::ui::GuisClient`, `ThemesClient` and `NavigationClient`. A GUI mounts from a tree of nodes as a variant map, as a GUI file holds it, and its handle goes stale once it unmounts. The function `listen` hears the nodes of one GUI, and `listenAll` those of every GUI of the app, whoever mounted it, whose events carry a handle that every function of the service takes, so an analytics, a tutorial or a test tool follows the app without a call of it. The screens of a plugin show in stacks, tabs, splits and presentations of the navigation, as [the navigation guide](navigation.md#from-plugins) describes, the effects of its transitions join the navigation through `haylen.ui.NavigationEffects`, as [effects of transitions](navigation.md#effects-of-transitions) describes, the styles of its presentations through `haylen.ui.PresentationStyles`, as [styles of presentations](navigation.md#styles-of-presentations) describes, and the styles of its messages through `haylen.ui.MessageStyles`, as [messages](navigation.md#messages) describes. The [reference of the contract](../reference/contract.md) lists every function.

Four registries of the contract let a plugin of any language extend the UI with what it draws itself. Each entry leaves once the plugin removes it or its owner ends, and its handle then goes stale.

- `haylen.ui.ComponentKinds` adds a kind of nodes. The kind names a type that the plugin registered through `haylen.core.Types`, whose properties are the properties of the kind: a node reads them from its JSON or Lua table, `gui:get` writes them back, and tools such as tweens and the inspector write them through the type registry. Each node asks the plugin for an object of that type, and the plugin measures, arranges and paints it through the `haylen.ui.Painter` it receives. A color takes the forms of every color of the UI, an enum the name of a value and a vector a list of numbers. The `Description` of the kind names that type, how many children a node holds, the `parts` that the styles of the theme give a look, the `styleProperties` of the kind, colors and numbers that its styles set under `properties`, the style of the kind with its variants in the form of the component styles of a theme, and whether the focus reaches its nodes. The painter of a node draws the box of a part with `drawBox` and reads the text color of a part with `getTextColor` and the [style properties](styles.md#style-properties) of the node and its parts with `getStyleColor` and `getStyleNumber`, as the node resolves them in its states, and a change of their values paints the node again. It writes text in a font of the theme with `drawParagraph`, wrapped and aligned as the `paint` of a kind of a script does, and draws everything else, such as polygons, lines, paths, glass and pictures of its own, with `drawList`, which takes a list of `haylen.graphics2d.DrawLists2D`, whose texts take the family and the size that `getFont` tells. The node keeps that list, so a chart that the plugin records again shows without a new paint of the node, and in an app that draws only what changes the plugin asks for the frame through `haylen.core.Frames`. A kind with children measures and places them through the `haylen.ui.ComponentChildren` that `measure` and `arrange` receive, in the order of the tree, and a child that it leaves unplaced fills the content of the node. A kind whose description names a `haylen.ui.ComponentControl` is a control: its nodes take the pointer, hear the keys and the navigation actions while they hold the focus, report the states of `NodeState` that the kind decides, such as `checked`, which pick the styles of their parts with the hover, the press and the focus that the UI sets, and describe themselves to screen readers, whose actions reach them through the focus as a keyboard does. The kind names in `events` what its nodes tell the app, such as `change`, and `emit` of the registry reports such an event with the object of the node and a map of its fields, so the handler `onChange` of a script, `ui.on` and the listeners of `haylen.ui.Guis` hear a knob of a plugin as they hear a slider of the engine. The node lays out and paints again as it reports an event, and the properties that `playerProperties` names, such as the `value` of a knob, reach the model that the node binds and the item of its cell first. A description with `replaces` makes the kind build every node of the name of a built-in kind, such as `gauge` or `button`, until it leaves, when the built-in kind builds them again. Keep the kind and its control as members of the object of your plugin and never free them when the plugin stops, because the plugin stops before the UI, and the nodes use their kind until the last one is destroyed, at the latest when the UI stops, which ends every GUI that still lives.
- `haylen.ui.Layers` adds a layer above or below the GUIs by its order. The layer hears the pointer, the keys and the navigation actions that the layers above it leave and paints through a `haylen.ui.Painter` in its turn. A layer that only paints writes `draw` alone, and the input passes through it.
- `haylen.ui.TextInputSessions` edits a field that a plugin draws itself through the native text input of the platform, one session at a time, as [the text input guide](text-input.md#from-c) describes.
- `haylen.ui.AccessibilityProviders` adds what screen readers read for what a plugin draws without nodes, such as a game in a play area. The tree grafts the elements of the provider under a group with its label, and the actions of screen readers on them reach the provider by the ids it gave them.

<!-- example
class DialKind;
class DialControl;
void example(haylen::core::Engine& engine, DialKind& dialKind, DialControl& dialControl, std::uint32_t dialType, HaylenOwner owner)
-->
```cpp
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/ComponentControlProvider.hpp"
#include "haylen/ui/ComponentKindProvider.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"

class DialKind final : public haylen::ui::ComponentKindProvider {
  public:
    HaylenInstance create(const haylen::ui::ComponentKindClient::Node&) override;
    void destroy(HaylenInstance node) noexcept override;
    haylen::math::Vec2 measure(HaylenInstance node, haylen::math::Vec2 available, haylen::ui::ComponentChildrenClient children) override;
    void arrange(HaylenInstance node, haylen::math::Rect2D bounds, haylen::ui::ComponentChildrenClient children) override;
    void paint(HaylenInstance node, haylen::ui::PainterClient painter, haylen::math::Rect2D bounds) override {
        painter.drawBox("track", bounds);
        painter.fillRect(bounds, 4.0F, painter.getStyleColor("", "needle"));
    }
};

class DialControl final : public haylen::ui::ComponentControlProvider {
  public:
    void handlePointer(HaylenInstance node, const haylen::ui::LayerClient::Pointer& event) override;
    bool handleKey(HaylenInstance node, const haylen::ui::LayerClient::Key& event) override;
    bool handleAction(HaylenInstance node, const haylen::ui::LayerClient::Action& event) override;
    std::uint32_t getStates(HaylenInstance node) override;
    bool describe(HaylenInstance node, haylen::ui::AccessibilityElementsClient elements) override;

  private:
    // Tells the app the value that the person turned the dial to.
    void tell(HaylenInstance node, double value) {
        kinds.emit(node, "change", haylen::core::Variant::fromMap({{"value", haylen::core::Variant::fromNumber(value)}}));
    }

    haylen::ui::ComponentKindsClient kinds;
};

const auto kinds = engine.getClient<haylen::ui::ComponentKindsClient>();
const std::array<HaylenString, 1> parts{haylen::core::ContractValues::toC(std::string_view("track"))};
const std::array<HaylenString, 1> events{haylen::core::ContractValues::toC(std::string_view("change"))};
const std::array<HaylenString, 1> turned{haylen::core::ContractValues::toC(std::string_view("value"))};
const haylen::core::Variant styleProperties = haylen::core::Variant::fromMap({{"needle", haylen::core::Variant::fromString("accent")}});
const HaylenHandle dial = kinds.add("dial", {.type = dialType, .parts = parts, .styleProperties = styleProperties, .focusable = true, .control = dialControl.getClient(), .events = events, .playerProperties = turned}, dialKind.getClient(), owner);
```

The functions of `haylen.ui.Guis` take the words of the [`Gui`](../lua-api/ui.md#gui) of Lua. The functions `set`, `get`, `replaceChildren` and `command` change and read a node by its id, `show` and `hide` act on the whole GUI, and the command `focus` moves the focus. The function `listen` hears the events of one node or of every node of a GUI, each as one struct with the node, the name of the event and a map of its fields. The events arrive at the next update, after the GUI drew, so a listener changes the GUI, unmounts it or removes itself while it runs. A listener ends with its owner and with its GUI. It hears the nodes that `replaceChildren` puts in the place of others under the same id.

<!-- example
extern haylen::core::Engine& engine;
extern haylen::ui::GuisClient guis;
extern HaylenHandle panel;
struct SignInPanel {
    void open(const haylen::core::Variant& tree, HaylenOwner owner);
    void signIn();
};
-->
```cpp
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/GuisClient.hpp"

using haylen::core::Variant;
using haylen::ui::GuisClient;

void SignInPanel::open(const Variant& tree, HaylenOwner owner) {
    guis = engine.getClient<GuisClient>();
    panel = guis.mount(tree, {.placement = haylen::ui::Placement::Screen, .layer = 1, .owner = owner});
    guis.listen(panel, "signIn", "click", haylen::core::ContractCallback::make<GuisClient::Event>([this](const GuisClient::Event&) { signIn(); }), owner);
}

void SignInPanel::signIn() {
    const Variant name = guis.get(panel, "name", "text");
    guis.set(panel, "status", Variant::fromMap({{"text", Variant::fromString("Welcome, " + std::string(name.getString()))}}));
}
```

- GUIs: `createGui` builds a `haylen::ui::Gui` from JSON, and `mount` shows it and publishes `guiMounted` on the event bus of the engine. The method `unmount` publishes `guiUnmounted`. The plugin publishes every event of a GUI through its `events` signal as a `haylen::ui::NodeEvent`. When the UI stops, it ends every GUI, mounted or not and whoever still holds it, so each one loses its nodes, and every later call on it but `isEnded` throws `The UI has ended, so this GUI holds no nodes anymore.`.
- Themes: the plugin loads and switches themes, `haylen::ui::Theme` in `haylen/ui/Theme.hpp`. The plugin follows the families of `haylen::text::FontLibrary` and lays the GUIs out again when a name starts answering, another family covers it or its fonts reload.
- Components: `Ui::getComponents()` returns the `haylen::ui::ComponentRegistry`, where a C++ plugin registers its own component kinds once the UI started. A kind is a subclass of `haylen::ui::Component` that describes itself, runs its items through the `haylen::ui::Context` it receives and records what it paints through a `haylen::ui::Painter`, as [Properties and events in C++](#properties-and-events-in-c) and [how the GUI paints](#how-the-gui-paints) show. Lua then builds it with `ui.<kind>{...}`, like the built-in kinds. A kind whose nodes hold objects of a type of the type registry, such as the kinds of `haylen.ui.ComponentKinds`, joins through `ComponentRegistry::add` with a `ComponentRegistry::Kind`, which names the type and makes the nodes, and leaves when its connection or its owner ends, which frees its name for a kind that a module adds again as it reloads. A C++ kind of a plugin whose nodes need the services of the plugin joins through `ComponentRegistry::add<T>(kind, create, owner)`, whose function makes each node, until its connection or its owner ends, as the model view of the 3D graphics plugin does. A composite kind, whose `isComposite` answers `true`, makes the children of each node itself from its properties with `makeChildren`, which the GUI calls as it builds the node, as `gui:set` changes it and before it draws a node whose properties changed through their type, so a tree gives its node no children. The kinds of `ui.addComponent` are composite kinds. A kind that draws from data it gathers elsewhere, such as the function `paint` of a kind of `ui.addComponent`, keeps its drawings in a `haylen::ui::PaintList`, which takes shapes, texts, pictures, lines, polygons, the boxes of the parts of the node and clips in the coordinates of the content of the node and plays them into its `Painter` with the `ResolvedStyle` of the node, which the kinds of `ui.addComponent` do in `paintHighlight`, so a change of the boxes of their parts replays the list without Lua.
- Drawing: `Ui::getBackend()` returns the `haylen::ui::Backend`, which owns the pointer, the keys, the text editing, the scroll arbiter and the panes of the UI, for C++ code that draws into the panes. A `haylen::ui::Painter` records shapes, glass, boxes, polygons, texts, rich texts, pictures, nine-slices, draw lists, clips and fades into a `haylen::ui::DrawList`. The GUIs paint into the panes of `haylen::ui::Panes`: the GUIs of the app, the GUIs under a modal presentation, a sheet that is not modal, each popup, tooltip, message, floating window and flight of a shared element, and the GUIs of the debug tools. A pane stacks among the others, clips its paint to its area and takes the pointer there. The backend begins a pane with `Backend::beginPane`, and `Context::beginPane` does the same for a node whose overlay keeps its look whatever the transforms around it. The panes of the frame replay in their stacking order at the end of the frame, and the panes of a group replay with `Backend::renderPanes`, such as the GUIs of a view that leaves, which draw into the image of their view. The draws of a `haylen::ui::DrawList` are a [2D draw list](../2d/graphics.md#draw-lists), whose marks place the children of the node, its layers and the clips that replace the clips around them, and the `haylen::ui::DrawListPlayer` replays every list through the batch entry of the 2D renderer, `Renderer2D::drawList`. A component replays its own list with each frame it draws, and chrome that changes every frame, such as the surface of a popup, records into `Context::getFrameDrawList` and replays with `Context::play`. The method `Backend::inspect` returns what the lists of the frame draw in UI coordinates, for tests and tools.
- Layers: `Ui::addLayer` puts a `haylen::ui::Layer` of a plugin above or below the GUIs, and `Ui::getInputRouter()` returns the `haylen::ui::InputRouter` that hands the input to the layers, as [layers of the UI](../core/architecture.md#layers-of-the-ui) describes.
- Screen readers: `Ui::getAccessibilityProviders()` returns the `haylen::ui::AccessibilityProviders`, whose `add` grafts the elements of a `haylen::ui::AccessibilityProvider` at the root of the tree, after the layers, until its connection ends or its owner ends.
- Long lists: a `haylen::ui::Collection` node (`haylen/ui/Collection.hpp`) is what `Gui::getCollection(id)` finds. A C++ app gives it items through a `haylen::ui::CollectionSource`, such as the ready `haylen::ui::CollectionItems`. It binds cells with `Collection::setBinder` and a `haylen::ui::CollectionCell`, and the `layout` property of the collection places the items as a list, a grid or a staggered grid.
- Models: `Gui::setModel` binds a GUI to a `haylen::ui::Model` (`haylen/ui/Model.hpp`), whose fields are JSON values. The method `Model::set` changes a field and emits the signal `changed` with its name and its value, and the GUI gives the bound nodes the fields that changed before it draws, through `Model::getRevision`.
- Focus: `Ui::getFocus()` returns the `haylen::ui::FocusNavigator`, which tells which GUI and node hold the focus and whether the ring shows. `Gui::setSharedFocus` joins a GUI to the navigation space of the GUIs that share the focus. `Ui::getNavigationInput()` returns the `haylen::ui::NavigationInput` with the navigation actions. A C++ component makes an item a focus target with `FocusNavigator::addTarget` while it draws, and keeps a direction for itself by overriding `Component::usesFocusDirection`.
- Screen: the methods `core::Engine::setSafeAreaSimulation`, `setFoldSimulation` and `setBackLeavesApp` are the C++ side of the safe area simulation, the [fold simulation](../lua-api/window.md#folds-and-dual-screens) and the back button. The methods `setScaling` and `setDesignSize` change the mapping of design space that the UI lays out in, while the app runs.
- Anchors: `Gui::setAnchor` gives a GUI a `haylen::ui::GuiAnchor` (`haylen/ui/GuiAnchor.hpp`), whose `locate` returns the `GuiAnchor::Spot` of the GUI in each frame: whether it shows, its point and pivot, its scale, opacity and distance, whether it keeps to an area of the screen with an arrow, and the leader, a line with a dot from the GUI to a point of the screen. A plugin anchors GUIs to anything of its own, such as the bodies of a 2D world, by deriving from it, as `graphics3d::Anchor3D` does for 3D. The UI lays the GUI out through `haylen::ui::AnchoredLayout`. The Lua toolkit class `haylen::lua::GuiAnchorConverter` lets `gui:anchorTo` take the Lua type of the anchor: the binding of the type calls `GuiAnchorConverter::record<T>` on its metatable once it installs it.
- Text fields reach the platform through `haylen::platform::TextInput`, as the [text input guide](text-input.md#from-c) describes.

### Properties and events in C++

Every kind describes itself once with a static `describe(ui::KindBuilder<Kind>&)`: each property with the members that hold it, what a change of it invalidates, its range, its unit, its marks and the group and hint that tools show it with, the parts that a style names, the states of its own and the events it reports. The registry reads JSON and Lua tables through that description with the same messages, `Gui::getProperties` and `gui:get` write the current values back from it, and registering a kind registers its C++ type in the type registry of the engine, so the inspector shows the properties marked `inspect` and tweens animate the ones marked `animate` by their names. Each property of a kind takes the value of a new node of the kind as its default in the type registry, so a tool resets it and [`types.describe`](../lua-api/types.md#typesdescribename) shows it. Numbers, flags, texts, colors and names of a table go into the type registry, while lists, tables and texts with arguments, such as the `items` of a `list`, stay in the description of the kind alone.

<!-- example
#include "haylen/ui/Ui.hpp"
void example(haylen::ui::Ui& ui)
-->
```cpp
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"

class Gauge final : public haylen::ui::Component {
  public:
    // The level that the person dragged the gauge to.
    struct Changed {
        static constexpr std::string_view kName = "change";

        double level = 0.0;

        static void describe(haylen::core::TypeBuilder<Changed>& type) {
            type.name("GaugeChanged").category(haylen::core::TypeDescriptor::Category::Event).field<&Changed::level>("level");
        }
    };

    static void describe(haylen::ui::KindBuilder<Gauge>& builder) {
        builder.name("Gauge").parts({"track", "fill"}).event<Changed>();
        builder.property<&Gauge::level>("level", {.invalidation = haylen::ui::Invalidation::kPaint, .min = 0.0, .max = 1.0, .flags = {.animate = true, .inspect = true}, .player = true});
    }

  protected:
    haylen::math::Vec2 measureContent(haylen::ui::LayoutContext& layout, const haylen::ui::Constraints& constraints) override;
    void render(haylen::ui::Context& context, const haylen::math::Rect2D& bounds) override;
    void paint(haylen::ui::PaintContext& paintContext, haylen::ui::Painter& painter) override;

  private:
    double level = 0.0;
};

ui.getComponents().add<Gauge>("gauge");
```

A kind that checks its properties against each other, such as a minimum below a maximum, does it in `completeProperties`, which runs after every change of the GUI and after every write of a tool, so a tool that writes a value the node refuses gets the error of the GUI and the node keeps its earlier value. A property marked `player` is one that the person changes by using the node, which a collection cell writes back into the field of its item.

The events of a kind are C++ types nested in it, such as `Button::Clicked` and `Slider::Changed`, whose `kName` is the name that Lua hears. A node reports one with `context.emit(*this, Changed{.level = level})`, its GUI keeps it in a `ui::EventQueue` whose room the next frames reuse, and the plugin hands it out as a `ui::NodeEvent`, which `as<T>()` reads by its type. `Ui::on<T>` listens to one type, and a listener that does not know the C++ type reads the event by its registered name and fields through the type registry. A Lua handler or listener gets the table of the registered fields of the event with `id`, `name` and `gui`, and an event of a node inside a collection cell adds the `part` and the `cell` it came from.

```cpp
haylen::core::Connection changed = ui.on<Gauge::Changed>([](haylen::ui::Gui&, const haylen::ui::NodeEvent& event, const Gauge::Changed& value) {
    haylen::core::Log::info("The gauge {} moved to {}.", event.getId(), value.level);
});

// A listener that reads the events of the built-in kinds by their registered names and fields.
haylen::core::Connection selected = ui.events.connect([](haylen::ui::Gui&, const haylen::ui::NodeEvent& event) {
    if (event.getType().getName() == "CollectionSelected") {
        haylen::core::Log::info("The list {} selected an item.", event.getId());
    }
});
```
