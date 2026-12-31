# 📖 `haylen.ui`

The module `haylen.ui` builds the interface that players see, such as menus, HUDs, settings screens, dialogs and touch controls. You describe a tree of themed components, mount it once and then change its nodes by id. This page lists every component kind with its properties and events, and every function, type and error of the module. The [UI guide](../ui/ui.md) teaches how to build a GUI step by step.

```lua
local ui = require('haylen.ui')
```

A GUI is a tree of nodes. A node is a flat table with a `kind`, an optional `id`, its children and the properties of its kind. The function [`ui.mount`](#uimounttree-options) builds the tree, draws it over the app every frame and returns a [`Gui`](#gui). Sizes and positions are design units, the units of the design resolution in `haylen.json`. The metrics of the built-in themes suit the default design resolution of 1920 by 1080.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    enter = function(self)
        self.menu = ui.mount(ui.column{
            align = 'center',
            gap = 24,
            ui.label{text = 'Haylen Island', font = 'title'},
            ui.button{id = 'play', text = 'Play', variant = 'primary', onClick = function(event)
                event.gui:set('status', {text = 'Loading the island'})
            end},
            ui.label{id = 'status', text = ''},
        }, {owner = self})
    end,
})
```

## Functions

### Component kinds

Every kind is also a function of the module, so `ui.button{text = 'Play'}` builds a button node. The function [`ui.kinds()`](#uikinds) lists the 82 kinds. Every kind takes the [common properties](#common-properties) besides its own. Every kind reports [the events of every kind](#the-events-of-every-kind), and its section lists the events it adds. The app adds kinds of its own, built from other kinds, with [`ui.addComponent`](#uiaddcomponentkind-definition-options).

| Kind | Group | What it is |
| --- | --- | --- |
| [`accordion`](#uiaccordionproperties) | [Containers](#containers) | Sections under headers that open and close. |
| [`alert`](#uialertproperties) | [Text](#text) | A message box with a colored bar on its start edge. |
| [`avatar`](#uiavatarproperties) | [Indicators](#indicators) | A round picture of a player, or the initials of a name. |
| [`badge`](#uibadgeproperties) | [Indicators](#indicators) | A small pill with short text, such as a count. |
| [`busyIndicator`](#uibusyindicatorproperties) | [Indicators](#indicators) | A spinning ring that shows work in progress. |
| [`button`](#uibuttonproperties) | [Buttons](#buttons) | A button that reports `click`, in six looks. |
| [`card`](#uicardproperties) | [Containers](#containers) | A column on a raised surface with a border. |
| [`carousel`](#uicarouselproperties) | [Containers](#containers) | Pages shown one at a time that slide sideways. |
| [`chart`](#uichartproperties) | [Indicators](#indicators) | Lines, areas, bars, points and histograms of series of numbers, with axes, a legend, the values under the pointer and zoom. |
| [`checkbox`](#uicheckboxproperties) | [Choices](#choices) | A box with a check mark and a label. |
| [`chip`](#uichipproperties) | [Buttons](#buttons) | A small rounded tag that toggles, and can be removable. |
| [`circularProgress`](#uicircularprogressproperties) | [Indicators](#indicators) | A ring that fills, or the cooldown shade over a picture. |
| [`codeEditor`](#uicodeeditorproperties) | [Inputs](#inputs) | A `textEditor` for code, which colors the tokens of a language, indents, closes brackets, marks the bracket that matches and shows marks of lines in its gutter. |
| [`collection`](#uicollectionproperties) | [Lists and grids](#lists-and-grids) | Any number of items of several types, with recycled cells. |
| [`colorField`](#uicolorfieldproperties) | [Inputs](#inputs) | A color swatch that opens a color picker. |
| [`column`](#uicolumnproperties) | [Containers](#containers) | Children from top to bottom. |
| [`combo`](#uicomboproperties) | [Choices](#choices) | A field that opens a list of choices. |
| [`commandPalette`](#uicommandpaletteproperties) | [Tools](#tools) | A field that finds commands by a few of their letters and runs them. |
| [`contextMenu`](#uicontextmenuproperties) | [Overlays](#overlays) | A menu that opens over its child on a right click or a long press. |
| [`dataGrid`](#uidatagridproperties) | [Lists and grids](#lists-and-grids) | Rows of the list of the app under a header of columns that the person filters, sorts, resizes, moves, pins and edits, with recycled cells. |
| [`datePicker`](#uidatepickerproperties) | [Inputs](#inputs) | A field with a date that opens a calendar in the patterns of the language. |
| [`dialog`](#uidialogproperties) | [Overlays](#overlays) | The card of a dialog with a message and answer buttons. |
| [`divider`](#uidividerproperties) | [Containers](#containers) | A thin line between parts of a layout. |
| [`emptyState`](#uiemptystateproperties) | [Text](#text) | A placeholder for a view with nothing to show yet. |
| [`filePreview`](#uifilepreviewproperties) | [Media](#media) | A file of the package shown with the view of its asset type, such as an image, a sound, a video or a 3D model. |
| [`filterField`](#uifilterfieldproperties) | [Inputs](#inputs) | A search field with a clear button. |
| [`form`](#uiformproperties) | [Containers](#containers) | A column of fields that the system fills and keeps together, which reports `submit`. |
| [`formField`](#uiformfieldproperties) | [Containers](#containers) | A label above a control, with a help or error line. |
| [`grid`](#uigridproperties) | [Containers](#containers) | Children in cells of equal width. |
| [`icon`](#uiiconproperties) | [Indicators](#indicators) | A small square picture that a theme color can tint. |
| [`image`](#uiimageproperties) | [Indicators](#indicators) | A picture that fits its bounds. |
| [`imageView`](#uiimageviewproperties) | [Media](#media) | An image to look at closely, with zoom, a pinch, a drag that moves it, the pixel under the pointer with its color and its channels. |
| [`imageButton`](#uiimagebuttonproperties) | [Buttons](#buttons) | A picture that works as a button. |
| [`inspector`](#uiinspectorproperties) | [Tools](#tools) | The properties of an object in groups, each in the editor of its type, with undo and redo. |
| [`keyCapture`](#uikeycaptureproperties) | [Inputs](#inputs) | A field that records the next key or button as a binding. |
| [`label`](#uilabelproperties) | [Text](#text) | Text in one of the theme fonts. |
| [`list`](#uilistproperties) | [Lists and grids](#lists-and-grids) | Rows of items, which the player can also drag. |
| [`menuButton`](#uimenubuttonproperties) | [Buttons](#buttons) | A button that opens a menu. |
| [`modelView3d`](#uimodelview3dproperties) | [Media](#media) | A 3D model of the package that plays its animation and that the person turns and zooms. |
| [`nativeView`](#uinativeviewproperties) | [Native views](#native-views) | A view of a plugin, such as a map or a web page, that the platform places where the node lies. |
| [`numberField`](#uinumberfieldproperties) | [Inputs](#inputs) | A number with minus and plus buttons. |
| [`pageHeader`](#uipageheaderproperties) | [Text](#text) | A page title with a caption, on a banner if you want. |
| [`panel`](#uipanelproperties) | [Containers](#containers) | A column on the panel color, without a border. |
| [`playArea`](#uiplayareaproperties) | [Play areas](#play-areas) | The part of a screen where the game shows and takes the focus. |
| [`progress`](#uiprogressproperties) | [Indicators](#indicators) | A bar filled up to a value. |
| [`radioGroup`](#uiradiogroupproperties) | [Choices](#choices) | Options of which the player picks one. |
| [`rangeSlider`](#uirangesliderproperties) | [Inputs](#inputs) | A track with two knobs that pick a range. |
| [`richText`](#uirichtextproperties) | [Text](#text) | Text in markup, with links, effects and a typewriter reveal. |
| [`richTextEditor`](#uirichtexteditorproperties) | [Inputs](#inputs) | A `textEditor` for styled text, with bold, italic, underline, strike, colors, fonts, sizes, links and lists, commands for a toolbar and markup that reads and writes the styles. |
| [`row`](#uirowproperties) | [Containers](#containers) | Children from left to right, in lines that can wrap. |
| [`runtimeView`](#uiruntimeviewproperties) | [Media](#media) | An embedded app of [`haylen.embedded`](embedded.md), which hears the input of the player that lands on it and, while it has the focus, the keys and gamepads. |
| [`safeArea`](#uisafeareaproperties) | [Containers](#containers) | Keeps its child inside the safe area of the screen. |
| [`scroll`](#uiscrollproperties) | [Containers](#containers) | One child in an area that scrolls. |
| [`secretField`](#uisecretfieldproperties) | [Inputs](#inputs) | A text field that hides what the player types. |
| [`sectionTitle`](#uisectiontitleproperties) | [Text](#text) | A heading that starts a section. |
| [`segmentedControl`](#uisegmentedcontrolproperties) | [Choices](#choices) | Joined segments of which one is selected. |
| [`settingsActions`](#uisettingsactionsproperties) | [Settings](#settings) | A row of buttons at the end of a form. |
| [`settingsForm`](#uisettingsformproperties) | [Settings](#settings) | A column of settings rows and section titles. |
| [`settingsRow`](#uisettingsrowproperties) | [Settings](#settings) | A setting with its label on one side and its control on the other. |
| [`slider`](#uisliderproperties) | [Inputs](#inputs) | A track with a knob that picks a number. |
| [`slotGrid`](#uislotgridproperties) | [Lists and grids](#lists-and-grids) | Square slots of an inventory, a chest or a hotbar. |
| [`soundView`](#uisoundviewproperties) | [Media](#media) | A sound file with its waveform, a button that plays and pauses it and a playhead that the person moves. |
| [`spacer`](#uispacerproperties) | [Containers](#containers) | Empty room that pushes other nodes away. |
| [`splitter`](#uisplitterproperties) | [Containers](#containers) | Panes with a handle between each two, which collapse to the first pane on a narrow screen. |
| [`stack`](#uistackproperties) | [Containers](#containers) | Children on top of each other. |
| [`statusIndicator`](#uistatusindicatorproperties) | [Indicators](#indicators) | A colored dot with optional text. |
| [`stepper`](#uistepperproperties) | [Inputs](#inputs) | A value between two arrows that step it. |
| [`table`](#uitableproperties) | [Lists and grids](#lists-and-grids) | Rows of cells under a header. |
| [`tabs`](#uitabsproperties) | [Containers](#containers) | A strip of tabs over the child of the selected tab. |
| [`textArea`](#uitextareaproperties) | [Inputs](#inputs) | A text entry of several lines. |
| [`textEditor`](#uitexteditorproperties) | [Inputs](#inputs) | An editor of long documents with several carets, wrapping, line numbers and the state of each document. |
| [`textField`](#uitextfieldproperties) | [Inputs](#inputs) | A text entry of one line. |
| [`timePicker`](#uitimepickerproperties) | [Inputs](#inputs) | A field with a time that opens the hours and minutes of the clock of the language. |
| [`timeline`](#uitimelineproperties) | [Tools](#tools) | Clips and keys along tracks of time under a playhead. |
| [`toggle`](#uitoggleproperties) | [Choices](#choices) | A switch with a label. |
| [`touchButton`](#uitouchbuttonproperties) | [Touch controls](#touch-controls) | An on-screen button that drives a virtual button of the action map. |
| [`touchStick`](#uitouchstickproperties) | [Touch controls](#touch-controls) | An on-screen stick that drives a virtual stick of the action map. |
| [`tree`](#uitreeproperties) | [Lists and grids](#lists-and-grids) | Nested items that open and close. |
| [`treeTable`](#uitreetableproperties) | [Lists and grids](#lists-and-grids) | Nested items that open and close, in rows of values under a header of columns. |
| [`videoView`](#uivideoviewproperties) | [Media](#media) | A video file with its sound, a bar with a button that plays and pauses it and a track that moves its playhead. |
| [`window`](#uiwindowproperties) | [Overlays](#overlays) | A floating panel that the player drags by its title bar. |
| [`xrButton`](#uixrbuttonproperties) | [Buttons](#buttons) | A button that takes the person into XR and out of it. |

### Containers

Containers hold other nodes and place them. The [layout](#layout) section lists the properties every node takes, such as `grow`, `align` and `margin`.

#### ui.column(properties)

A column places its children from top to bottom, and it holds any number of them. Children with `grow` share the free height in proportion to their `grow`, each within its `minHeight` and `maxHeight`. The property `justify` places the children in the height they leave. Each child sits across the width by its own `align`, or by the `alignItems` of the column when it sets none. A stretched child stays within its `minWidth` and `maxWidth`. The `margin` of a child keeps space around it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gap` | number from 0 to 10000 | theme `itemSpacing` | The space between children. |
| `padding` | insets | `0` | The space between the edges and the children. |
| `justify` | string | `'start'` | Where the free space goes. The values `'start'`, `'center'` and `'end'` keep the children together at that place. The value `'spaceBetween'` puts the space between the children, `'spaceAround'` gives every child an equal share on both sides, and `'spaceEvenly'` makes every space equal, the ends included. Children start at the nearest whole unit. |
| `alignItems` | string | none | The `align` of every child that sets none: `'start'`, `'center'`, `'end'`, `'stretch'` or `'baseline'`, which lines up text in a row and works as `'start'` elsewhere. Without it, each kind keeps its own default. |
| `wrap` | boolean | `false` | Breaks the children into lines, as the wrapping of a row below explains. |
| `lineGap` | number from 0 to 10000 | `gap` | The space between lines. |
| `maxItemsPerLine` | whole number from 0 to 10000 | `0` | The most children that one line takes. With `0`, a line takes every child that fits. |
| `alignLines` | string | `'stretch'` | Where the lines go in the room the container has across them. The values `'start'`, `'center'` and `'end'` keep the lines together at that place, `'spaceBetween'` puts the room between the lines, `'spaceAround'` gives every line an equal share on both sides, and `'stretch'` shares the room among the lines, so children with `align = 'stretch'` fill it. |

With `wrap = true`, a column breaks its children into lines beside each other, from left to right, or from right to left in a [right-to-left](#right-to-left-interfaces) node. Each line takes the children that fit in the height of the column, its own `height` or `maxHeight` or the height its parent gives it, and is as wide as its widest child. A column without any of these heights keeps one line.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    padding = {24, 32},
    gap = 12,
    justify = 'center',
    ui.label{text = 'Wood 12'},
    ui.label{text = 'Stone 4'},
    ui.button{text = 'Build', align = 'end'},
})
```

#### ui.row(properties)

A row places its children from left to right, or from right to left in a [right-to-left](#right-to-left-interfaces) node. It takes the properties of `column`. Children with `grow` share the width that the others leave, so wide content never pushes the row past its bounds. Every other child takes the width of its content, up to the whole width of the row unless it has a `width` of its own. Children that need more than the row together, such as two controls side by side at a large text scale, run past its end, so give such a row `wrap = true`. Each child sits across the height by its `align`, which is `'center'` by default in a row.

With `align = 'baseline'`, or `alignItems = 'baseline'` on the row, the children line up by the first line of their text. The kinds that show text, such as labels, buttons, text fields, check boxes and badges, report where that line sits, and a column reports the line of its first child. A child without text puts its bottom edge on the line. A row that wraps lines up the children of each line on their own.

With `wrap = true`, the row breaks its children into lines below each other. Each line takes as many children as fit, up to `maxItemsPerLine`. A child that grows counts at its `minWidth`, and every other child at its natural width. A child wider than the row takes a line of its own. Every line is at least as tall as its tallest child. A line places its children by `justify` and shares its free width among its children that grow. So a child that grows moves to a new line only when its `minWidth` does not fit. The property `alignLines` places the lines in the height the row has beyond their own, and by default the lines share it, so children with `align = 'stretch'` fill it. Lines taller than the row are cut at its edges. The properties `wrap`, `lineGap`, `maxItemsPerLine` and `alignLines` are those of `column`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    align = 'start',
    padding = 16,
    gap = 16,
    ui.avatar{name = 'Ana Souza', size = 48},
    ui.label{text = 'Ana', grow = 1},
    ui.badge{text = 'Level 3', tone = 'accent'},
})

local tags = {}
for index, name in ipairs({'Wood', 'Stone', 'Rope', 'Fish', 'Berries', 'Shells'}) do
    tags[index] = ui.chip{text = name}
end
ui.mount(ui.row{wrap = true, lineGap = 8, maxItemsPerLine = 3, alignLines = 'center', width = 500, height = 300, children = tags})
```

#### ui.grid(properties)

A grid places its children in cells of equal width, and it holds any number of them. It fills each row before it starts the next one. Every row is as tall as its tallest child. Each child sits inside its cell by its `align` in both directions, or by the `alignItems` of the grid when it sets none. A stretched child fills its cell within its size bounds.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `columns` | integer from 1 to 64 | `2` | The number of cells in each row. With `minColumnWidth`, it is the most cells a row holds. |
| `minColumnWidth` | number from 0 to 10000 | `0` | Above zero, each row holds as many cells as fit at this width or wider. So the number of columns follows the width of the grid. |
| `gap` | number from 0 to 10000 | theme `itemSpacing` | The space between cells. |
| `rowGap` | number from 0 to 10000 | `gap` | The space between rows. |
| `padding` | insets | `0` | The space between the edges and the cells. |
| `alignItems` | string | none | The `align` of every child that sets none. |

```lua
local ui = require('haylen.ui')

local slots = {}
for index = 1, 8 do
    slots[index] = ui.card{ui.label{text = 'Slot ' .. index}}
end
ui.mount(ui.grid{columns = 4, gap = 8, padding = 16, children = slots})
ui.mount(ui.grid{minColumnWidth = 240, columns = 6, children = {ui.card{ui.label{text = 'Map'}}, ui.card{ui.label{text = 'Log'}}}})
```

#### ui.stack(properties)

A stack draws its children on top of each other, and later children draw above earlier ones unless their [`zIndex`](#common-properties) orders them otherwise. It holds any number of children. Each child sits by its own `align` in both directions, or by the `alignItems` of the stack when it sets none. The value `'stretch'` fills the whole stack within the size bounds of the child.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `padding` | insets | `0` | The space between the edges and the children. |
| `alignItems` | string | none | The `align` of every child that sets none. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{
    ui.image{image = 'ui/map.png', fit = 'cover', align = 'stretch'},
    ui.label{text = 'You are here', align = 'center', outline = '#FF000000'},
    ui.button{text = 'Close', align = 'end'},
}, {placement = 'screen'})
```

#### ui.scroll(properties)

A scroll shows one child in an area that scrolls up and down, or sideways. The mouse wheel and the trackpad scroll it, and on touch screens a finger drags the content. It shows no scroll bar unless it asks for one with `scrollbar`. The mouse does not drag the content, as in the pages of desktop platforms. A drag along the scrolling direction takes the finger from the control it started on, so a list of buttons still scrolls. When the finger lets go, the content flings on for a while. Past an end, the content stretches and then springs back. A gesture across the axis goes to the area around the scroll, as the [UI guide](../ui/ui.md#scrolling-with-wheels-and-trackpads) explains.

The focus scrolls to the focused control, and the directions of the keyboard, a gamepad or a remote [read what lies between the controls](#scrolling-with-the-focus). The command [`scrollTo`](#guicommandid-name-arguments) scrolls to an offset or to a node inside the scroll. A node or a focused control inside scrolls that sit in one another comes into view in each of them, so a row of a list inside a page shows on the screen even when the page hides the end of the list. A vertical scroll measures as tall as its content, so give it a `height` or a `maxHeight` to make it scroll. A horizontal scroll needs a `width`. With `scrollbar`, while the child is longer than the area, the [scroll bar](#scroll-bars) takes a lane of its own beside it, and a horizontal scroll adds that lane to its height. The content draws at the place of the scroll in the tree. So the nodes after it, such as an anchored sheet, cover it, and so do the GUIs of higher layers.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `scrollbar` | boolean | `false` | Shows a [scroll bar](#scroll-bars) while the child is longer than the area. Ask for it only where the position in the content matters, such as a long document or a log. Without it, the child takes the whole area. |
| `axis` | string | `'vertical'` | The value `'vertical'` or `'horizontal'`. A horizontal scroll lays the child out at its full width and scrolls it sideways, with a sideways trackpad gesture, Shift and the mouse wheel, or a finger. In a [right-to-left](#right-to-left-interfaces) node it starts at its right end. |
| `snap` | string | `'none'` | Where the content lands once the player lets go: `'item'` on the start of an item of the child, such as a card of a row, `'center'` with an item in the center and `'page'` on whole views. A release glides on to the place nearest to where its speed takes it, in one motion. A flick reaches at least the next item, and turns one page. |
| `scrollPhysics` | string | theme `scrollPhysics` | How the content flings and what it does past its ends: `'auto'`, `'bounce'`, `'stretch'` or `'clamp'`, as [scroll physics](#scroll-physics) describes. |
| `penScrolls` | boolean | `true` | Lets a pen that touches the screen scroll the area as a finger does. Set it to `false` for an area that holds something to draw on, so a pen there is [precise](#pens-in-the-ui). |
| `fill` | boolean | `false` | Stretches a child shorter than the area to the whole length of the area. So the children of a column inside it that grow share the room, like a page that fills the screen and scrolls once its content is longer. |

A scroll reports these events, besides the ones of every kind, to a handler that asks for them:

| Event | Values | When |
| --- | --- | --- |
| `scrollStart` | `offset` (number) | The content starts to move, under a finger, a wheel, a trackpad or by itself, such as for `scrollTo`. |
| `offsetChange` | `offset`, `maxOffset` (numbers) | The content moved, at most once per frame, also when the scroll bar or a script moves it at once. |
| `scrollEnd` | `offset` (number) | The content came to rest. |

The value `offset` is the way from the start of the content in UI units, `0` at the start and `maxOffset` at the end. While the content bounces past an end, the offset lies below `0` or above `maxOffset`. The event `scroll` is another one: it is the wheel over any node.

Across the other axis, the child stretches over the scroll within its size bounds, so a column with a `maxWidth` keeps that width on a wide screen. A child that sets its `align`, such as `'center'`, sits there instead. Some kinds fill the width they get elsewhere: `list`, `tree`, `table`, `accordion`, `carousel` and `splitter`. Inside a horizontal scroll they take the width of their content, and grids and splitters give each child its own width. An axis other than `'vertical'` or `'horizontal'` raises `The property "axis" of a "scroll" must be "vertical" or "horizontal".`.

```lua
local ui = require('haylen.ui')

local lines = {}
for index = 1, 40 do
    lines[index] = ui.label{text = 'Quest log entry ' .. index}
end
local log = ui.mount(ui.scroll{id = 'log', height = 600, ui.column{gap = 8, children = lines}})
lines[#lines + 1] = ui.label{id = 'latest', text = 'Quest complete'}
log:replaceChildren('log', {ui.column{gap = 8, children = lines}})
log:command('log', 'scrollTo', {node = 'latest', align = 'end'})
log:command('log', 'scrollTo', {offset = 0, animated = false})

-- A header that fades as the page scrolls under it.
ui.mount(ui.stack{ui.scroll{height = 600, ui.column{gap = 8, children = {ui.spacer{height = 1200}}}, onOffsetChange = function(event)
    event.gui:transform('header').opacity = 1 - math.max(0, math.min(event.offset / 120, 1))
end}, ui.pageHeader{id = 'header', title = 'Island', align = 'start'}})

local cards = {}
for index = 1, 8 do
    cards[index] = ui.card{width = 360, ui.label{text = 'Level ' .. index}}
end
ui.mount(ui.scroll{axis = 'horizontal', snap = 'item', width = 1200, height = 240, align = 'end', ui.row{gap = 24, children = cards}})
```

#### ui.card(properties)

A card is a column on a raised surface with a border. The theme `card` surface draws it when the theme has one. It takes the properties of `column`, and `glass = true` draws it on glass instead, as [glass surfaces](#glass-surfaces) describes. When its `padding` is zero, the theme `panelPadding` metric pads the content. The `padding` of a theme surface image always adds on top, so content clears thick frame borders. A card keeps the pointer from reaching the app behind it. It cuts the children of its flow at its edges, so tall content never draws over what lies around it, while an [absolute](#absolute-position) child, such as a badge, may hang over its corner. Put content that may run long in a `scroll`, so the player can reach all of it.

```lua
local ui = require('haylen.ui')

ui.mount(ui.card{
    align = 'center',
    width = 600,
    ui.sectionTitle{text = 'Crafting'},
    ui.label{text = 'Combine two items to make a new one.'},
})
```

#### ui.panel(properties)

A panel is a column on the `panel` color, without a border. The theme `panel` surface draws it when the theme has one. It takes the properties of `column` and pads its content like a card, and `glass = true` draws it on glass instead, as [glass surfaces](#glass-surfaces) describes. Like a card, it keeps the pointer from reaching the app and cuts its children at its edges.

```lua
local ui = require('haylen.ui')

ui.mount(ui.panel{
    align = 'end',
    width = 420,
    ui.label{text = 'Objectives'},
    ui.checkbox{text = 'Build a shelter'},
    ui.checkbox{text = 'Find water'},
}, {placement = 'screen'})
```

#### Glass surfaces

A `panel`, a `card` and a `dialog` with `glass = true` draw their surface as glass, which shows the app and the GUIs behind it blurred, as the [effects guide](../graphics/effects.md#glass) explains. The glass takes the corner radius `panelRadius`, the border of the surface, the color role `glass` as its tint and the metrics `glassBlur`, `glassSaturation`, `glassRim` and `glassRefraction` of the theme. A theme image of the surface does not draw on glass. While the system asks for reduced transparency, the glass color turns opaque, and the surface draws as a plain surface of that color.

```lua
local ui = require('haylen.ui')

ui.mount(ui.panel{
    glass = true,
    align = 'end',
    width = 520,
    ui.sectionTitle{text = 'Map'},
    ui.label{text = 'The world shows through this panel, blurred.'},
}, {placement = 'screen'})
```

#### ui.spacer(properties)

A spacer takes room and draws nothing. It has no properties of its own, so it uses `width`, `height` or `grow`. A spacer with `grow = 1` pushes the nodes after it to the far end of a row or a column.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.label{text = 'Score'},
    ui.spacer{grow = 1},
    ui.label{text = '1200'},
})
```

#### ui.divider(properties)

A divider draws a line through the middle of its bounds, as thick as the theme `borderWidth` metric. A vertical divider in a row needs a `height` or `align = 'stretch'`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `vertical` | boolean | `false` | Draws a vertical line instead of a horizontal one. |
| `color` | theme color | `'border'` | The color of the line. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.label{text = 'Audio'},
    ui.divider{},
    ui.row{
        ui.label{text = 'Left'},
        ui.divider{vertical = true, height = 40, color = 'borderStrong'},
        ui.label{text = 'Right'},
    },
})
```

#### ui.tabs(properties)

Tabs show a strip of tabs over the child of the selected tab. Give the node one child per item, in the order of the items. Only the child of the selected tab shows. Picking another tab reports `change`, with the item id as `selected`.

Tabs wider than their node scroll sideways with a finger, the wheel and a trackpad. The strip shows no bar and fades along each edge where more tabs follow. The selected tab and the tab with the focus glide into view, or jump there when the system reduces motion.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The tabs. Items use `id`, `text` and `enabled`. |
| `selected` | string | first item | The id of the selected tab. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.tabs{
    id = 'journal',
    items = {{id = 'quests', text = 'Quests'}, {id = 'map', text = 'Map'}},
    selected = 'quests',
    onChange = function(event)
        print('Switched ' .. event.id .. ' to ' .. event.selected .. '.')
    end,
    ui.label{text = 'Find the lighthouse'},
    ui.image{image = 'ui/map.png'},
})
```

#### ui.accordion(properties)

An accordion shows sections under headers that open and close. Give the node one child per item, in the order of the items. A click, a tap or accept on a header opens or closes its section. Opening a section closes the others, unless `multiple` is set. The headers take the focus.

Each change reports `toggle`, with the item id as `item` and the new state as `expanded`. When opening a section closes others, each closed section first reports `toggle` with `expanded` set to `false`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The sections. Items use `id`, `text` and `enabled`. |
| `expanded` | list of strings | none | The ids of the open sections. The player opens and closes sections afterwards, and setting it again replaces the open sections. |
| `multiple` | boolean | `false` | Lets several sections stay open. |

A value of `expanded` that is not a list of strings raises `The property "expanded" of an "accordion" must be a list of item ids.`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.accordion{
    width = 800,
    items = {{id = 'controls', text = 'Controls'}, {id = 'goals', text = 'Goals'}},
    expanded = {'controls'},
    onToggle = function(event)
        print(event.item .. ' is now ' .. (event.expanded and 'open' or 'closed') .. '.')
    end,
    ui.label{text = 'Move with the left stick and chop with the south button.'},
    ui.label{text = 'Survive ten nights on the island.'},
})
```

#### ui.carousel(properties)

A carousel shows pages one at a time that slide sideways, such as a tutorial or a level picker. Each child is one page. A quick flick or a drag past a fifth of the width changes the page, and so do the arrow buttons and the page dots. The arrows are round buttons of the theme, raised and bordered like the other buttons, and they draw above pages that fill the carousel. The page dots take the focus, and left and right turn the pages from there. The controls of the other pages stay out of navigation. A new page reports `change`, with the page number from 1 as `page`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `page` | integer from 1 to 1048576 | `1` | The page that shows. |
| `loop` | boolean | `false` | Goes on from the last page to the first, and back, as if the pages stood in a ring: the first page slides in after the last one. |
| `indicators` | boolean | `true` | Shows the page dots under the pages. Without them, the whole carousel takes the focus. |
| `arrows` | boolean | `true` | Shows the arrow buttons on the sides. |
| `interval` | number from 0 to 3600 | `0` | The seconds before the next page turns on its own, from the last page on to the first. The value `0` turns pages only when the player does. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.carousel{
    width = 1000,
    height = 520,
    align = 'center',
    interval = 6,
    onChange = function(event)
        print('Page ' .. event.page .. '.')
    end,
    ui.image{image = 'tutorial/move.png'},
    ui.image{image = 'tutorial/chop.png'},
    ui.image{image = 'tutorial/build.png'},
})
```

#### ui.formField(properties)

A form field shows a label above one child control, and a help line or an error line under it. The error replaces the help and uses the `dangerText` color. Screen readers read the control by the label of the field, and a button also by its own text after it, unless the control has an `accessibilityLabel` of its own.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `label` | text | none | The text above the control. |
| `help` | text | none | A hint under the control. |
| `error` | text | none | An error under the control, shown instead of `help`. |
| `required` | boolean | `false` | Adds ` *` to the label. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.formField{
    id = 'nameField',
    label = 'Name',
    help = 'Shown on the leaderboard',
    required = true,
    ui.textField{placeholder = 'Your name', onChange = function(event)
        event.gui:set('nameField', {error = #event.value < 3 and 'Too short' or ''})
    end},
})
```

#### ui.form(properties)

A form is a column of fields that belong together, such as the fields of a sign in or of an address. The system fills the fields of a form together from its password and autofill services, by the `contentType` of each field. When the person submits a field of the form, with Enter or the return key of the on-screen keyboard, the form reports `submit`, and the system offers to keep what the fields hold, such as a new password. A form takes the properties of a [`column`](#uicolumnproperties).

```lua
local ui = require('haylen.ui')

ui.mount(ui.form{
    gap = 12,
    onSubmit = function(event) print('Signing in.') end,
    ui.textField{id = 'user', placeholder = 'Email', keyboard = 'email', contentType = 'username', returnKey = 'next'},
    ui.secretField{id = 'password', placeholder = 'Password', contentType = 'password', returnKey = 'go'},
})
```

#### ui.splitter(properties)

A splitter shows panes beside each other, or one above the other, with a handle between each two panes. Each child is a pane. The person drags a handle with the mouse or a finger. On a phone or a tablet the area that takes the finger spans at least the theme `controlHeight` across the handle, whatever the drawn line, and elsewhere it is the gap between the panes. Releasing a handle reports `resize` with the new `sizes`. A handle takes the focus, and `autofocus` and the command `focus` of the splitter give it to its first handle. The arrows along the axis move it by a twentieth of the room, each step reporting `resize`, and the arrows across the axis give the focus to the handle before or after it.

Each pane takes its share of the room that the handles leave. The shares are weights, so `{1, 2, 1}` and `{0.25, 0.5, 0.25}` split the room alike. A pane past the end of `sizes` weighs as much as the average of the list, and without `sizes` every pane weighs the same. A pane never gets less than its minimum size while the room holds every minimum, and a room too small for them shrinks the panes by their minimum sizes alike. A move of a handle changes only the two panes beside it. Each pane cuts what it draws at its edges, so content wider than its pane never covers the next one.

Without a `height`, a side-by-side splitter is as tall as its tallest pane at its share of the width, and a stacked splitter is as tall as its panes together.

A splitter narrower than `collapse` shows its first pane alone, over its whole area, without handles. It reports `collapse` with `collapsed = true` in the frame its width crosses the value and changes its panes in the next frame, and it reports `collapsed = false` the same way when it grows again. The navigation moves between the screens of the panes: hand `collapsed` to a [split of the navigation](../ui/navigation.md#a-list-and-its-detail) whose areas are the panes, and its detail screens move onto the stack of the first pane in the same frame the other panes hide, with the slide and the system back of one stack.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sizes` | list of numbers from 0 | every pane alike | The share of each pane. A move of a handle sets it to the shares that the person chose, which add up to 1. A pane without a minimum size that the person closes takes 0. |
| `minSizes` | list of numbers from 0 | the `minWidth` or `minHeight` of each pane | The smallest length of each pane along the axis, in UI units. |
| `axis` | `'horizontal'` or `'vertical'` | `'horizontal'` | Places the panes side by side, or stacks them. |
| `collapse` | number | none | The width under which the splitter shows its first pane alone, in UI units. |
| `handle` | `'line'` or `'grip'` | `'line'` | Draws each handle as a line, or as a line with a grip in its middle that shows a finger where to drag. |

| Event | Fields | When |
| --- | --- | --- |
| `resize` | `sizes` | The person released a handle, or an arrow moved one. |
| `collapse` | `collapsed` | The width crossed `collapse`, and the panes change in the next frame. |

The part `handle` paints the line and the grip of every handle, with the theme `borderStrong` color, and the `accent` color while the person drags one.

```lua
local ui = require('haylen.ui')

local split
local frame = ui.mount(ui.splitter{
    id = 'panes',
    sizes = {1, 3},
    minSizes = {180, 240},
    collapse = 600,
    handle = 'grip',
    onResize = function(event)
        print(string.format('The list takes %d%% of the width.', math.floor(event.sizes[1] * 100 + 0.5)))
    end,
    onCollapse = function(event)
        split.collapsed = event.collapsed
    end,
    ui.column{id = 'list'},
    ui.column{id = 'detail'},
})

split = ui.newNavigationSplit{
    primary = {gui = frame, id = 'list'},
    detail = {gui = frame, id = 'detail'},
    root = Inbox(),
    collapsed = false,
}
```

#### ui.safeArea(properties)

A safe area keeps its one child inside the safe area of the screen, the part that notches and system bars leave free. The child fills the part of the safe area that the node covers. Use it in a GUI mounted with `placement = 'screen'`, which paints a background to the edges but holds controls that a notch must not hide. It has no properties of its own.

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{
    ui.image{image = 'ui/title.png', fit = 'cover', align = 'stretch'},
    ui.safeArea{ui.column{justify = 'end', ui.button{text = 'Start', align = 'end'}}},
}, {placement = 'screen'})
```

### Text

Text kinds show words in the fonts of the theme. Every text property takes a [text value](#value-types): a string, a number or a translation.

#### ui.label(properties)

A label shows text in one of the theme fonts.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The text. |
| `font` | string | `'body'` | The font role: `'body'`, `'caption'`, `'button'`, `'heading'`, `'title'` or `'monospace'`. |
| `color` | theme color | `'text'` | The color of the text. |
| `textAlign` | string | `'start'` | The value `'start'`, `'center'` or `'end'` inside the bounds of the label. Start is the left of a left-to-right UI and the right of a right-to-left one. |
| `wrap` | boolean | `true` | Wraps long text onto more lines. Without wrapping, every line of the text stays on its own line, each one ended by a line break. A line that does not fit ends with an ellipsis, and the block of lines sits in the middle of the height of the label. |
| `outline` | color | none | Draws an outline of this color around the letters. |
| `outlineWidth` | number from 0 to 16 | `2` | The thickness of the outline. |
| `gradient` | table | none | Fills the letters with colors that blend across each line, multiplied by `color`: `colors`, a list of 1 to 4 colors spread evenly, or `stops`, a list of 1 to 4 pairs of an offset from 0 to 1 and a color in increasing order, and `angle`, the direction in radians, from the top down by default, as [gradient text](../graphics/text.md#gradient-text) explains. |
| `minScale` | number from 0.25 to 1 | `1` | A text that does not fit draws smaller, down to this share of its font size. So a long translation still shows whole in a fixed space. Wrapped text shrinks until its lines fit the height of the label. Text without wrapping shrinks until it fits the width, and ends with an ellipsis when it still does not fit. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.label{text = 'Chapter 1', font = 'title', color = 'accentText'},
    ui.label{text = {key = 'story.intro'}, textAlign = 'center'},
    ui.label{text = 'A very long hint that stays on one line', wrap = false, width = 300},
    ui.label{text = 'A title that shrinks to fit', wrap = false, width = 200, minScale = 0.6},
    ui.label{text = 'A long story that shrinks until all of its lines fit the box', width = 300, height = 90, minScale = 0.5},
    ui.label{text = 'Over the sea', outline = '#FF000000', outlineWidth = 3},
    ui.label{text = 'Level up', font = 'title', gradient = {colors = {'#FFB8F28C', '#FF2E9E4F'}}},
})
```

#### ui.richText(properties)

Rich text shows text written in the BBCode markup of the [text guide](../graphics/text.md#markup). The markup gives bold, italic, colors, outlines, shadows, glows, lists, rules, tables, inline images and icons, links, hints, animated effects and a typewriter reveal. The 2D renderer draws the text inside the clip of the UI, from the font family of its theme font role. So a family of the font library that the role names, which [`text.addFontFamily`](#fonts) adds, gives it real bold and italic faces and fallback fonts.

The tags `[font=name]` name the families of the font library, which `text.addFontFamily` adds. The tags `[img=path]` load images through the UI, like `ui.image`. The tags `[icon=name]` show the icons that `text.addIcon` adds. Links are items that the pointer, the keyboard and gamepads focus and activate, and hints show as tooltips. The [transforms](#uitransform) of the node and of the nodes around it scale, fade and tint its text like the rest of the UI.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The markup. Markup that breaks its form, such as `[b]` without its end, a name that is no tag and no effect or a font that does not exist, shows as the text that it is, with its brackets, and the log says what is wrong. So a message of another player never stops the app. [`text.escapeRichText`](text.md#textescaperichtexttext) keeps its valid tags from working too. |
| `font` | string | `'body'` | The font role: `'body'`, `'caption'`, `'button'`, `'heading'`, `'title'` or `'monospace'`. |
| `color` | theme color | `'text'` | The color of text without a `[color]` tag. |
| `textAlign` | string | `'start'` | The alignment of paragraphs without their own: `'start'`, `'end'`, `'left'`, `'center'`, `'right'` or `'fill'`. Start and end follow the direction of the UI, while left and right name fixed sides. Every paragraph reads in the direction of its first strong letter, unless its markup sets `[p dir]`. |
| `wrap` | boolean | `true` | Wraps the paragraphs at the width of the node. Without wrapping, the text keeps its natural width and aligns as one block. |
| `revealSpeed` | number | `0` | The characters per second of the typewriter reveal. The reveal starts when the text first shows and again whenever the app gives another text, while the text that shows already changes nothing. A change of the theme, a color, a font or a size keeps the count that shows, a text of the catalog that comes in another language keeps its share, and a text that shows whole stays whole. The value `0` shows everything at once. |
| `visibleCharacters` | integer | `-1` | Setting it shows only the first characters, and the reveal goes on from there. So `0` starts the reveal again, also for the same text, and `-1` shows the rest at once. |

| Event | Values | When |
| --- | --- | --- |
| `link` | `link` | The player clicked, tapped or activated a link with the focus, which every link takes once its first character shows. The value `link` is the payload of `[url=payload]`, or the text of `[url]text[/url]`. |
| `linkHover` | `link`, `hovered` | The pointer entered a link, with `hovered` set to `true`, or left it, with `hovered` set to `false`. A tap enters the link before `link` and leaves it after. |

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')
local ui = require('haylen.ui')

text.addIcon('confirm', assets.texture('ui/confirm.png'))

ui.mount(ui.column{padding = 40, gap = 16,
    ui.richText{id = 'intro', text = '[b]Welcome![/b] Read the [url=rules]rules[/url] or [url=play]start playing[/url].\n[ul]Collect [color=gold]wood[/color]\nKeep the [wave]fire[/wave] burning[/ul]', revealSpeed = 40, onLink = function(event)
        print('Open ' .. event.link .. '.')
    end, onLinkHover = function(event)
        print(event.link, event.hovered)
    end},
    ui.richText{text = '[center]Press [icon=confirm] to continue[/center]', font = 'caption', textAlign = 'center'},
})
```

#### ui.pageHeader(properties)

A page header shows a page title in the title font, with an optional caption under it. With `banner`, it sits on the theme `banner` surface, such as a ribbon, or on the accent color.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `title` | text | none | The title. |
| `caption` | text | none | The text under the title. |
| `banner` | boolean | `false` | Draws the banner behind the text and writes the text in the `onAccent` color. |
| `textAlign` | string | `'start'` | The value `'start'`, `'center'` or `'end'`. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.pageHeader{title = 'Settings', caption = 'Tune the island', banner = true, textAlign = 'center'},
})
```

#### ui.sectionTitle(properties)

A section title is a heading in the heading font that starts a section.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The heading. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.sectionTitle{text = 'Audio'},
    ui.toggle{text = 'Music'},
})
```

#### ui.emptyState(properties)

An empty state is a placeholder for a view with nothing to show yet. It shows an optional picture, a title and a message, all centered. Its lines of text wrap at the theme `readingWidth`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | image | none | The picture above the title. |
| `imageSize` | number from 0 to 4096 | `128` | The width and height of the picture. |
| `title` | text | none | The title, in the heading font. |
| `message` | text | none | The message, in the `textMuted` color. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.emptyState{
    image = 'ui/empty-chest.png',
    title = 'Nothing here',
    message = 'Chop some trees to fill your inventory.',
})
```

#### ui.alert(properties)

An alert is a message box with a colored bar on its start edge.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tone` | tone | `'information'` | The colors of the bar, the background and the title. |
| `title` | text | none | The title, in the button font. |
| `message` | text | none | The message. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.alert{tone = 'warning', title = 'Careful', message = 'Night is coming.'})
```

### Buttons

Buttons answer a press. They all take the focus.

#### ui.button(properties)

A button reports `click` when the player presses it, with `clicks`, which counts the quick clicks in one place, so `event.clicks == 2` is a [double click](#long-presses-and-double-clicks). A label that does not fit inside the theme `controlPaddingX` of a narrow button keeps only the theme `contentSpacing` from its edges, so it stays on one line and the button keeps the height of a control. A label longer than that room wraps onto more lines, and the button grows taller to hold them, such as in a narrow panel.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The label of the button. |
| `icon` | image | none | A picture before the label, as large as the theme `iconSize` metric. |
| `iconColor` | theme color or `false` | none | The tint of the icon, such as `'text'` for an SVG icon drawn with `currentColor` on a light button. Without it, toolbar and icon buttons tint the icon like their label, and the other variants keep its colors. The value `false` keeps its colors in every variant. Any other value raises `The property "iconColor" of a "button" must name a theme color such as "accent" or "textMuted", or be "false".`. |
| `iconPlacement` | string | `'start'` | Where the icon stands: `'start'` before the label, or `'top'` above it. With `'top'`, the button is as tall as the icon and one line of text, like the buttons of a tab bar on a phone. |
| `justify` | string | `'center'` | Where the icon and the label sit across the button: `'start'`, `'center'` or `'end'`. At the start or the end, they keep the theme `controlPaddingX` from the edge, like the content of a search bar. |
| `variant` | string | none | The look of the button, from the table below. Any other variant draws the default look, which the theme can style under that name. |
| `checked` | boolean | `false` | Marks the button as active with the `selection` color, which suits toolbar toggles. |

| Variant | Look |
| --- | --- |
| `'default'` | A raised fill with a border, or the theme `button` surfaces. |
| `'primary'` | The accent fill, or the theme `buttonPrimary` surfaces. |
| `'destructive'` | The danger fill, or the theme `buttonDestructive` surfaces. |
| `'toolbar'` | No fill until hovered, with the icon tinted like the text. |
| `'icon'` | A square as tall as the theme `controlHeight` metric, with no fill until hovered. |
| `'link'` | Text only, in the `accentText` color, underlined while hovered. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.button{text = 'Play', variant = 'primary', onClick = function() print('Play.') end},
    ui.button{text = 'Delete save', variant = 'destructive'},
    ui.button{icon = 'ui/hammer.png', variant = 'toolbar', checked = true},
    ui.button{icon = 'ui/gear.png', variant = 'icon', tooltip = 'Settings'},
    ui.button{text = 'Credits', variant = 'link'},
})

ui.mount(ui.row{gap = 0,
    ui.button{text = 'Home', icon = 'ui/home.svg', iconPlacement = 'top', variant = 'toolbar', grow = 1},
    ui.button{text = 'Search', icon = 'ui/search.svg', iconPlacement = 'top', variant = 'toolbar', grow = 1},
}, {placement = 'safe'})

ui.mount(ui.button{text = 'Search dishes', icon = 'ui/search.svg', justify = 'start', width = 640})
```

#### ui.imageButton(properties)

An image button is a picture that works as a button. It can have pictures for hover and press, and text on top in the `onAccent` color. It measures as large as its picture times `scale`. Without a hover picture, it darkens while hovered. Without a pressed picture, it moves down a little while held. It reports `click` with `clicks`, as a button does.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | image | none | The normal picture. |
| `hoverImage` | image | none | The picture while hovered. |
| `pressedImage` | image | none | The picture while held. |
| `text` | text | none | Text drawn in the middle of the picture. |
| `scale` | number from 0 to 64 | `1` | The size of the button compared with the picture. |
| `tint` | color | `'#FFFFFFFF'` | A color multiplied with the pictures. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.imageButton{
    image = 'ui/wood-button.png',
    hoverImage = 'ui/wood-button-hover.png',
    pressedImage = 'ui/wood-button-pressed.png',
    text = 'Start',
    scale = 2,
    onClick = function() print('Start.') end,
})
```

#### ui.chip(properties)

A chip is a small tag that turns on and off when pressed, such as a filter. Its corners round by the theme `chipRadius`, which makes a pill by default. A change reports `change`, with `selected`. A removable chip has its own cross button, which reports `remove`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The label of the chip. |
| `selected` | boolean | `false` | Whether the chip is on. |
| `removable` | boolean | `false` | Adds the remove button. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.chip{id = 'wood', text = 'Wood', selected = true, onChange = function(event)
        print('The wood filter is ' .. tostring(event.selected) .. '.')
    end},
    ui.chip{id = 'stone', text = 'Stone', removable = true, onRemove = function(event)
        event.gui:set('stone', {visible = false})
    end},
})
```

#### ui.menuButton(properties)

A menu button opens a menu of items. Picking an item reports `select`, with the item id as `item`. It takes the properties of `button` except `checked`, plus `items`. Its menu opens and scrolls like the list of a [`combo`](#uicomboproperties).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The menu entries. Items use `id`, `text`, `caption`, `image`, `iconColor` and `enabled`. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.menuButton{
    text = 'File',
    items = {{id = 'save', text = 'Save'}, {id = 'load', text = 'Load', enabled = false}},
    onSelect = function(event)
        print('Picked ' .. event.item .. '.')
    end,
})
```

#### ui.xrButton(properties)

An XR button takes the person into a [session of XR](../xr/xr.md#entering-and-leaving) and out of it. It asks the device whether it runs the `mode`. Where it does not, the button says so in its label and turns off. A press opens the session at once, inside the press of the person, which a browser asks for, and a press while the session is open closes it. The label follows the session, also when the app or the system opens or ends it. The session belongs to the app, so it goes on once the GUI of the button closes, and the app finds it in [`xr.sessions`](xr.md#xrsessions). The button takes the properties of `button` besides its own, and the plugin `haylen.xr` brings it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'immersiveVr'` | The mode of the session, `'immersiveVr'` or `'immersiveAr'`. |
| `text` | text | `'Enter VR'` or `'Enter AR'` | The label while no session is open. |
| `exitText` | text | `'Exit VR'` or `'Exit AR'` | The label while the session is open. |
| `unsupportedText` | text | `'VR is not available'` or `'AR is not available'` | The label where the device does not run the mode. |
| `space` | string | `'local'` | The space of the session, as in [`xr.requestSessionAsync`](xr.md#xrrequestsessionasyncoptions). |
| `required` | list of strings | empty | The features of the runtime that the session needs. |
| `optional` | list of strings | empty | The features that the session uses where the runtime has them. |

It reports `enter` once the session of its mode opened and `exit` once it ended, whoever asked for it. A request that the device or the person refused reports `fail`, with the `code` and the `message` of [`xr.requestSessionAsync`](xr.md#xrrequestsessionasyncoptions).

```lua
local ui = require('haylen.ui')
local xr = require('haylen.xr')

ui.mount(ui.xrButton{
    space = 'localFloor',
    optional = {'handTracking'},
    onEnter = function() print('The headset shows ' .. #xr.sessions()[1].views .. ' views.') end,
    onExit = function() print('Welcome back.') end,
    onFail = function(event) print(event.code, event.message) end,
}, {placement = 'safe'})
```

### Choices

Choices let the player pick a value. They all take the focus.

#### ui.checkbox(properties)

A check box is a box with a check mark and a label. Pressing it flips `checked` and reports `change`, with `checked`. A label longer than the width of the check box wraps onto more lines like a `label`, centered beside the box.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The label after the box. |
| `checked` | boolean | `false` | Whether the box is checked. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.checkbox{text = 'Show hints', checked = true, onChange = function(event)
    print('Hints are ' .. tostring(event.checked) .. '.')
end})
```

#### ui.toggle(properties)

A toggle is a switch with a label, which wraps like the label of a check box. It takes the properties of `checkbox` and reports `change`, with `checked`.

When it is off, its track takes the theme `track` color, with the `knob` at its start. When it is on, the `accent` color covers the track, with the knob at its end. A change slides the knob across over the theme `transitionDuration`. Meanwhile, the color of the on state fades in or out over the whole track, so the track never moves or changes its shape. Like a button, the track and its on color take the `hover` color under the pointer and the `pressed` color while held. The knob also takes the `pressed` color while held. The theme `track`, `trackFill` and `knob` surfaces draw the toggle when the theme has them, with `trackFill` inside the padding of `track`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.toggle{text = 'Vibration', onChange = function(event)
    print('Vibration is ' .. tostring(event.checked) .. '.')
end})
```

#### ui.radioGroup(properties)

A radio group is a set of options of which the player picks one. The labels of a vertical group wrap at its width, like the label of a check box. Picking another option reports `change`, with the item id as `selected`. The focus goes to the selected option. The theme `radio` and `radioSelected` surfaces draw the marks when the theme has them.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The options. Items use `id`, `text` and `enabled`. |
| `selected` | string | none | The id of the picked option. |
| `horizontal` | boolean | `false` | Places the options in a row instead of a column. Options that have no room in the row go on in the next line. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.radioGroup{
    items = {{id = 'easy', text = 'Easy'}, {id = 'hard', text = 'Hard'}},
    selected = 'easy',
    horizontal = true,
    onChange = function(event)
        print('Difficulty ' .. event.selected .. '.')
    end,
})
```

#### ui.combo(properties)

A combo is a field that shows the selected item and opens a list of the others. Picking another item reports `change`, with the item id as `selected`. The list opens below the field. It opens above instead when the room below is too short for it and the room above is larger. It stays inside the screen, and a list taller than its room scrolls with the wheel, the trackpad, a finger and the focus, without a scroll bar, and fades out along the edges where more items continue. The menus of `menuButton` and `contextMenu` and the popups of `colorField`, `datePicker` and `timePicker` open and scroll the same way.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The choices. Items use `id`, `text` and `enabled`, and the list also shows their `caption`, `image` and `iconColor`. |
| `selected` | string | none | The id of the selected item. |
| `placeholder` | text | none | The text shown while no item is selected. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.combo{
    width = 400,
    items = {{id = 'en', text = 'English'}, {id = 'pt-BR', text = 'Português'}},
    placeholder = 'Language',
    onChange = function(event)
        print('Language ' .. event.selected .. '.')
    end,
})
```

#### ui.segmentedControl(properties)

A segmented control is a row of joined segments of which one is selected, such as a switch between views. A click or a tap picks a segment and reports `change`, with the item id as `selected`. It takes the focus as a whole. Left and right move the selection and skip disabled segments. Accept moves the selection to the next segment and starts over after the last one. Without a selection, accept picks the first segment that can be picked.

The segments fit their labels into the room they get, so every label shows whole:

- With enough room, the segments share the width equally, with the theme `tabPaddingX` on both sides of each label.
- With less room, each segment takes the width of its label, and the padding shrinks down to the theme `contentSpacing`.
- With less room still, the segments share the room in proportion to their labels, which draw smaller, down to three quarters of their font size.
- Below that, the labels wrap between their words onto more lines, and the control grows taller to hold them. Every segment keeps room for the longest word of its label, which draws smaller still when the longest words do not fit side by side. No word breaks.

The picked segment is a pill inside the track of the control, the theme `toggleKnobInset` inside its border as the knob of a switch sits inside its track, or inside the padding of the theme `segment` surface. Its corners round with the curve of the track inside that inset, so they stay concentric with the corners of the track and the pill never covers its rim.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The segments. Items use `id`, `text` and `enabled`. |
| `selected` | string | none | The id of the selected segment. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.segmentedControl{
    width = 600,
    items = {{id = 'daily', text = 'Daily'}, {id = 'weekly', text = 'Weekly'}, {id = 'all', text = 'All time'}},
    selected = 'daily',
    onChange = function(event)
        print('Leaderboard ' .. event.selected .. '.')
    end,
})
```

### Inputs

Inputs let the player type or set a value. They all take the focus. The text kinds, `textField`, `secretField`, `textArea`, `filterField` and `numberField`, edit through the native text input of each platform, as the [text input guide](../ui/text-input.md) describes.

#### ui.textField(properties)

A text field is a text entry of one line. Typing reports `change`, with the text as `value`. Enter, or the return key of the on-screen keyboard, reports `submit`, also with the text as `value`, unless its `returnKey` is `'next'`. A field that the app disables while the person edits it, such as while a form is on its way, keeps its text, lets the focus go and closes the on-screen keyboard.

The focused field edits through the native text input of the platform. On phones, tablets, TVs and mobile browsers it opens the on-screen keyboard. Everywhere it brings input methods, dictation and native paste, and autocorrection where the field asks for it. The keyboard options below choose that keyboard. While an input method composes text, as Japanese and Chinese input do, the field underlines the text in progress. When the on-screen keyboard would cover the focused field, the whole UI moves up until the field shows above it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | string | `''` | The text. The text the player typed stays when `set` changes other properties. |
| `placeholder` | text | none | A hint shown while the field is empty, where its text starts. The caret of the focused empty field stands before the hint, a theme `caretWidth` apart from it. |
| `maxLength` | integer from 0 to 1048576 | `0` | The largest length in characters, which are Unicode code points. The field cuts a longer text that the app sets as it cuts what the player types, and reports `change` with what it kept. The value `0` sets no limit. |
| `allowedCharacters` | string | `''` | The characters that the field takes, single ones and ranges, such as `'0-9'`, `'A-Z0-9'` or `'a-zà-ÿ '`. Capital and small letters are different characters. A dash at the start or the end stands for itself. An empty text takes every character. A `textArea` always takes line breaks. A range that runs backward, such as `'9-0'`, raises an error that names it. |
| `keyboard` | string | `'text'` | The on-screen keyboard: `'text'` for letters, `'number'` for digits, `'decimal'` for digits with a decimal separator, `'phone'` for a phone pad, and `'email'`, `'url'` or `'search'` for letters with the keys of addresses, links or searches. Text areas and secret fields have keyboards of their own. |
| `returnKey` | string | `'default'` | The label of the return key of the on-screen keyboard: `'default'`, `'done'`, `'go'`, `'next'`, `'search'` or `'send'`. With `'next'`, the return key, and Enter on every keyboard, move the editing to the next text field of its `form`, or to the next field outside every form, instead of reporting `submit`, and the last field of the form reports `submit`, which sends the form. |
| `autocorrect` | boolean | `false` | Whether the on-screen keyboard corrects spelling and offers suggestions in its bar. Inline predictions never show, and macOS never corrects a field, since the hidden native field would change text the user does not see. A field without autocorrection asks the keyboard for no suggestions, and some keyboards of Android, such as Gboard, still show their candidates, whose tap types into the field like any key. |
| `autocapitalize` | string | `'sentences'` for `'text'` and text areas, `'none'` otherwise | Which letters the keyboard capitalizes on its own: `'none'`, `'sentences'`, `'words'` or `'characters'`. |
| `contentType` | string | `'none'` | What the field holds, so the system offers to fill it from its password and autofill services, such as a saved password, a code that arrived in a message or the address of the person: `'none'`, `'username'`, `'password'`, `'newPassword'`, `'oneTimeCode'`, `'email'`, `'phone'`, `'name'`, `'givenName'`, `'familyName'`, `'streetAddress'`, `'postalCode'`, `'city'`, `'country'`, `'creditCardNumber'`, `'creditCardExpiration'`, `'creditCardSecurityCode'`, `'url'`. |

Escape brings back the text the field had when it took the focus, and lets the focus go. So does the escape key of a hardware keyboard on a phone. Closing the on-screen keyboard, or leaving the field, lets the focus go and keeps the text.

A field with `allowedCharacters` takes no other character, however it comes: typed, pasted, filled in or written by an input method. What it left out of what the person typed or pasted arrives as `refuse`, with those characters in order as `text`, so the app can say why nothing showed. The limit of `maxLength` counts only what is left. A `value` of the app loses the other characters too, and the field then reports `change` with what it kept, without a `refuse`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.textField{
        placeholder = 'Name your island',
        maxLength = 24,
        autocapitalize = 'words',
        returnKey = 'next',
        onChange = function(event) print('Typing ' .. event.value .. '.') end,
    },
    ui.textField{
        placeholder = 'Email',
        keyboard = 'email',
        returnKey = 'done',
        onSubmit = function(event) print('Email ' .. event.value .. '.') end,
    },
})
```

#### ui.secretField(properties)

A secret field is a `textField` that hides what the player types, for passwords and codes. It takes the properties and reports the events of `textField`, except `keyboard`. It always uses the password keyboard, which neither corrects nor capitalizes by default and keeps away input methods that compose text.

```lua
local ui = require('haylen.ui')

ui.mount(ui.secretField{placeholder = 'Password', returnKey = 'go', onSubmit = function(event)
    print('The password has ' .. #event.value .. ' bytes.')
end})
```

#### ui.textArea(properties)

A text area is a text entry of several lines. Enter, and the return key of the on-screen keyboard, start a new line. It takes the properties of `textField` except `keyboard`, plus `rows`. It reports `change` and never reports `submit`. It shows its `placeholder` while it is empty.

A line longer than the field wraps between its words onto the lines below, so the text never scrolls sideways. Text taller than the field scrolls with the wheel, the trackpad, a finger and the caret. A finger that drags the text scrolls it and does not start the editing. The lines fade out to transparent along the edges where more text continues, so the field shows through them. With `scrollbar`, a [scroll bar](#scroll-bars) shows inside the border of the field, from the frame after the text grew taller, and narrows the lines that wrap.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rows` | integer from 1 to 200 | `4` | The height in lines of text. |
| `scrollbar` | boolean | `false` | Shows a [scroll bar](#scroll-bars) while the text is taller than the field, for text whose position matters, such as a log or a long note. |
| `scrollPhysics` | string | theme `scrollPhysics` | The curve that the lines fling along, as [scroll physics](#scroll-physics) describes. The lines always stop at their ends. |
| `penScrolls` | boolean | `true` | Lets a pen that touches the screen scroll the text as a finger does. With `false`, a pen there is [precise](#pens-in-the-ui) and selects the text it drags over. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.textArea{rows = 6, value = 'Dear diary,\n', onChange = function(event)
    print('The diary has ' .. #event.value .. ' bytes.')
end})
```

#### ui.textEditor(properties)

A text editor edits a long document, such as code, a script or a log, as the [text editor guide](../ui/text-editor.md) explains. It lays out only the lines that show, so a document of any length opens and scrolls at once. The person edits with several carets, which every key and command moves and edits together, and one undo takes back what they all did. It types through the native text input of the platform, as `textField` does. Enter starts a new line, Tab types a tab, and Escape leaves only the main caret, or ends the editing with one caret.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `document` | string | `''` | The name of the document that shows, such as the path of a file. Another name keeps the text, the carets, the history and the scroll of the document that showed, and brings back the ones that the editor kept for the document it shows next, or starts that one empty. |
| `value` | string | `''` | The text of the document that shows. Setting it starts the history of the document again with the caret at its start. Reading it returns the whole text. |
| `wrap` | boolean | `true` | Wraps the lines at the width of the editor. With `false`, a long line runs past the editor, which scrolls sideways with the trackpad, a finger and the caret, and fades the lines out along the sides where they continue. |
| `lineNumbers` | boolean | `false` | Shows a gutter that numbers the lines, on the side where the lines start. |
| `readOnly` | boolean | `false` | Lets the person move the carets, select and copy, and type nothing. A read-only editor opens no on-screen keyboard. |
| `font` | string | `'body'` | The font of the theme that the text and the numbers take, such as `'monospace'` for code. |
| `rows` | integer from 1 to 1000 | `10` | The height in lines of text. |
| `scrollbar` | boolean | `false` | Shows a [scroll bar](#scroll-bars) while the document is taller than the editor. |
| `scrollPhysics` | string | theme `scrollPhysics` | The curve that the lines fling along, as [scroll physics](#scroll-physics) describes. The lines always stop at their ends. |
| `penScrolls` | boolean | `true` | Lets a pen that touches the screen scroll the lines as a finger does. |
| `undo` | table | `{pause = 0.5, limit = 200, memory = 8388608}` | How the history of each document keeps its steps: `pause`, the seconds within which typing joins one step, `limit`, the most steps that undo keeps, and `memory`, the bytes that they take. The oldest steps leave once the first of the two bounds is reached, as [`text.newBuffer`](text.md#textnewbuffertext-options) takes them. |
| `search` | table or `nil` | `nil` | What the editor finds: `query`, the text to find, with `matchCase`, `wholeWord` and `regex`, all `false` by default, as [`document:find`](text.md#documentfindquery-options) compares them. The editor marks every match in the background color of warnings, finds them again after every edit and reports `search`. A `query` that is empty, or `nil`, finds nothing. |

The keys of each system add a caret on the line above the first caret or below the last one: Command, Option and an arrow on Apple platforms, and Control, Alt and an arrow on the others. A click with Option on Apple platforms, or with Alt on the others, adds a caret where it lands. A drag with Shift and Option, or Shift and Alt, selects the rectangle between the press and the pointer, with one range on each line, where a tab reaches the next stop of four columns. The editor answers these commands of [`gui:command`](#guicommandid-name-arguments), which a toolbar of the app or a touch screen uses:

| Command | Arguments | What it does |
| --- | --- | --- |
| `'undo'` and `'redo'` | none | Step back and forth through the history of the document. |
| `'selectAll'` | none | Selects the whole document with one caret. |
| `'addCaretAbove'` and `'addCaretBelow'` | none | Add a caret on the line above the first caret or below the last one. |
| `'goToLine'` | `{line = number}` | Puts one caret at the start of the line, counted from 1, and scrolls to it. A number past the last line goes to the last line. |
| `'markSaved'` | none | Marks the text as the saved one, which `change` then reports. |
| `'findNext'` and `'findPrevious'` | none | Select the next match of `search` after the main range, or the one before it, going on from the other end of the document. |
| `'selectMatches'` | none | Selects every match of `search` with a range of its own. |
| `'replace'` | `{text = string}` | Replaces the match that the main range holds and selects the next one, or selects the next match when the main range holds none. With `regex`, `$&` stands for the match, `$1` to `$99` for its groups and `$$` for a dollar sign. |
| `'replaceAll'` | `{text = string}` | Replaces every match in one step of undo. |

| Event | Fields | When |
| --- | --- | --- |
| `change` | `saved` | The person changed the text. The field `saved` tells whether the text is the one that `markSaved` last marked, which an undo reaches again. The event carries no text, and `gui:get(id).value` reads it. |
| `search` | `count`, `error` | The search found its matches again, after `search` changed or an edit. The field `count` holds how many, at most 100000, and `error` the sentence that tells why a query finds nothing, such as `The search "(" is not a valid regular expression.`, or an empty string. A document longer than 64 KiB searches on the task pool, so its `search` arrives a few frames later. The commands that follow a query that is not a valid regular expression select and replace nothing. |

The editor paints the parts `surface`, `text`, `gutter` and `scrollbar`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.textEditor{id = 'code', document = 'main.lua', value = 'print("Hi")\n', lineNumbers = true, wrap = false, onChange = function(event)
    print(event.saved and 'Saved.' or 'Changed.')
end})
gui:command('code', 'goToLine', {line = 1})
```

#### ui.codeEditor(properties)

A code editor is a `textEditor` for code, as the [code editor section of the text editor guide](../ui/text-editor.md#code) explains. It takes every property, event and command of `textEditor`, with `lineNumbers` `true`, `wrap` `false`, `font` `'monospace'` and `direction` `'leftToRight'` by default, and adds these:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `codeLanguage` | string, table or `nil` | `nil` | The rules that highlight the code: `'lua'`, `'json'` or `'shader'` for the built-in rules, or a table of rules in the [format of rule files](../graphics/text.md#highlight-rules). Without one, the extension of `document` names the built-in rules, such as `main.lua`, and a document of another extension shows plain text. |
| `markers` | list of tables | `{}` | The marks of the lines, each `{line = number, kind = string}` with the line counted from 1 and the kind `'breakpoint'`, the default, `'bookmark'`, `'error'`, `'warning'` or `'information'`. The gutter draws them in a lane before the numbers. |
| `indent` | integer from 0 to 16 | `4` | The spaces of one level of indentation, which a new line, Tab and the lines that Tab indents take. With `0`, they take a tab. |
| `pairs` | boolean | `true` | Closes brackets and quotes as they open, types over a closer that follows the caret, wraps a selection in the pair typed over it, and removes an empty pair with one backspace. |
| `brackets` | boolean | `true` | Outlines the bracket at the caret and the one that matches it. |
| `folding` | boolean | `true` | Shows an arrow in the gutter beside each line that starts a block, which folds the block or shows it again. A block is a region of the rules that opens on the line, such as a long comment, or the lines after it that indent deeper. |
| `minimap` | boolean | `false` | Shows a lane at the end of the lines with the whole document in small, in the colors of its tokens, and a box over the lines that show. A press or a drag in the lane scrolls the line under it to the middle of the area. |
| `decorations` | list of tables | `{}` | Diagnostics and hints of the lines, each `{line = number, from = number, to = number, severity = string, message = string}`. The line and the columns count from 1, and `from` and `to` mark the first and the last column of the range, or both stay out to cover the whole line. The severity is `'error'`, the default, `'warning'`, `'information'` or `'hint'`. A diagnostic underlines its columns with a wave in the color of its severity, a hint underlines nothing, and the messages of a line show after its end. |
| `compare` | table or `false` | `nil` | Compares the text with another document, `{text = string, view = string}`, and `false` ends the comparison, such as the text that a file had before the person changed it. The view `'inline'`, the default, shows the lines that only the other document holds in a gap above the lines that replace them, and `'sideBySide'` shows the other document in a lane before the gutter, each line beside the line it matches. Removed lines show on a band in the danger background color and added or changed lines on a band in the success background color. The comparison follows every edit. |
| `diagnostics` | list of tables | `{}` | Read-only. The diagnostics that the [language provider](#uiaddlanguageproviderdefinition) of the editor answered, in the form of `decorations`, which the editor shows with the decorations of the app. |

Each token takes the color of the theme named after it, such as `codeKeyword` for the token `keyword`, as the [theme colors](#theme-colors) list, and a token without such a color takes the color of the text.

| Event | Fields | When |
| --- | --- | --- |
| `gutter` | `line` | The person pressed the gutter beside a line, counted from 1, outside the arrow of a block, which neither moves the carets nor selects. |
| `diagnostics` | `errors`, `warnings`, `information`, `hints` | The diagnostics of the language provider changed, with how many of each severity they hold. |

The editor answers the commands of `textEditor` and these:

| Command | Arguments | What it does |
| --- | --- | --- |
| `'fold'` | `{line = number}` | Folds the block that starts at the line, counted from 1, which hides its lines after the first and shows `…` after the first. A line that starts no block folds nothing. |
| `'unfold'` | `{line = number}` | Shows the lines of the folds that start at the line or hide it. |
| `'foldAll'` and `'unfoldAll'` | none | Fold every block, the blocks inside other blocks too, or show every line. |
| `'suggest'` | none | Asks the language provider for the suggestions that complete the word at the caret, as Control and the space bar do. |
| `'hover'` | none | Asks for the hint of the word at the caret. |
| `'signature'` | none | Asks for the signature of the call around the caret. |
| `'codeActions'` | none | Asks for the code actions of the selection, which show in a list at the caret. |
| `'format'` | none | Asks for the edits that format the text, which apply as one step of undo. A read-only editor asks for none. |
| `'diagnose'` | none | Asks for the diagnostics of the text at once, without the pause after the edits. |
| `'nextDiagnostic'` and `'previousDiagnostic'` | none | Move the caret to the start of the next or the previous diagnostic, from the end back to the start. |

A fold shows its lines again when an edit reaches them, or when a caret lands on them, as `goToLine` or a search puts it.

The services of a language, its suggestions, hints, signatures, code actions, formatting and diagnostics, come from the provider that [`ui.addLanguageProvider`](#uiaddlanguageproviderdefinition) adds for the language of the editor, as the [language services section of the text editor guide](../ui/text-editor.md#language-services) explains. The commands of a service that no provider offers do nothing. The editor paints the parts of `textEditor`, and the lists and hints of these services in the part `popup`.

```lua
local ui = require('haylen.ui')

local breakpoints = {}
local gui
gui = ui.mount(ui.codeEditor{id = 'code', document = 'main.lua', value = 'local total = 0\nprint(total)\n', grow = 1, onGutter = function(event)
    breakpoints[event.line] = not breakpoints[event.line] or nil
    local markers = {}
    for line in pairs(breakpoints) do
        markers[#markers + 1] = {line = line}
    end
    gui:set('code', {markers = markers})
end})
```

#### ui.addLanguageProvider(definition)

Adds the definition table as a provider of the language services of code editors for a language, and returns a [`Connection`](signal.md#connection) that removes it. Every `codeEditor` whose `codeLanguage`, or the extension of whose `document`, names the language asks it, as the [language services section of the text editor guide](../ui/text-editor.md#language-services) explains. The table joins the registry `haylen.ui.LanguageProviders` of the [plugin contract](../tools/contract.md), the same list that plugins of C++ and prebuilt plugins add to, so the provider added last for a language answers, whatever language it was written in. The provider lasts until the connection disconnects or its owner ends.

The definition takes these keys, with at least one of the methods of a service:

| Key | Type | Meaning |
| --- | --- | --- |
| `language` | string | The name of the language, such as `'lua'`. |
| `suggest` | function | Answers with `{suggestions}`, the suggestions that complete the word at the caret, each `{label, kind, detail, documentation, insert}`. The `label` shows in the list and matches what the person types, the `kind` is `'text'`, the default, `'keyword'`, `'function'`, `'method'`, `'field'`, `'variable'`, `'constant'`, `'module'`, `'type'` or `'snippet'`, the `detail` shows at the end of the row, the `documentation` shows beside the list while the row is chosen, and `insert` replaces the word, the label without it. |
| `hover` | function | Answers with `{found, text, from, to}`, the hint of the place when `found` is `true`. The hint describes the range from the position `from` to the position `to`, or the word at the place when they stay out, and closes once the pointer leaves it. |
| `signature` | function | Answers with `{found, label, parameters, active, documentation}`, the signature of the call around the caret when `found` is `true`, with `parameters` the texts of the parameters as `label` holds them and `active` the parameter of the caret counted from 0. |
| `findActions` | function | Answers with `{actions}`, the code actions of the selection, each `{title, edits}`. |
| `format` | function | Answers with `{edits}`, the edits that format the text. |
| `diagnose` | function | Answers with `{diagnostics}`, the diagnostics of the text, each `{line, from, to, severity, message}` as `decorations` takes them. |
| `cancel` | function | Optional. Called with the `id` of a request that the editor no longer wants, so the provider stops its work. |
| `suggestionTriggers` | string | Optional. The characters whose typing asks for suggestions, such as `'.:'`. |
| `signatureTriggers` | string | Optional. The characters whose typing asks for the signature, such as `'(,'`. |
| `owner` | table or userdata | Optional. The owner that the provider ends with, the [default owner](events.md#owners) without it. |

The editors call each method with the table as `self`, a request and `done`, an object that a call hands the answer to, so a method is written as `function(self, request, done)`. The request is `{id, revision, document, language, text, position, end, trigger}`, with the whole text, the caret or the start of the selection in `position` and its end in `end`, each a position `{line, column}` counted from 1 with columns in characters, and the character that asked in `trigger`, such as `'.'`, or `nil` when a key or a command asked. The name `end` is a word of Lua, so a method reads that position with `request['end']`. A method answers in one of three ways: it returns the answer, it returns a promise that resolves with it, or it returns nothing and calls `done` with the answer once it has it, in the call or in a later frame. An edit is `{from, to, text}` with two positions in the text of the request.

These errors can happen:

- A definition without a language raises `A language provider needs the name of its language in "language", such as "lua".`.
- A definition without a method of a service raises `A language provider needs at least one of the methods "suggest", "hover", "signature", "findActions", "format" and "diagnose".`.
- A method that is not a function raises `The method "<name>" of a language provider is a <type>. Give a function or leave it out.`.
- A method that returns anything but a table, a promise or nothing raises `A function that answers through its last argument returned a <type>. Return the table of the answer, a promise of it, or nothing once it calls the last argument itself.`.
- An answer that the editor cannot read, such as a suggestion of a kind that it does not know, a line or a column that the text does not hold or edits that overlap, reaches the error screen, and so does a method that fails or a promise that rejects, which the editor takes as an empty answer. A provider whose server may be away catches that failure and answers with an empty table. A promise that rejects with the code `cancelled` only ends the request.

```lua
local ui = require('haylen.ui')

local provider = ui.addLanguageProvider{
    language = 'lua',
    suggestionTriggers = '.',
    suggest = function(self, request)
        if request.trigger == '.' then
            return {suggestions = {{label = 'x', kind = 'field'}, {label = 'y', kind = 'field'}}}
        end
        return {suggestions = {{label = 'print', kind = 'function', detail = 'print(...)'}}}
    end,
    format = function(self, request, done)
        local start = {line = 1, column = 1}
        done({edits = {{from = start, to = start, text = '-- Formatted.\n'}}})
    end,
}
```

#### ui.richTextEditor(properties)

A rich text editor is a `textEditor` for styled text, as the [rich text section of the text editor guide](../ui/text-editor.md#rich-text) explains. It takes every property, event and command of `textEditor`, with `wrap` `true`, `lineNumbers` `false` and `font` `'body'` by default, and adds these:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `markup` | string | `''` | The text with its styles as [rich text markup](../graphics/text.md#markup). Each paragraph is a line, a line break inside a paragraph starts another line, and `[ul]` and `[ol]` blocks make the lines bulleted or numbered items. Setting it replaces the text and the styles with a new history, and reading it writes them back with the brackets of the text escaped as `[lb]` and `[rb]`. The editor edits `[b]`, `[i]`, `[u]`, `[s]`, `[color]`, `[font]`, `[size]` with a size in points and `[url]`, and numbered lists count in digits. |

| Event | Fields | When |
| --- | --- | --- |
| `format` | `bold`, `italic`, `underline`, `strike`, `color`, `font`, `size`, `link`, `list` | The styles at the caret, or at the start of the main range, changed: the flags of the styles, the color as `'#AARRGGBB'` or `''`, the font or `''`, the size or `0` for the size of the font of the editor, the link or `''`, and the list of the line, `'none'`, `'bullet'` or `'numbered'`. |

The editor answers the commands of `textEditor` and these:

| Command | Arguments | What it does |
| --- | --- | --- |
| `'bold'`, `'italic'`, `'underline'` and `'strike'` | none | Turn the style on over the selection, or off where every character of the selection has it. |
| `'color'` | `{color = string}` or none | Colors the selection with a color such as `'#E5484D'`, or takes its color away. |
| `'font'` | `{font = string}` or none | Sets the selection in a font that the app added by name, or takes its font away. |
| `'size'` | `{size = number}` or none | Sets the selection at a size above 0 and up to 1000, or takes its size away. |
| `'link'` | `{url = string}` or none | Links the selection to an address, or takes its link away. |
| `'list'` | `{kind = string}` | Turns the lines of the selection into items of a `'bullet'` or a `'numbered'` list, or back into plain lines when all of them already are. |
| `'clearFormat'` | none | Takes every style of the spans of the selection away. |

Each command styles every range of the selection as one step of undo, and on a caret alone it styles the text typed there next. A read-only editor keeps its styles, so these commands change nothing there. Markup that the editor does not edit raises `The property "markup" of a "richTextEditor" holds <what it holds>, which the rich text editor does not edit.`, and markup that does not read raises the error of the markup after `holds markup that does not read:`. A command with other arguments raises `The "<name>" command of a "richTextEditor" takes <what it takes>.`.

```lua
local ui = require('haylen.ui')

local gui
gui = ui.mount(ui.richTextEditor{id = 'notes', markup = '[b]Groceries[/b]\n[ul]Milk\nBread[/ul]', grow = 1, onChange = function()
    print(gui:get('notes').markup)
end})
gui:command('notes', 'selectAll')
gui:command('notes', 'italic')
```

#### ui.filterField(properties)

A filter field is a search field with a magnifier and a button that clears it. It takes the properties and reports the events of `textField`, except `keyboard`. It always uses the search keyboard. Clearing reports `change`, with an empty `value`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.filterField{placeholder = 'Search recipes', onChange = function(event)
    print('Filter ' .. event.value .. '.')
end})
```

#### ui.numberField(properties)

A number field holds a number between a minimum and a maximum. Its minus and plus buttons change it, and the player can also type it in the middle. The number shows centered between the buttons, however wide the field is. The buttons are as wide as a control of the theme is high, however tall the field is, and give up width on a narrow field, so the number always keeps two fifths of it. A number too long for the room scrolls from its start as the player types. The signs of the buttons are strokes of one weight. A number that rounds to zero shows without a sign, as the values of sliders do. A change reports `change`, with the number as `value`.

A typed number inside the range reports at once. A number outside the range waits until the player submits or leaves the field, which brings it into the range. Text that is not a finite number, such as `nan`, changes nothing, and the field shows the number again once the editing ends. A field with `decimals` also reads them after a comma, such as `1,5`, which the keypads of many regions write.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | number | `0` | The number, kept between `min` and `max`. |
| `min` | number | `0` | The smallest value. |
| `max` | number | `100` | The largest value. |
| `step` | number, at least 0 | `1` | The amount the buttons add or remove. |
| `decimals` | integer from 0 to 6 | `0` | The decimals shown. |
| `returnKey` | string | `'default'` | The label of the return key of the on-screen keyboard, as in `textField`. |

The on-screen keyboard shows digits, with a decimal separator when `decimals` is above zero. Numeric keypads have no minus sign, so a field whose `min` is negative types on the text keyboard. A minimum above the maximum raises `The property "min" of a "numberField" must not be greater than "max".`.

The field is wide enough for the number it shows and for `min` and `max`. An end of more than six digits before the point, such as a `max` of `1e9` for a field without a limit, takes no room, so there the field follows the number it shows. In a row with `wrap = true`, a field that would cut its number takes a line of its own.

```lua
local ui = require('haylen.ui')

ui.mount(ui.numberField{value = 2, min = 1, max = 8, onChange = function(event)
    print('Players ' .. event.value .. '.')
end})
```

#### ui.slider(properties)

A slider is a track with a knob that the player drags. A change reports `change`, with the number as `value`. Only the player changes the value, so a slider reports `change` only when the player moves it. A `value` given off its step stays as given until then.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | number | `0` | The number, kept between `min` and `max`. |
| `min` | number from -1e15 to 1e15 | `0` | The value at the start of the track. |
| `max` | number from -1e15 to 1e15 | `1` | The value at the end of the track. |
| `step` | number, at least 0 | `0` | Snaps the value to multiples of the step once the player moves it, with the pointer or with left and right. The value `0` lets it move freely. |
| `showValue` | boolean | `false` | Shows the value after the track. The value takes the room of the wider of `min` and `max`, and at least the theme `sliderValueWidth`, so the tracks of the sliders of one column line up. |
| `decimals` | integer from 0 to 6 | `2` | The decimals of the shown value. |

A minimum that is not smaller than the maximum raises `The property "min" of a "slider" must be smaller than "max".`. An end outside its range raises `The property "min" of a "slider" must be from -1e+15 to 1e+15.`, or the same error for `max`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.slider{value = 0.8, showValue = true, onChange = function(event)
    print('Volume ' .. event.value .. '.')
end})
```

#### ui.rangeSlider(properties)

A range slider is a track with two knobs that pick a range, such as a price filter. The pointer drags the knob nearer to where it presses, up to the other knob. It takes the focus as a whole. Left and right move the active knob, and accept switches to the other knob, which shows its own focus ring. A change reports `change`, with `low` and `high`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `low` | number | `0` | The start of the range. |
| `high` | number | `1` | The end of the range, at least `low`. |
| `min` | number from -1e15 to 1e15 | `0` | The value at the start of the track. |
| `max` | number from -1e15 to 1e15 | `1` | The value at the end of the track. |
| `step` | number, at least 0 | `0` | Snaps both ends to multiples of the step. The value `0` lets them move freely, and then left and right move by a twentieth of the track. |
| `showValue` | boolean | `false` | Shows the range after the track. It takes the room of the wider of `min` and `max` at both ends, and at least the theme `sliderValueWidth`, so its track lines up with the tracks of the sliders of its column. |
| `decimals` | integer from 0 to 6 | `2` | The decimals of the shown range. |

A minimum that is not smaller than the maximum raises `The property "min" of a "rangeSlider" must be smaller than "max".`. An end of the track outside its range raises `The property "min" of a "rangeSlider" must be from -1e+15 to 1e+15.`, or the same error for `max`. A `low` above a `high` given in the same table raises `The property "low" of a "rangeSlider" must not be greater than "high".`. A `set` that gives one end past the other end, where the player or an earlier `set` left it, takes that other end along.

```lua
local ui = require('haylen.ui')

ui.mount(ui.rangeSlider{min = 0, max = 500, low = 50, high = 300, step = 10, showValue = true, decimals = 0, onChange = function(event)
    print('From ' .. event.low .. ' to ' .. event.high .. '.')
end})
```

#### ui.stepper(properties)

A stepper shows a value between two arrows that step it, the way console settings pick a difficulty. The value is a number or one of a list of options. The arrows are chevrons of two strokes with round ends, like the arrows of combos, carousels, accordions and trees. The arrows are as wide as a control of the theme is high, however tall the stepper is, and give up width on a narrow one, so the value always keeps a quarter of it. A click or a tap on the value moves to the next one. A change reports `change`, with the number as `value`, or the item id as `selected` for a stepper with items. It takes the focus as a whole. Left and right step it, and accept moves to the next value, starting over after the last one.

The stepper is as wide as its longest option needs, or as the number it shows, `min` and `max` need. An end of more than six digits before the point takes no room, as in a `numberField`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | number | `0` | The number of a stepper without items, kept between `min` and `max`. |
| `min` | number | `0` | The smallest number. |
| `max` | number | `10` | The largest number. |
| `step` | number above 0 | `1` | The amount one step adds or removes. |
| `decimals` | integer from 0 to 6 | `0` | The decimals shown. |
| `items` | items | empty | Options to step through instead of a number. The stepper skips disabled ones. Items use `id`, `text` and `enabled`. |
| `selected` | string | first enabled item | The id of the selected option. |
| `loop` | boolean | `false` | Lets the arrows, left and right go on from one end to the other. |

A minimum above the maximum raises `The property "min" of a "stepper" must not be greater than "max".`. A step of zero or less raises `The property "step" of a "stepper" must be greater than zero.`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.stepper{value = 2, min = 1, max = 4, onChange = function(event)
        print('Players ' .. event.value .. '.')
    end},
    ui.stepper{items = {{id = 'easy', text = 'Easy'}, {id = 'normal', text = 'Normal'}, {id = 'hard', text = 'Hard'}}, selected = 'normal', loop = true, onChange = function(event)
        print('Difficulty ' .. event.selected .. '.')
    end},
})
```

#### ui.colorField(properties)

A color field shows a swatch and the color written as text, and opens a color picker. The picker holds a square of saturation and value, a bar of hue and, while the player can change the opacity, a bar of opacity. Each of them follows the pointer that presses it until the pointer lifts, wherever it moves. Under them, a text field holds the color in text, which the player edits with the keyboard, the native field of the platform and the on-screen keyboard. The text is `#AARRGGBB` while the player can change the opacity, and `#RRGGBB` without it. The text field takes both forms, such as `#FF2E7D32` and `#2E7D32`, with or without the `#`, and a field without opacity keeps the color opaque. The color changes as soon as the typed text reads as a color. While it does not, the color stays as it was and the text field shows as invalid, with its border and its text in the colors of danger, and once the editing ends the text field shows the color again. A change reports `change`, with the color as a `'#AARRGGBB'` string in `value`.

Screen readers read the field as a button whose value is the color as text. In the picker, they read the saturation, the brightness, the hue and the opacity as sliders, with the hue in degrees and the others as a percent, and the color as a text field. The saturation and the brightness share the square, since no platform has a role for an area of two values. A step of a screen reader, or left and right while a channel has the focus, moves the hue by 5 degrees and the other channels by 5 percent. Up and down move the focus through the channels and the text field.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | color | `'#FFFFFFFF'` | The color. |
| `alpha` | boolean | `true` | Lets the player change the opacity. Without it, every picked color is opaque. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.colorField{value = '#FF2E7D32', alpha = false, onChange = function(event)
    print('Flag color ' .. event.value .. '.')
end})
```

#### ui.datePicker(properties)

A date picker is a field that shows a date and opens a calendar of one month. The field writes the date in the pattern of the current language, such as `Dec 21, 2026` in English and `21.12.2026` in German, and writes it again when the language changes. The calendar names the month and the days in that language, and its weeks start on the first day of the language, such as Sunday in English and Monday in German. The title of the month and the numbers of the days are written as the language writes them, such as `December 2026` in English and `2026年12月` in Japanese. Its buttons step to the month before and after, and its days are a grid of six weeks. A press on the title shows the years in groups of 24, which the buttons step through, and a press on a year goes back to the days of the same month of that year, so a birthday is a few presses away. The date fills its day with the accent, and today wears a ring of the accent. The days before `min` and after `max` show as disabled and take no press, and the buttons do not step to a month without a day in the range. The calendar opens on the month of the date, or of today without one, held inside the range, with the focus on the date, today or the first day of the month, or on the nearest day of the range, so the keyboard, a gamepad and a remote move through the days at once. A press on a day picks it, closes the calendar and reports `change`, with the date in `value`.

Dates are written as `'YYYY-MM-DD'`, from `'0001-01-01'` to `'9999-12-31'`, which sort as text in the order of time. The [calendar of `haylen.localization`](localization.md#calendars) gives the names, the first day and the patterns. Screen readers read the field as a box of choices whose value is the date as the field shows it. In the calendar, they read each day as a button with its full date, such as `Monday, December 21, 2026`, the date as selected and the days outside the range as disabled, and the title as a button that is expanded while the years show.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | string | `''` | The date as `'YYYY-MM-DD'`, or empty for none. |
| `min` | string | `''` | The first day that the person can pick, or empty for no first day. |
| `max` | string | `''` | The last day that the person can pick, or empty for no last day. |
| `placeholder` | text | `''` | What the field shows without a date. |
| `dateStyle` | string | `'medium'` | How the field writes the date, `'short'`, `'medium'`, `'long'`, `'full'` or `'month'`, as [`localization.formatDate`](localization.md#localizationformatdateseconds-options) writes it. |

A date that is no day of the calendar raises `The property "value" of a "datePicker" must be a date from "0001-01-01" to "9999-12-31" written as "YYYY-MM-DD", such as "2026-12-21", or empty.`, and the same sentence names `min` or `max` for them. A range whose end comes before its start raises `The property "max" of a "datePicker" must leave "max" on or after "min".`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.datePicker{value = '2026-12-21', min = '2026-12-01', placeholder = 'Check-in', onChange = function(event)
    print('Check-in on ' .. event.value .. '.')
end})
```

#### ui.timePicker(properties)

A time picker is a field that shows a time of the day and opens the hours and the minutes of a clock. The field writes the time in the pattern of the current language, such as `2:30 PM` in English and `14:30` in German. The hours follow the clock of the language: a clock of twelve hours shows the hours from 12 to 11 with a row of the two periods of the day, such as `AM` and `PM`, and a clock of the 24 hours shows the hours from 00 to 23. The minutes run in steps of `minuteStep`. An hour or a period changes that part of the time and keeps the clock open, and a minute finishes the time and closes it. Every press that changes the time reports `change`, with the time in `value`.

Times are written as `'HH:MM'` on a clock of the 24 hours, from `'00:00'` to `'23:59'`. Screen readers read the field as a box of choices whose value is the time as the field shows it, and each cell as a button with the time it picks, such as `9:30 PM`, or the name of its period.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | string | `''` | The time as `'HH:MM'`, or empty for none. |
| `placeholder` | text | `''` | What the field shows without a time. |
| `minuteStep` | integer | `5` | The minutes between the cells of the minutes, from 1 to 30, which divides 60. |

A time that is no time of the day raises `The property "value" of a "timePicker" must be a time from "00:00" to "23:59" written as "HH:MM", such as "09:30", or empty.`, and a step that does not divide an hour raises `The property "minuteStep" of a "timePicker" must divide 60, such as 5, 10 or 15.`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.timePicker{value = '07:15', minuteStep = 15, onChange = function(event)
    print('Alarm at ' .. event.value .. '.')
end})
```

#### ui.keyCapture(properties)

A key capture shows an [action map binding](input.md#action-map), for a controls screen. Once pressed, it listens for the next key, mouse button, gamepad button or gamepad axis, and takes it as its binding. A controls screen then hands the binding to `input.defineAction`. A new binding reports `change`, with the binding string as `value`, such as `'key:w'`, `'mouse:right'`, `'button:south'` or `'axis:leftX+'`. Sticks and triggers count once they travel well away from where they rested when listening started.

While it listens, it keeps every input from the rest of the UI and from the game. A click anywhere becomes its binding and presses nothing under it, and no key or gamepad button reaches the action map. A binding of `cancelWith` stops it and reports `cancel`. It takes the focus, and accept starts listening.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | string | `''` | The binding. It shows in words for people, in the case of a sentence, such as `Left shift` for `'key:leftShift'`, `1` for `'key:digit1'`, `Left X +` for `'axis:leftX+'` and `D-pad up` for `'button:dpadUp'`. A face button shows the letter or the shape that the first connected gamepad prints on it, such as `Button A` for `'button:south'`, and its place, such as `Button south`, while the [labels of the gamepad](input.md#inputgamepadlabelsindex) are unknown. The names are in English until the app [translates them](../core/localization.md#names-of-controls). |
| `placeholder` | text | none | The text shown while there is no binding. |
| `prompt` | text | `'…'` | The text shown while it listens. |
| `sources` | list of strings | every source | The kinds of input it takes: `'key'`, `'mouse'`, `'button'` and `'axis'`. It ignores the others and goes on listening. |
| `cancelWith` | list of bindings | `{'key:escape'}` | The bindings that stop listening instead of becoming the value. |

A value that is not a binding raises `The property "value" of a "keyCapture" must be a binding such as "key:space".`.

```lua
local input = require('haylen.input')
local ui = require('haylen.ui')

ui.mount(ui.settingsRow{
    label = 'Jump',
    ui.keyCapture{value = 'key:space', prompt = 'Press a key', width = 320, onChange = function(event)
        input.defineAction({name = 'jump', type = 'button', bindings = {event.value}})
    end},
})
```

### Indicators

Indicators show a state or a picture. They do not take the focus.

#### ui.badge(properties)

A badge is a small pill with short text, such as a count or a state.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The text of the badge. |
| `tone` | tone | `'neutral'` | The colors of the badge. |
| `solid` | boolean | `false` | Uses the strong fill of the tone instead of its subtle background. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.badge{text = 'New', tone = 'accent', solid = true},
    ui.badge{text = 3, tone = 'danger'},
})
```

#### ui.statusIndicator(properties)

A status indicator is a colored dot with optional text, such as an online state.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The text after the dot. |
| `tone` | tone | `'success'` | The color of the dot. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.statusIndicator{text = 'Server offline', tone = 'danger'})
```

#### ui.busyIndicator(properties)

A busy indicator is a spinning ring that shows work in progress.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number from 4 to 1024 | `48` | The width and height. |
| `color` | theme color | `'accent'` | The color of the ring. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    align = 'center',
    ui.busyIndicator{size = 64, color = 'information'},
    ui.label{text = 'Loading'},
})
```

#### ui.progress(properties)

A progress bar is filled up to a value between 0 and 1, which suits health and loading bars. The theme `track` and `trackFill` surfaces draw it when the theme has them.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | number from 0 to 1 | `0` | The filled share of the bar. |
| `tone` | tone | `'accent'` | The color of the fill. The tone `'neutral'` draws like `'accent'`. |
| `text` | text | none | Text in the middle of the bar. Over the fill it takes the ink of the tone, and over the empty track the `text` color. So every letter keeps its contrast wherever the fill ends. |

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.progress{id = 'health', value = 1, tone = 'success', text = 'HP'})

local function damage(health)
    hud:set('health', {value = health, tone = health < 0.3 and 'danger' or 'success'})
end

damage(0.25)
```

#### ui.circularProgress(properties)

A circular progress shows a value between 0 and 1 around a circle. The variant `'ring'` is a ring that fills clockwise from the top. The variant `'cooldown'` is a shade over a picture, which uncovers it clockwise as the value falls, like the cooldown of an ability.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `value` | number from 0 to 1 | `0` | The filled share of the ring, or the share of the picture still shaded. |
| `variant` | string | none | The value `'cooldown'` draws the shade over the picture, and any other value the ring. |
| `size` | number from 1 to 2048 | theme `circularProgressSize` | The width and height. The circle grows past it to hold its `text` inside the ring, such as at a large text size of the system, so the text is never cut. |
| `thickness` | number from 1 to 512 | theme `circularProgressThickness` | The width of the ring. |
| `tone` | tone | `'accent'` | The color of the ring, and of the circle behind a cooldown without a picture. |
| `text` | text | none | Text in the middle, such as the seconds left. A cooldown outlines it with the `window` color, so it reads over any picture. |
| `image` | image | none | The picture under the shade of a cooldown. |

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.row{
    gap = 24,
    ui.circularProgress{id = 'loading', value = 0.4, text = '40%'},
    ui.circularProgress{id = 'dash', variant = 'cooldown', image = 'ui/dash.png', size = 96},
})

local function showCooldown(left, total)
    hud:set('dash', {value = left / total, text = left > 0 and math.ceil(left) or ''})
end

showCooldown(2.5, 4)
```

#### ui.chart(properties)

A chart draws series of numbers on a plot, such as the sales of each month with a line of the goal, the spread of the times of a race or the heights of the people of a class. A series is a line, an area, bars, points or a histogram:

- Lines, areas and bars give one value for each slot along the plot, from the side where the UI starts, so a right-to-left UI runs them from the right. Bars of several series stand side by side in each slot, from the baseline of zero, with the corners away from the baseline rounded. The bars and the lines of the values lie on whole pixels of the screen at any scale, so every bar is as wide and as sharp as the next one. An area fills the room between its line and the baseline of zero in a light share of its color. Lines draw over the bars as one stroke without seams, through the middle of the slots when the chart has bars, and from one edge of the plot to the other otherwise. A line of one value draws nothing.
- Points, the type `'scatter'`, stand where their own `x` and `y` place them, as dots a little wider than the lines.
- A histogram counts its values, which are samples, into `bins` bins of equal width from its lowest to its highest sample, and draws each bin as a bar as tall as its count. Every histogram of a chart shares the same bins, and a histogram never mixes with series of other types.

The plot reaches from the lowest to the highest value of every series, and holds zero when the chart has bars, areas or histograms, so they grow from a baseline in view, while lines and points alone fill the plot with their values. The properties `min` and `max` fix either end, and values past an end stop at it. With `axes`, the values take marks on round steps of 1, 2 or 5 times a power of ten up the plot, each with a line across the plot and its label on the side where the UI starts, and the slots take their `labels` along the bottom, as many as their room holds, while points and histograms take round numbers there. With `legend`, a line along the top shows a swatch of the color and the name of each series, which is its `text`, or its `id` without one.

The person reads the values under the pointer. The mouse shows the values of the slot, the bin or the nearest point under it, a finger shows them while it holds the plot without moving it, and a tap keeps them shown once the pointer leaves, until a tap on the same place lets them go. They show as a line across the plot with a dot on each line and area, or a ring around a point, and the part `tooltip` beside it names the slot, with its label or its number counted from one, the bin with the values at its ends or the series of the point, and gives each value with at most `decimals` decimals and without the zeros that end them. The chart takes the focus, and left and right show the values of the slot, bin or point before or after, and move the plot to keep it in view. A press past the first or the last one moves the focus on. Screen readers read the chart as a picture whose label is its `text` and whose value is what the tooltip shows.

The vertical wheel and the trackpad zoom in as they scroll up and out as they scroll down, around the place under the pointer and gliding between the steps of a wheel, and report `zoom`. A `zoom` above 1 makes the plot that many times longer than the chart, and it then moves along its length under the horizontal wheel, the trackpad and a finger, faded along the edges past which it continues. Only what shows paints, so a series of 10000 values draws as fast zoomed in as a short one.

A chart fills the width it gets and is three theme `listRowHeight` tall, with a line of captions more for the legend and another for the labels of the axes, unless the app sizes it. The plot leaves room for the labels at both ends of the axis, so they show whole. Its part `plot` is a panel of the `raised` color, rounded by the theme `cellRadius` metric, whose padding keeps the lines and bars off its edges, and its part `tooltip` is a box of the `tooltip` color. The chart records its paint again only when what it shows changes, so live data costs one recording for each change, and an idle chart allocates nothing in a frame.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `series` | list of series | empty | The series, at most 16. |
| `labels` | list of texts | empty | The label of each slot, at most 10000, which the axis and the tooltip show. A slot without one shows its number. |
| `min` | number | `0`, or the lowest value below it | The value at the bottom of the plot. |
| `max` | number | `0`, or the highest value above it | The value at the top of the plot, which must be greater than `min`. |
| `lineWidth` | number from 0.5 to 32 | `2` | The width of the lines, which the dots of points take 3 times. |
| `bins` | whole number from 1 to 1000 | `10` | The bins of the histograms. |
| `decimals` | whole number | `2` | The most decimals of the values in the tooltip. |
| `axes` | boolean | `false` | Whether the marks of the values and the labels of the slots show. |
| `legend` | boolean | `false` | Whether the line of the names of the series shows. |
| `zoom` | number from 1 to 1000 | `1` | How many times longer than the chart the plot is. The person changes it with the wheel and the trackpad. |

A series is a table with these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | string | required | The name of the series, unique in the chart. |
| `type` | string | `'line'` | The value `'line'`, `'area'`, `'bar'`, `'scatter'` or `'histogram'`. |
| `values` | list of numbers | required, except for points | At most 10000 numbers from -1e30 to 1e30, the samples of a histogram. |
| `points` | list of tables | required for points | At most 10000 tables `{x = number, y = number}` from -1e30 to 1e30, for the type `'scatter'` alone. |
| `text` | text | the id | The name of the series in the legend and the tooltip. |
| `color` | color | the palette | The color of the series. Without it, the series take the theme colors `accent`, `success`, `warning`, `danger` and `information` in turn. |

| Event | Fields | When |
| --- | --- | --- |
| `zoom` | `zoom` | The person zoomed with the wheel or the trackpad. |

The chart checks its series and keeps what it had when they are wrong:

- A series without an id or a list of values raises `The property "series" of a "chart" must hold objects with an id and a list of values.`.
- A series of points without its list raises `The property "series" of a "chart" gives the series of points "<id>" no list of points.`.
- More than 16 series raise `The property "series" of a "chart" holds more than 16 series.`.
- A repeated id raises `The property "series" of a "chart" uses the series id "<id>" more than once.`.
- An unknown type raises `The property "series" of a "chart" has a "type" other than "line", "area", "bar", "scatter" or "histogram".`.
- A histogram beside other types raises `The property "series" of a "chart" mixes series of the type "histogram" with series of other types.`.
- More than 10000 values or points raise `The property "series" of a "chart" gives the series "<id>" more than 10000 values.`, or `points`.
- A value that is not such a number raises `The property "series" of a "chart" gives the series "<id>" a value that is not a number from -1e30 to 1e30.`.
- A point without both numbers raises `The property "series" of a "chart" gives the series "<id>" a point without the numbers "x" and "y" from -1e30 to 1e30.`.
- A color that does not parse raises `The property "series" of a "chart" gives the series "<id>" a color that is not a color such as "#FF2E7D32".`.
- An unknown key raises `Unknown key "<key>" in "chart.series".`, or in `"chart.series.points"` for a point.
- More than 10000 labels raise `The property "labels" of a "chart" holds more than 10000 labels.`.
- A `max` that is not greater than `min` raises `The property "max" of a "chart" must leave "max" greater than "min".`, or names `min` when only it changes.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.chart{id = 'sales', height = 240, axes = true, legend = true, accessibilityLabel = 'Sales of each month and the goal',
    labels = {'Jan', 'Feb', 'Mar', 'Apr'}, series = {
        {id = 'sold', type = 'bar', text = 'Sold', values = {120, 180, 90, 210}},
        {id = 'goal', text = 'Goal', values = {150, 150, 150, 150}, color = '#FFE0A030'},
    }, onZoom = function(event)
        print('The chart shows ' .. event.zoom .. ' times more detail.')
    end})

gui:set('sales', {labels = {'Jan', 'Feb', 'Mar', 'Apr', 'May'}, series = {
    {id = 'sold', type = 'bar', text = 'Sold', values = {120, 180, 90, 210, 175}},
    {id = 'goal', text = 'Goal', values = {150, 150, 150, 150, 160}, color = '#FFE0A030'},
}})
```

#### ui.icon(properties)

An icon is a small square picture, such as an item or a resource. A theme color can tint it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | image | none | The picture. |
| `size` | number from 1 to 1024 | theme `iconSize` | The width and height, which the text scale leaves as they are. The size of the theme grows with the text. |
| `color` | theme color | none | The tint of the picture. Without it, the picture keeps its colors. |

```lua
local ui = require('haylen.ui')

-- An SVG icon drawn with currentColor takes the color of the icon, sharp at any size.
ui.mount(ui.row{
    ui.icon{image = 'ui/coin.png'},
    ui.icon{image = 'icons/heart.svg', size = 48, color = 'danger'},
})
```

#### ui.image(properties)

An image is a picture that measures as large as its natural size times `scale`, and fits into the bounds it gets. The natural size is the pixels of an image file or the size of an SVG document.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | image | none | The picture. |
| `fit` | string | `'contain'` | The value `'contain'` shows the whole picture inside the bounds. The value `'cover'` fills the bounds and crops what spills over. The value `'fill'` stretches the picture to the bounds. |
| `scale` | number from 0 to 64 | `1` | The measured size compared with the picture. |
| `tint` | color | `'#FFFFFFFF'` | A color multiplied with the picture. |
| `radius` | number from 0 to 4096 | `0` | Rounds the corners of the picture by this radius, at most half its shorter side, such as a photo on a card. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.image{image = 'ui/logo.svg', scale = 4},
    ui.image{image = 'ui/banner.png', fit = 'cover', height = 200, align = 'stretch', tint = '#C0FFFFFF', radius = 16},
})
```

#### ui.avatar(properties)

An avatar is a round picture of a player, which fills the circle in its own proportions and crops what spills over. Without a picture, or while it loads, it shows the initials of the first two words of the name.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | image | none | The picture. |
| `name` | text | none | The name whose initials show without a picture. |
| `size` | number from 8 to 1024 | `64` | The diameter. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.avatar{name = 'Ana Souza'},
    ui.avatar{image = 'ui/players/bia.png', size = 96},
})
```

### Native views

A native view shows a view of a plugin, such as a map or a web page, inside a GUI. The platform places the view where its node lies and moves it with the node in every frame, as the [native views guide](../ui/native-views.md) explains.

#### ui.nativeView(properties)

The node takes one child, its placeholder, which shows until the view is ready, where the view failed and on a platform that shows no native views.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `plugin` | string | none | The id of the plugin that brings the view. |
| `view` | string | none | The name of the view among the views of the plugin. |
| `params` | table | `{}` | The parameters of the view, which reach the plugin as JSON as they change. |
| `mode` | `'layered'`, `'texture'` or `'stream'` | `'layered'` | How the platform shows the view among the content of the GUI: in the window, or as a picture that the node draws with every style and effect of the node and hands the pointers, keys and text it takes. |
| `interaction` | `'cooperative'`, `'nativeFirst'` or `'none'` | `'cooperative'` | Who takes the pointer over the view: the view with the drags that scroll the GUI left to the GUI, the view alone, or the GUI under it. |
| `exclusive` | boolean | `false` | Keeps every pointer over the view for the view, even where content of the GUI draws over it. |
| `fit` | `'fixed'` or `'content'` | `'fixed'` | Where the size of the node comes from: its own sizes, or the size that the content of the view prefers. |
| `focusable` | boolean | `false` | The [common property](#common-properties), which starts `false` on a native view. The value `true` makes the node a control of the focus of its GUI, so Tab and every move of the focus enter the view and the Tab that leaves the controls of the view goes on to the control after or before the node. |

| Event | Fields | When |
| --- | --- | --- |
| `ready` | none | The view shows its content, and a picture of a view shows the frames of the video stream of its plugin. |
| `fail` | `code`, `message` | The view failed, a picture of a view names a video stream that its plugin has not opened, or the platform shows no native views, with the sentence that says why. The `code` is `'notFound'` when the plugin added no view of the name, `'unsupported'` when the platform cannot show it, the code that the plugin gave its failure, and `'failed'` otherwise. |
| `nativeEvent` | `kind`, `data` | The plugin sent an event of the view, with its kind and the value that it carries, such as a table of its fields, or `nil`. |

The method [`node:callAsync`](#nodecallasyncmethod-params-options) of the handle of the node calls the plugin of the view.

```lua
local ui = require('haylen.ui')

local page = ui.mount(ui.column{
    ui.nativeView{id = 'map', plugin = 'maps', view = 'map', params = {zoom = 12}, width = 360, height = 320,
        onNativeEvent = function(event)
            if event.kind == 'moved' then
                print(event.data.latitude)
            end
        end,
        ui.label{text = 'Loading the map'},
    },
})
```

### Lists and grids

Lists and grids show many entries and let the player pick them. The entries of lists, trees, slot grids, collections, data grids and tree tables take the focus. The kinds `list` and `tree` take [items](#items).

#### ui.list(properties)

A list shows rows of items, each as tall as the theme `listRowHeight` metric, with an optional picture and caption. Pressing a row selects it and reports `select`, with the item id as `item`. Pressing the selected row reports it again. The value `clicks` counts the quick clicks in one place, so a double click that opens a row is `event.clicks == 2`. The rows take the focus. Only some rows draw and take part in navigation: the rows in the view of the scroll around the list, one row on each side of them, and the focused row. So a list of thousands of rows costs what its view shows. The focus still walks past the view, and the view follows it.

A draggable list moves its rows the way a [slot grid](#uislotgridproperties) moves slots:

- The pointer drags a row onto a row or a slot of any list or slot grid. It also drops on the free room under the last row of a list, which is the end of that list.
- A draggable list without rows keeps the height of one row, so it takes a drop too. A `height` or a `minHeight` gives it more room.
- A finger picks a row up once it held it for the theme `longPressDuration`, since a finger that moves at once scrolls.
- The row follows the pointer above every GUI, on the raised color of the theme, and stays faint in its place. A row that nothing takes glides back.
- A dragged row near an end of a `scroll` or a `collection` around it scrolls that area, faster the closer it gets, so it reaches any row.
- The keyboard, gamepads and remotes carry a row with accept. Accept on a row that is not selected selects it and reports `select`. Accept on the selected row picks it up. So players without a pointer can both choose rows and carry them.
- While a row is carried, accept on another row drops it there. The free room under the last row of a list that accepts the row takes the focus then too, so accept there drops the row at the end of the list. A list as tall as its rows has no such room. Accept on the carried row, or `uiCancel`, puts it back, and so does a list that no longer has the row.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The rows. Items use `id`, `text`, `caption`, `image`, `iconColor` and `enabled`. |
| `selected` | string | none | The id of the highlighted row. |
| `draggable` | boolean | `false` | Lets the player drag and carry rows. Rows take the drops of payloads whose type `accepts` names, `'item'` by default. |

| Event | Values | When |
| --- | --- | --- |
| `select` | `item`, `clicks` | The player pressed a row or chose it with accept, which counts `1`. |
| `dragStart` | `item` | A draggable list: the player picked up or started to drag the row `item`. |
| `drop` | `item`, `source`, `sourceItem` | An item landed on the row `item`, or at the end of the list without an `item`: on the free room under the last row or on a list without rows. The value `source` is the id of the node the item left, and `sourceItem` is its row or slot id there. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.list{
    items = {
        {id = 'slot1', text = 'Slot 1', caption = 'Day 12, 3 hours'},
        {id = 'slot2', text = 'Slot 2', caption = 'Empty'},
    },
    selected = 'slot1',
    onSelect = function(event)
        print('Picked the save slot ' .. event.item .. '.')
    end,
})
```

#### ui.tree(properties)

A tree shows nested items that open and close. Pressing the arrow of an item with children opens or closes it, and reports `toggle` with the item id as `item` and the new state as `expanded`. Pressing the rest of a row selects it, and reports `select` with the item id as `item` and the quick clicks in one place as `clicks`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The items. Items use every item key, `children` included. |
| `selected` | string | none | The id of the highlighted item. |
| `expanded` | list of strings | none | The ids of the open items. The player opens and closes items afterwards, and setting it again replaces the open items. |

A value of `expanded` that is not a list of strings raises `The property "expanded" of a "tree" must be a list of item ids.`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.tree{
    items = {
        {id = 'tools', text = 'Tools', children = {{id = 'axe', text = 'Axe'}, {id = 'pick', text = 'Pickaxe'}}},
        {id = 'food', text = 'Food', children = {{id = 'fish', text = 'Fish'}}},
    },
    expanded = {'tools'},
    onToggle = function(event)
        print(event.item .. ' is now ' .. (event.expanded and 'open' or 'closed') .. '.')
    end,
})
```

#### ui.table(properties)

A table shows rows of cells under a header. Columns with a `width` keep it, and the other columns share the rest, each one no narrower than its title. Columns that do not fit the table, such as at a large text scale, scroll sideways under a sideways wheel, the trackpad, a finger and the left and right keys on a row, and fade along the edges past which they continue. Once nothing is left to scroll that way, the next press of the key moves the focus on. Pressing a row selects it and reports `select`, with the row id as `item` and the quick clicks in one place as `clicks`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `columns` | list of columns | empty | The columns. |
| `rows` | list of rows | empty | The rows. |
| `selected` | string | none | The id of the highlighted row. |

A column is a table with these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | text | none | The header text. |
| `width` | number from 0 to 10000 | shared | A fixed width for the column, which grows with the text scale as the body text does. |
| `align` | string | `'start'` | The value `'start'`, `'center'` or `'end'` for the header and the cells. |

A row is a table with a unique `id` string and a `cells` list of texts, at most one per column. A row with fewer cells leaves its last columns empty. The table checks its rows and columns, and keeps what it had when they are wrong:

- A row with more cells than columns raises `The property "rows" of a "table" gives the row "<id>" <count> cells for <columns> columns.`. The same sentence names `columns` when only the columns change.
- A row without an id or cells raises `The property "rows" of a "table" must hold objects with an id and a list of cells.`.
- A repeated id raises `The property "rows" of a "table" uses the row id "<id>" more than once.`.
- An unknown column key raises `Unknown key "<key>" in "table.columns".`.
- A column width out of range raises `The property "columns" of a "table" has a width that is not a number from 0 to 10000.`.
- An unknown column alignment raises `The property "columns" of a "table" has an "align" other than "start", "center" or "end".`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.table{
    columns = {{text = 'Player'}, {text = 'Score', width = 160, align = 'end'}},
    rows = {
        {id = 'ana', cells = {'Ana', 1200}},
        {id = 'bia', cells = {'Bia', 950}},
    },
    selected = 'ana',
})
```

#### ui.slotGrid(properties)

A slot grid is a grid of square slots that hold pictures and counts, such as an inventory, a chest or a hotbar. Every slot takes the focus. A click or a tap selects a slot and reports `select`, with the slot id as `item` and the quick clicks in one place as `clicks`. The player moves items between slots:

- The pointer drags the item of a slot onto another slot, or onto any slot grid or draggable list, in the same GUI or another one.
- A finger picks an item up once it held it for the theme `longPressDuration`.
- The slot follows the pointer above every GUI with its picture and its count, and its item stays faint in its place. An item that nothing takes glides back.
- A dragged item near an end of a `scroll` or a `collection` around it scrolls that area.
- The keyboard, gamepads and remotes carry an item. Accept picks the focused slot up, the focus moves, and accept drops it on another slot. Accept on the carried slot, or `uiCancel`, puts it back, and so does a grid that no longer has the slot.

The grid only reports moves, so the app moves its items and sets the new slots. Picking up reports `dragStart`, with the slot id as `item`. A drop reports `drop` on the node it lands on. Its `item` is the slot or row it lands on, which the end of a list leaves out. Its `source` is the id of the node the item left, and `sourceItem` is its slot or row there.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `slots` | list of slots | empty | The slots, in reading order. |
| `columns` | integer from 1 to 64 | `4` | The slots in each row. |
| `slotSize` | number from 1 to 1024 | theme `slotSize` | The width and height of each slot. |
| `gap` | number from 0 to 1024 | half the theme `itemSpacing` | The space between slots. |
| `selected` | string | none | The id of the highlighted slot. |
| `draggable` | boolean | `true` | Lets the player drag and carry items. Without it, accept selects a slot. Slots take the drops of payloads whose type `accepts` names, `'item'` by default. |

A slot is a table with a unique `id` string and these optional keys: `image`, `count`, `accessibilityLabel` and `enabled`. The `accessibilityLabel` is what screen readers say that the slot holds, such as `Potion`, before its count. Nothing draws it, so give one to every slot, an empty one included. The `count` is text drawn on a dark pill in the bottom corner on the end side, in the theme colors `tooltip` and `onTooltip`, so it reads over any picture. Slots without an id raise `The property "slots" of a "slotGrid" must hold objects with an id.`. A repeated id raises `The property "slots" of a "slotGrid" uses the slot id "<id>" more than once.`. An unknown key raises `Unknown key "<key>" in "slotGrid.slots".`.

```lua
local ui = require('haylen.ui')

local bag = {wood = 12, stone = 4}
local order = {'wood', 'stone', 'empty1', 'empty2'}

local function slots()
    local list = {}
    for index, name in ipairs(order) do
        list[index] = {id = name, image = bag[name] and ('items/' .. name .. '.png') or nil, count = bag[name]}
    end
    return list
end

local inventory = ui.mount(ui.slotGrid{id = 'bag', columns = 4, slots = slots(), onDrop = function(event)
    local from, to
    for index, name in ipairs(order) do
        if name == event.sourceItem then from = index end
        if name == event.item then to = index end
    end
    if event.source == 'bag' and from and to then
        order[from], order[to] = order[to], order[from]
        event.gui:set('bag', {slots = slots()})
    end
end})
```

#### ui.collection(properties)

A collection shows any number of items of several types, in a vertical or horizontal list, in a grid or in a staggered grid that scrolls along one axis. It builds cells from the templates of its types and binds them to the items in view. As the player scrolls, it reuses the cells for other items. So its cost follows the visible items, not the item count, and a list of a hundred thousand items costs about what a list of a hundred does. The [long lists guide](../ui/ui.md#long-lists) explains how it works and what it costs.

The app gives a collection its items through the [`UiCollection`](#uicollection) that [`gui:collection(id)`](#guicollectionid) returns: as a Lua list with `setItems`, or in pages with `setPages`. The section [Collections](#collections) describes types, templates and bindings. The one child of the node, such as an `emptyState`, shows while the collection has no items.

A vertical collection is as long as its content within its size bounds, like `scroll`. So it needs a `height`, a `maxHeight` or `grow` to scroll, and it fills the width it gets. A horizontal collection needs a `width`, or `grow` along a row. It is as tall as its `height`, or as the tallest cell it has measured. That height never shrinks as the person scrolls, and starts again from the cells in view once the theme, the fonts, the text scale, the direction or the language of the UI changes.

The player scrolls a collection in these ways:

- The wheel and the trackpad scroll the collection under the pointer along its axis. A horizontal one scrolls with a sideways gesture, or with Shift and the mouse wheel. A gesture across its axis scrolls the area around it.
- A finger drags it along its axis and flings it when it lets go. Past its ends it stretches, with a resistance that grows the farther it goes.
- With `scrollbar`, the [scroll bar](#scroll-bars), in its lane on the end edge, drags and pages it. The cells leave room for the lane from the frame after the items grew longer than the view. A horizontal collection adds the lane to its height.
- The focus scrolls the item that takes it into view.
- The mouse does not drag the content, as in the lists of desktop platforms.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `types` | object | required | The item types mapped to their definitions, as [types and templates](#types-and-templates) describes. |
| `axis` | string | `'vertical'` | The scroll axis, `'vertical'` or `'horizontal'`. |
| `layout` | string | `'linear'` | The value `'linear'` places one item per line. The value `'grid'` places cells in lanes across the axis, in lines as long as their longest cell. The value `'staggered'` places each cell at the end of the lane that ends first, at its own length, as a wall of pictures of different heights does. |
| `lanes` | integer from 1 to 64 | `2` | The cells across the axis of a grid or a staggered grid: the columns of a vertical grid, or the rows of a horizontal one. |
| `minCellSize` | number from 0 to 10000 | `0` | Above zero, a grid or a staggered grid fits as many lanes as hold cells at least this long across, instead of `lanes`. |
| `cellAspect` | number from 0 to 100 | `0` | Above zero, the cells of a `'grid'` that span less than the whole line are this many times as long along the axis as across. So they need no measuring. The cells of a staggered grid keep their own lengths. |
| `gap` | number from 0 to 10000 | theme `itemSpacing` | The space between lines and between lanes. |
| `padding` | insets | `0` | The space between the edges of the view and the content. It scrolls with the content. |
| `placeholder` | string | none | The type that shows the items of pages that did not load yet. Without it, those items take the theme `listRowHeight` and draw nothing. |
| `stickToEnd` | boolean | `false` | Lays short content against the end edge. While the view is at the end, it stays at the end as items arrive, as a chat does. |
| `snap` | string | `'none'` | Where the content lands: `'item'` on the start of an item, `'center'` with an item in the center and `'page'` on whole views. A release glides on to the place nearest to where its speed takes it, in one motion. A flick reaches at least the next item, and turns one page. |
| `scrollPhysics` | string | theme `scrollPhysics` | How the content flings and what it does past its ends, as [scroll physics](#scroll-physics) describes. |
| `penScrolls` | boolean | `true` | Lets a pen that touches the screen scroll the content as a finger does. With `false`, a pen there is [precise](#pens-in-the-ui). |
| `scrollbar` | boolean | `false` | Shows a scroll bar while the content is longer than the view, for a list whose position matters, such as a log or a long table. It fades while the content rests after touch input, and its lane stays. Without it, the cells take the whole width. |
| `cacheAhead` | number from 0 to 4 | `0.5` | The lengths of the view bound ahead in the direction of scrolling, so items show bound when they arrive. |
| `cacheBehind` | number from 0 to 4 | `0.5` | The lengths of the view behind the direction of scrolling where cells that left the view stay bound, so a scroll back shows them without binding them again. |
| `poolSize` | integer from 0 to 256 | `8` | The detached cells each type keeps for reuse between frames. |
| `selection` | string | `'none'` | The values `'single'` and `'multiple'` let presses select items. |
| `selected` | list of strings | empty | The ids of the selected items. The player changes the selection afterwards, and setting it again replaces it. |
| `selectionFollowsFocus` | boolean | `false` | With single selection, selects the item that takes the focus, as TV lists do. |
| `focusAlign` | string | `'nearest'` | Where an item that takes the focus scrolls to. The value `'nearest'` only brings it into view, and `'start'`, `'center'` and `'end'` align it with that part of the view. |
| `rememberFocus` | boolean | `false` | A move that enters the collection from outside lands on the item that had the focus there last, while that item is near the view, instead of on the nearest item. |
| `refreshable` | boolean | `false` | Lets a finger pull a vertical collection down past its start to [refresh](../ui/ui.md#pull-to-refresh) it. |
| `refreshing` | boolean | `false` | Whether a refreshable collection refreshes, which holds its rows under the busy ring. A pull sets it, the app may set it too, and the app sets it back to `false` with `gui:set` when the refresh ends. |
| `endThreshold` | integer from 0 to 10000 | `5` | How many items from either end `endReached` and `startReached` report. |
| `animateChanges` | boolean | `true` | Slides the items that a change moves, fades in the items it inserts and fades out the items it removes, for the items in view. An inserted item never shows under an item that moves: it slides in with the item before it, such as a new row at the end of a feed whose rows move up, and it fades in once no moving item covers its place. |
| `reorderable` | boolean | `false` | Lets the player move items to other places, as [reordering](#reordering) describes. |

The common properties apply too. The property `focusWrap` along the axis wraps the focus from the last item to the first and back, even when they do not show. The property `focusScope` keeps the focus inside the collection.

Indices count from 1 in every event.

| Event | Values | When |
| --- | --- | --- |
| `select` | `item`, `index`, `clicks`, and `selected` unless `selection` is `'none'` | The player pressed an interactive cell with the pointer, a tap or accept, or the focus moved to an item that was not selected while `selectionFollowsFocus` is on. In multiple selection, a press flips the selection of the item. A press on the selected item of a single selection reports it again. The value `clicks` counts the quick clicks in one place, `2` for a double click, and is `1` for accept and the focus. |
| `itemFocus` | `item`, `index` | The focus moved to another item of the collection. |
| `visibleChange` | `first`, `last` | The indices of the first and last items in view changed. It reports at most once per frame. |
| `scrollStart` | `offset` | The content starts to move, for a collection with a handler for it. |
| `offsetChange` | `offset`, `maxOffset` | The content moved, at most once per frame, for a collection with a handler for it. The offset lies between `0` and `maxOffset`, and past them while the content bounces. |
| `scrollEnd` | `offset`, `item` | Scrolling by the player or a `scrollTo` came to rest, with the first item in view whole. |
| `endReached`, `startReached` | `count` | The items in view came within `endThreshold` items of the end or the start. It reports once per item count, so an app appends a page at a time. |
| `refresh` | none | The finger let go of a pull past the theme `refreshDistance`. |
| `fail` | `first`, `count`, `code`, `message` | The promise of a page of [`collection:setPages`](#collectionsetpagesoptions) rejected, with the items it left out and the reason. The page loads again by itself. |
| `dragStart` | `item`, `index` | The player lifted an item of a reorderable collection with the pointer, or picked it up with accept. |
| `reorder` | `item`, `from`, `to` | The player dropped the item that was at `from` on the place `to` of a reorderable collection. The call `collection:move(event.from, event.to)` makes the move. |
| the event of a part | its values, `part`, `cell` | A part of a cell reported it, such as `click` of a button or `change` of a toggle. The value `part` is the name of the part, and `cell` is a table with the `item`, `index` and `type` of the item it shows. |

Every event of a part arrives on the collection. So a handler such as `onClick` on the collection answers the buttons of every cell, and tells them apart by `event.part` and `event.cell.item`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'quests', height = 640, selection = 'single', types = {
    quest = {template = ui.row{gap = 16,
        ui.label{part = 'name', bind = {text = 'name'}, grow = 1},
        ui.button{part = 'track', text = 'Track'},
    }},
}, onSelect = function(event)
    print('Opened ' .. event.item .. '.')
end, onClick = function(event)
    print('Tracking ' .. event.cell.item .. ' from the part ' .. event.part .. '.')
end, ui.emptyState{title = 'No quests yet'}})

gui:collection('quests'):setItems({{id = 'q1', name = 'Find the lighthouse'}, {id = 'q2', name = 'Build a raft'}})
```

#### ui.dataGrid(properties)

A data grid shows the rows of a list of the app under a header of columns. It is a [`collection`](#uicollectionproperties) whose one type of rows its columns make, so it binds only the rows in view, and a grid of a hundred thousand rows costs about what a grid of a hundred does. The app gives it its rows through the [`UiCollection`](#uicollection) that [`gui:collection(id)`](#guicollectionid) returns, with `setItems` or `setPages`, and each column shows the field of each item that its `key` names. The one child of the node, such as an `emptyState`, shows under the header while the grid has no rows. The [tools guide](../ui/tools.md#data-grids) explains how the parts fit together.

The header is a band above the rows, not an item, so index 1 is the first row in every event and method of the grid. Columns with a `width` keep it, and the other columns share the rest, each one no narrower than its `minWidth`. The titles stand over the cells of their columns, beside the lane of the scroll bar while it shows. Pinned columns stay at the start of every row, and the others scroll sideways while they are wider than the grid.

A press on the title of a sortable column reports `sort`, with the `key` of the column as `column` and whether the rows go from the highest value down as `descending`. A press on the title of the column that the rows go by from the lowest value asks for the highest first, and any other press asks for the lowest first. The grid never orders its rows itself. The app orders its list, sets it again and sets `sortColumn` and `sortDescending`, which the header shows with an arrow. A new order keeps the row at the top of the view in place, as every change of the list does, and [`scrollTo(1)`](#collectionscrolltotarget-options) brings the view back to the first row. The title of every sortable column takes the focus, and screen readers read it as a button that is selected while the rows go by its column.

A drag of the end of a title resizes its column, and a drag of a title moves its column among the other columns of its group, the pinned columns or the others, so the drag sorts nothing. A filterable column shows a field under its title, which takes the title as its placeholder, and typing into it reports `filter`. The grid filters nothing itself, so the app filters its list and sets it again.

A column with `editable = true` changes in place. A press on the mark of a check cell turns it. A press on another editable cell that is already selected, or on any editable cell of a grid that selects nothing, opens a field over the cell, or the list of the options of a choice column, as accept does on the focused cell. Enter, a pick from the list, leaving the field or scrolling its row out of the view reports `edit` with the new value, unless it equals the value the cell started from. A number column keeps its field open while its text does not read as a number, and reads decimals after a point or a comma. The grid shows the values of the list, so the app writes the new value into its item and replaces it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `columns` | list of columns | required | The columns, at least one. The person resizes and moves them afterwards, and setting them again replaces them. |
| `filters` | table | empty | The texts of the filters by the keys of their columns, each a filterable column. The person types into them afterwards. |
| `sortColumn` | string | none | The `key` of the column whose title shows the arrow of the order. |
| `sortDescending` | boolean | `false` | Points the arrow down, for rows that go from the highest value down. |
| `selectionUnit` | string | `'row'` | The value `'row'` selects whole rows, and `'cell'` selects one cell of a row. |
| `selectedColumn` | string | none | The `key` of the column of the selected cell, in a grid that selects cells. The person changes it afterwards. |

It takes the properties of a collection that choose how it scrolls, selects, takes the focus, refreshes and shows changes: `padding`, `stickToEnd`, `snap`, `scrollPhysics`, `penScrolls`, `scrollbar`, `cacheAhead`, `cacheBehind`, `poolSize`, `selection`, `selected`, `selectionFollowsFocus`, `focusAlign`, `rememberFocus`, `refreshable`, `refreshing`, `endThreshold`, `animateChanges` and `reorderable`. Its part `header` styles the band of the titles, `cell` the field that edits a cell, and `box` and `mark` the check marks of check columns.

In a grid that selects cells, a press selects its cell and `select` reports the `key` of its column as `column` next to `item`. Left and right move the focus along the cells of the focused row in the order the columns show and scroll the column of the focused cell into view, while in a grid of rows they scroll the columns sideways. At the first and the last column, the next press moves the focus out of the grid.

It reports every event of a collection besides these.

| Event | Fields | When |
| --- | --- | --- |
| `sort` | `column`, `descending` | The person pressed the title of a sortable column. |
| `filter` | `column`, `text` | The person changed the text of the filter of a column. |
| `resizeColumn` | `column`, `width` | The person resized a column. |
| `moveColumn` | `column`, `index` | The person moved a column to the place `index` among the columns, from 1. |
| `edit` | `item`, `index`, `column`, `text`, `number`, `checked` | The person changed a cell: `text` for a text or choice column, `number` for a number column and `checked` for a check column. |

A column is a table with these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `key` | string | required | The field of each item that the column shows, unique in the grid. Keys that start with `#` belong to the engine. |
| `text` | text | none | The title. |
| `width` | number from 0 to 10000 | shared | A fixed width for the column, which grows with the text scale as the body text does. |
| `minWidth` | number from 0 to 10000 | `0` | The narrowest that sharing the rest makes the column, which grows with the text scale as the body text does. A column without a `width` is never narrower than its title with the arrow of the sort. |
| `align` | string | `'start'`, or `'end'` for a number column | The value `'start'`, `'center'` or `'end'` for the title and the cells. |
| `pin` | string | `'none'` | The value `'start'` keeps the column at the start of every row while the others scroll sideways. A pinned column needs a `width`. |
| `resizable` | boolean | `true` | Lets a drag of the end of the title resize the column. |
| `movable` | boolean | `true` | Lets a drag of the title move the column. |
| `filterable` | boolean | `false` | Shows a field for a filter under the title. |
| `sortable` | boolean | `true` | Lets a press on the title report `sort`. |
| `type` | string | `'text'` | The value `'text'`, `'number'`, `'check'` for a check mark of a boolean or `'choice'` for one of the `options`. |
| `options` | list of strings | none | The values a choice column takes, which it needs. |
| `editable` | boolean | `false` | Lets the person change the cells in place. |

The grid checks its columns:

- A grid without columns raises `The property "columns" of a "dataGrid" must hold at least one column.`.
- A column without a key raises `The property "columns" of a "dataGrid" must hold objects with a non-empty string key.`.
- A repeated key raises `The property "columns" of a "dataGrid" uses the key "<key>" more than once.`.
- A key that starts with `#` raises `The property "columns" of a "dataGrid" uses the key "<key>", but keys that start with "#" belong to the engine.`.
- A width out of range raises `The property "columns" of a "dataGrid" has a width that is not a number from 0 to 10000.`, and a minimum width out of range raises `The property "columns" of a "dataGrid" has a minimum width that is not a number from 0 to 10000.`.
- An unknown alignment raises `The property "columns" of a "dataGrid" has an "align" other than "start", "center" or "end".`.
- An unknown pin raises `The property "columns" of a "dataGrid" has a "pin" other than "start" or "none".`, and a pinned column without a width raises `The property "columns" of a "dataGrid" pins the column "<key>", which needs a width.`.
- A flag that is not a boolean raises `The property "columns" of a "dataGrid" gives "<flag>" a value that is not a boolean.`.
- An unknown type raises `The property "columns" of a "dataGrid" has a "type" other than "text", "number", "check" or "choice".`.
- Options of a column that is not a choice column raise `The property "columns" of a "dataGrid" gives options to the column "<key>", which is not a choice column.`, options that are not strings raise `The property "columns" of a "dataGrid" gives the column "<key>" options that are not a list of strings.`, and a choice column without options raises `The property "columns" of a "dataGrid" gives the choice column "<key>" no options.`.
- An unknown key raises `Unknown key "<key>" in "dataGrid.columns".`.
- Filters that are not a table raise `The property "filters" of a "dataGrid" must be a table of the texts of the filters by the keys of their columns.`, a filter that is not a string raises `The property "filters" of a "dataGrid" gives the column "<key>" a filter that is not a string.`, and a filter of a column that is not filterable raises `The property "filters" of a "dataGrid" names the column "<key>", which is not a filterable column.`.
- An unknown unit raises `The property "selectionUnit" of a "dataGrid" must be "row" or "cell".`.
- A `sortColumn` or a `selectedColumn` that no column has raises `The property "sortColumn" of a "dataGrid" names the column "<key>", which "columns" does not hold.`, with the name of the property, or names `columns` when only the columns change.

```lua
local ui = require('haylen.ui')

local files = {
    {id = 'notes', name = 'Notes', size = 12, kind = 'Text', shared = false},
    {id = 'photo', name = 'Photo', size = 2048, kind = 'Image', shared = true},
    {id = 'song', name = 'Song', size = 512, kind = 'Sound', shared = false},
}

local function sortFiles(event)
    table.sort(files, function(a, b)
        if event.descending then
            return a[event.column] > b[event.column]
        end
        return a[event.column] < b[event.column]
    end)
    event.gui:collection('files'):setItems(files)
    event.gui:set('files', {sortColumn = event.column, sortDescending = event.descending})
end

local function editFile(event)
    local file = files[event.index]
    if event.checked ~= nil then
        file[event.column] = event.checked
    else
        file[event.column] = event.number or event.text
    end
    event.gui:collection('files'):replace(event.index, file)
end

local gui = ui.mount(ui.dataGrid{id = 'files', height = 480, selection = 'single', selectionUnit = 'cell', onSort = sortFiles, onEdit = editFile, columns = {
    {key = 'name', text = 'Name', width = 200, pin = 'start', editable = true, filterable = true},
    {key = 'size', text = 'Size', type = 'number', width = 120},
    {key = 'kind', text = 'Kind', type = 'choice', options = {'Text', 'Image', 'Sound'}, editable = true, width = 160},
    {key = 'shared', text = 'Shared', type = 'check', editable = true, width = 100},
}, ui.emptyState{title = 'No files yet'}})

gui:collection('files'):setItems(files)
```

#### ui.treeTable(properties)

A tree table shows nested items that open and close, in rows of values under a header of columns. It is a [`collection`](#uicollectionproperties) of the rows that show, so it binds only the rows in view. Like `tree`, it takes its items from its property `items`, which it compares by id with the items it had, so the rows that stay keep their place, selection and focus.

Each item is a table with a unique `id` string, an optional `children` list of items, and the fields that the columns show, named by the `key` of each column. The first column leaves the room of the depth of each row, the theme `iconSize` for each level, with the arrow of an item that holds others in the last level. Pressing the arrow opens or closes the item and reports `toggle`, with the item id as `item` and the new state as `expanded`. Right opens and left closes the focused row, from the side where the UI starts. Pressing the rest of a row reports `select`, as in a collection. Its columns resize, move, pin and filter as those of a [`dataGrid`](#uidatagridproperties) do.

An item whose children the app has not given yet sets `hasChildren` and leaves out `children`. Once it opens, a row with a spinner shows under it, which takes no selection, and the table reports `loadChildren` with the item id as `item`, once until the item closes or its children arrive. The app gives the children in the item through `items`, and they take the place of the row that loads.

The indices of its events and of the [`UiCollection`](#uicollection) that [`gui:collection(id)`](#guicollectionid) returns count the rows that show, from the top, the rows that load among them. That `UiCollection` scrolls, moves the focus, reads and changes the selection and reads the view. Its `setItems` and `setPages` raise `The "treeTable" "<id>" shows the items of its property "items", so it takes no list or pages of items.`, and the methods that change a list raise `The collection "<id>" has no list of items. Give it one with "setItems".`, since the items come from the property.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `columns` | list of columns | required | The columns, at least one, with the keys of the columns of a [`dataGrid`](#uidatagridproperties) besides `sortable`, `type`, `options` and `editable`. |
| `filters` | table | empty | The texts of the filters of the filterable columns, as in a `dataGrid`. |
| `items` | list of items | empty | The items. |
| `expanded` | list of strings | none | The ids of the open items. The player opens and closes items afterwards, and setting it again replaces the open items. |

It takes the same properties of a collection as a `dataGrid`, and its part `header` styles the band of the titles. A GUI that builds the node again keeps the items that the player opened, unless the new node names `expanded`. It reports every event of a collection and the events `filter`, `resizeColumn` and `moveColumn` of a `dataGrid` besides these.

| Event | Fields | When |
| --- | --- | --- |
| `toggle` | `item`, `expanded` | The player opened or closed an item. |
| `loadChildren` | `item` | An open item that has children elsewhere asks for them. |

The table checks its items:

- An item without an id raises `The property "items" of a "treeTable" must hold objects with a non-empty string id.`.
- An id that starts with `#` raises `The property "items" of a "treeTable" uses the item id "<id>", but ids that start with "#" belong to the engine.`.
- A repeated id anywhere in the tree raises `The property "items" of a "treeTable" uses the item id "<id>" more than once.`.
- A `hasChildren` that is not a boolean raises `The property "items" of a "treeTable" gives the item "<id>" a "hasChildren" that is not a boolean.`.
- Children that are not a list raise `The property "items" of a "treeTable" gives the item "<id>" children that are not a list of items.`.
- A field that starts with `#` raises `The property "items" of a "treeTable" gives the item "<id>" the field "<field>", but fields that start with "#" belong to the engine.`.
- Items nested deeper than 64 levels raise `The property "items" of a "treeTable" nests items deeper than 64 levels.`.
- A value of `expanded` that is not a list of strings raises `The property "expanded" of a "treeTable" must be a list of item ids.`.

```lua
local ui = require('haylen.ui')

local items = {
    {id = 'docs', name = 'Documents', size = 2, children = {
        {id = 'plan', name = 'Plan', size = 1},
        {id = 'notes', name = 'Notes', size = 1},
    }},
    {id = 'cloud', name = 'Cloud', size = 0, hasChildren = true},
}

local gui
gui = ui.mount(ui.treeTable{id = 'files', height = 480, expanded = {'docs'}, items = items, columns = {
    {key = 'name', text = 'Name'},
    {key = 'size', text = 'Size', width = 120, align = 'end'},
}, onToggle = function(event)
    print(event.item .. ' is now ' .. (event.expanded and 'open' or 'closed') .. '.')
end, onLoadChildren = function(event)
    items[2].children = {{id = 'backup', name = 'Backup', size = 4}}
    gui:set('files', {items = items})
end})
```

### Tools

Tools kinds build editors, such as the editor of a cutscene, a level or a sound, the inspector that edits the properties of what they pick and the palette that runs their commands. The [tools guide](../ui/tools.md) shows them with the data grid and the tree table.

#### ui.timeline(properties)

A timeline lays clips and keys along tracks of time, from zero to its `duration` in seconds, under a playhead at its `time`. A ruler of seconds runs along the top, with marks as far apart as their labels need, and each track takes a row of the theme `listRowHeight` below it, with its label in the `labelWidth` on the left. It reads from left to right in every interface unless its `direction` is `'inherit'`, as [right-to-left interfaces](#right-to-left-interfaces) describe. A clip is a rounded bar from its `start` for its `length`, in its `color` or in the colors of the palette by track, with its text inside, and a key is a diamond at its `time`. The timeline fills the width it gets and is as tall as its ruler and its tracks.

A press or a drag on the ruler moves the playhead and reports `seek`, as a tap on an empty place of a lane does. A drag of a clip moves it along its track and onto the track under the pointer, a drag of either end of a clip changes that end alone, and a drag of a key moves it along its track. Each move snaps to whole steps of `snapStep` seconds when it is set, stays within the duration, shows at once and reports its event as the press ends. A tap on a clip or a key picks it, which an outline shows. A `zoom` above 1 makes the lanes that many times longer than the timeline, and they then scroll sideways under the wheel, the trackpad and a finger, fading along the edges past which they continue, while the labels stay.

The timeline takes the focus as a whole. Up and down pick the clips and keys of each track in the order of their times, or nothing before the first, and move the focus on past either end, and left and right move the one picked by one step, or the playhead while nothing is picked. A step is `snapStep`, or a hundredth of the duration without one. Screen readers read the timeline as a slider of the playhead, with its `text` as the label and the time as the value, and read the text of each clip and key that shows in the lanes.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tracks` | list of tracks | empty | The tracks, at most 256, with at most 10000 clips and keys in all. The person moves clips and keys afterwards, and setting them again replaces them. |
| `duration` | number from 0.001 to 1000000 | `10` | The length of the timeline in seconds. |
| `time` | number | `0` | The time of the playhead, within the duration. The person moves it afterwards, and tweens animate it. |
| `zoom` | number from 1 to 1000 | `1` | How many times longer than the timeline its lanes are. |
| `snapStep` | number | `0` | The step in seconds that every move snaps to, or `0` for none. |
| `labelWidth` | number from 0 to 2000 | `120` | The width of the labels of the tracks, which grows with the text scale while the lanes keep half of the timeline. |

Its part `ruler` styles the band of the ruler. A track is a table with an `id` unique in the timeline, a `text` for its label and lists of `clips` and `keys`. A clip is a table with an `id`, a `start` and a `length` in seconds, and an optional `text` and `color`, and a key is a table with an `id`, a `time` in seconds and an optional `text`. The ids of the clips and keys are unique in the timeline.

| Event | Fields | When |
| --- | --- | --- |
| `seek` | `time` | The person moved the playhead. |
| `moveClip` | `clip`, `track`, `start` | The person moved a clip, to the track `track` from the time `start`. |
| `resizeClip` | `clip`, `start`, `length` | The person moved an end of a clip. |
| `moveKey` | `key`, `track`, `time` | The person moved a key. |

The timeline checks its tracks:

- Tracks that are not a list raise `The property "tracks" of a "timeline" must be a list.`, and more than 256 tracks raise `The property "tracks" of a "timeline" holds more than 256 tracks.`.
- A track without an id raises `The property "tracks" of a "timeline" must hold objects with a non-empty string id.`, and a repeated track id raises `The property "tracks" of a "timeline" uses the track id "<id>" more than once.`.
- Clips or keys that are not a list raise `The property "tracks" of a "timeline" gives the track "<id>" clips that are not a list.`, or the same with keys.
- A clip without an id, a start and a length raises `The property "tracks" of a "timeline" gives the track "<id>" a clip without a non-empty string id, a start and a length.`, and a key without an id and a time raises `The property "tracks" of a "timeline" gives the track "<id>" a key without a non-empty string id and a time.`.
- A negative start or a length that is not above zero raises `The property "tracks" of a "timeline" gives the clip "<id>" a start below zero or a length that is not above zero.`, and a negative time raises `The property "tracks" of a "timeline" gives the key "<id>" a time below zero.`.
- A color that does not parse raises `The property "tracks" of a "timeline" gives the clip "<id>" a color that is not a color such as "#FF2E7D32".`.
- An id that two clips or keys share raises `The property "tracks" of a "timeline" uses the id "<id>" for more than one clip or key.`, and more than 10000 clips and keys raise `The property "tracks" of a "timeline" holds more than 10000 clips and keys.`.
- A clip or a key past the end raises `The property "tracks" of a "timeline" leaves the clip "<id>" past the end of "duration".`, or the same with the key, or names `duration` when only the duration changes.
- An unknown key raises `Unknown key "<key>" in "timeline.tracks".`, or names `timeline.tracks.clips` or `timeline.tracks.keys`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.timeline{id = 'cut', duration = 30, snapStep = 0.5, zoom = 2, accessibilityLabel = 'Cutscene', tracks = {
    {id = 'camera', text = 'Camera', clips = {
        {id = 'wide', start = 0, length = 8, text = 'Wide shot'},
        {id = 'close', start = 8, length = 6, text = 'Close up', color = '#FFE0A030'},
    }},
    {id = 'sound', text = 'Sound', keys = {{id = 'thunder', time = 12, text = 'Thunder'}}},
}, onMoveClip = function(event)
    print(event.clip .. ' now starts at ' .. event.start .. ' on ' .. event.track .. '.')
end, onResizeClip = function(event)
    print(event.clip .. ' now lasts ' .. event.length .. ' seconds.')
end})

gui:set('cut', {time = 4})
```

#### ui.commandPalette(properties)

A command palette is a field that finds commands by their text over the list of the commands that match, as the palette of an editor that runs any of its commands from the keyboard. The field takes the theme `controlHeight` at the top, and each command takes a row of the theme `listRowHeight` below it, with its `text` on the side where the UI starts and its `group` and `shortcut` dimmed toward the end. The palette fills the width it gets and is as tall as its field and a row for each command, up to eight rows. The rows that do not fit scroll under the wheel, the trackpad and a finger, and fade along the edges past which they continue.

A command matches the `query` when its text, in the language that the palette shows, holds the characters of the query in order, without regard to case. The best match comes first: a character that starts the text or a word and characters that follow each other weigh most, and commands of the same score keep their order. With an empty query, the list shows the commands of `recent` first, in their order, and then the others in the order of `commands`. Every change of the query, the commands, the recent commands or the language ranks the list again and puts the highlight on the first row.

The palette takes the focus through its field, which edits once it has the focus, as with `autofocus`. Up and down move the highlight, from the arrow keys of a keyboard and the directions of a gamepad or a remote while the field edits, and from the focus while the field has it without editing. Return, or the accept of a gamepad or a remote while the field edits, runs the highlighted command, and a press on a row runs its command. A run reports `run`, plays the press sound and moves the command to the front of `recent`, within `recentLimit`. Escape or the cancel of a gamepad or a remote while the field edits reports `cancel`. A command with `enabled = false` shows dimmed and never runs. On Apple platforms, Android and the web, the native field of the platform keeps the arrow keys of a keyboard while the field edits, as the [tools guide](../ui/tools.md#command-palettes) explains. Screen readers read the palette as a group named by its `placeholder`, with the field as a text field and the rows that show as the buttons of a list, which run their commands.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `commands` | list of commands | empty | The commands, at most 10000. Setting them again ranks the list again. |
| `query` | string | `''` | The text of the field, which the list matches. The person types it afterwards. |
| `recent` | list of strings | empty | The ids of the commands that ran last, the newest first, at most 50 and at most `recentLimit`. Ids that no command has stay and show nothing. The person changes it by running commands. |
| `recentLimit` | integer from 0 to 50 | `5` | How many ids `recent` keeps. |
| `placeholder` | text | `{key = 'haylen.ui.commandPlaceholder'}` | What the empty field shows, which screen readers read as the name of the palette. It reads `Type a command` until the app [translates it](../core/localization.md#texts-of-the-interface). |

A command is a table with an `id` unique in the palette, a `text` that its row shows and that the query matches, and an optional `group` text, `shortcut` string and `enabled` boolean, `true` by default.

| Event | Fields | When |
| --- | --- | --- |
| `run` | `command` | The person ran the command with this id, with return, the accept of a gamepad or a remote, or a press on its row. |
| `cancel` | none | The person cancelled the field while it edited, such as with escape. |

The palette checks its commands:

- Commands that are not a list raise `The property "commands" of a "commandPalette" must be a list.`, and more than 10000 commands raise `The property "commands" of a "commandPalette" holds more than 10000 commands.`.
- A command without an id raises `The property "commands" of a "commandPalette" must hold objects with a non-empty string id.`, and a repeated id raises `The property "commands" of a "commandPalette" uses the command id "<id>" more than once.`.
- A command without a text raises `The property "commands" of a "commandPalette" gives the command "<id>" no text.`.
- A shortcut that is not a string raises `The property "commands" of a "commandPalette" gives the command "<id>" a shortcut that is not a string.`, and an `enabled` that is not a boolean raises `The property "commands" of a "commandPalette" gives the command "<id>" an "enabled" that is not a boolean.`.
- An unknown key raises `Unknown key "<key>" in "commandPalette.commands".`.
- A `recent` that is not a list of non-empty strings raises `The property "recent" of a "commandPalette" must be a list of command ids.`, and more than 50 ids raise `The property "recent" of a "commandPalette" holds more than 50 command ids.`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.commandPalette{id = 'commands', autofocus = true, recent = {'save'}, commands = {
    {id = 'open', text = 'Open project', group = 'File', shortcut = 'Ctrl+O'},
    {id = 'save', text = 'Save', group = 'File', shortcut = 'Ctrl+S'},
    {id = 'build', text = 'Build the level', group = 'Level'},
    {id = 'publish', text = 'Publish', enabled = false},
}, onRun = function(event)
    print('Run the command ' .. event.command .. '.')
end, onCancel = function()
    print('The person closed the palette.')
end})

gui:set('commands', {query = 'bu'})
print(gui:get('commands').recent[1])
```

#### ui.inspector(properties)

An inspector shows the properties of an object in rows, each with its label in the `labelWidth` on the side where the UI starts and the editor of its type after it, as the panel of an editor that shows what the person picked. Properties of one `group` follow a section title of the group, and a property with a `unit` shows it after its editor. The inspector fills the width it gets and keeps the height that its common properties give it, and its rows scroll under the wheel, the trackpad and a finger, fading along the edges past which they continue.

The editor of a row comes from the property editors of the engine: the newest editor that [`ui.addPropertyEditor`](#uiaddpropertyeditordefinition) added for the name of the property, then the newest one for its type, and the editor of JSON text for a type that no editor takes. The engine gives every type below an editor.

| Type | Value | Editor |
| --- | --- | --- |
| `boolean` | boolean | A toggle. |
| `integer` | integer | A number field of whole numbers. |
| `number` | number | A slider over the range, when the property has one, and a number field. |
| `string` | string | A text field. |
| `choice` | one of `choices` | A combo of the choices. |
| `color` | color string, such as `'#ff8800'` | A color field. |
| `vec2`, `vec3`, `vec4`, `quat` | list of 2, 3 or 4 numbers | A number field for each component. |
| `paint`, `edges`, `corners`, `shadow`, `border` | the value of a style, as [styles](#styles) writes it | The fields of the parts of the value. |

A change of an editor writes the new value into `values` and reports `edit`, once a frame. A change that makes no value, such as a component left empty, shows the value of the property again. A text that is no value yet, such as a color of a style that the person is still typing, stays in its field with a sentence under it that says what the field takes, while `values` keeps the last value and no `edit` comes. So the values of the types `paint`, `edges`, `corners`, `shadow` and `border` are always ones that [`gui:setStyle`](#guisetstyleid-style) takes. The changes of one property that follow each other within half a second make one step of undo, so a drag of a slider undoes at once. The commands `undo` and `redo` of [`gui:command`](#guicommandid-name-arguments) step back and forth through the edits, and setting `properties` again forgets them. Screen readers read the inspector as a scroll area, with the label of each row and then the controls of its editor.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `properties` | list of properties | empty | The properties that the rows show, in their order, at most 1000. |
| `values` | table | empty | The value of each property by its name, which must fit its type. A property without a value shows its editor empty. The person changes it through the editors. |
| `labelWidth` | number from 0 to 10000 | `160` | The width of the labels of the rows, in design units. |

A property is a table with a `name` unique in the inspector, which does not start with `#`, a `type`, an optional `label` text, which is the name without it, an optional `group` text, an optional `hint` text, which the label of the row shows as its tooltip, `readOnly`, `true` for a value that its editor shows and the person cannot change, an optional range of `min` and `max` with an optional `step`, an optional `unit` string and, for a property of the type `choice`, its `choices`, a list of strings.

| Event | Fields | When |
| --- | --- | --- |
| `edit` | `property`, `action`, `canUndo`, `canRedo` | The value of the property changed by an editor, with the action `'edit'`, or by an undo or a redo, with the action `'undo'` or `'redo'`. The fields `canUndo` and `canRedo` tell whether the commands have a step to take. |

The inspector checks its properties and values:

- Properties that are not a list raise `The property "properties" of an "inspector" must be a list of properties.`, and more than 1000 properties raise `The property "properties" of an "inspector" holds more than 1000 properties.`.
- A property without a name raises `The property "properties" of an "inspector" must hold objects with a non-empty string name.`, a repeated name raises `The property "properties" of an "inspector" names the property "<name>" more than once.`, and a name that starts with `#` raises `The property "properties" of an "inspector" names the property "<name>", but names that start with "#" belong to the engine.`.
- A property without a type raises `The property "properties" of an "inspector" gives the property "<name>" no type, such as "number" or "color".`, and a property of the type `choice` without choices raises `The property "properties" of an "inspector" gives the property "<name>" of the type "choice" no "choices".`.
- A `readOnly` that is not a boolean raises `The property "properties" of an "inspector" gives the property "<name>" a "readOnly" that is not a boolean.`, a unit that is not a string raises `The property "properties" of an "inspector" gives the property "<name>" a unit that is not a string.`, and choices that are not a list of strings raise `The property "properties" of an "inspector" gives the property "<name>" choices that are not a list of strings.`.
- A `min`, `max` or `step` that is not a number raises `The property "properties" of an "inspector" gives the property "<name>" a "<key>" that is not a number.`, one of `min` and `max` without the other raises `The property "properties" of an "inspector" gives the property "<name>" one end of a range, so give it both "min" and "max".`, and a `min` above the `max` or a negative `step` raises `The property "properties" of an "inspector" gives the property "<name>" a range whose "min" is above its "max" or whose "step" is negative.`.
- An unknown key raises `Unknown key "<key>" in "inspector.properties".`.
- Values that are not a table of names raise `The property "values" of an "inspector" must map the names of properties to their values.`, and a value that does not fit the type of its property raises `The property "values" of an "inspector" gives the property "<name>" a value that its type "<type>" does not take.`.
- The commands `undo` and `redo` with arguments raise `The "undo" command of an "inspector" takes no arguments.` or `The "redo" command of an "inspector" takes no arguments.`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.inspector{id = 'boat', height = 400, properties = {
    {name = 'speed', type = 'number', group = 'Motion', min = 0, max = 10, unit = 'm/s'},
    {name = 'heading', type = 'number', group = 'Motion', min = 0, max = 360, step = 1, unit = '°'},
    {name = 'sail', type = 'choice', group = 'Look', choices = {'white', 'red', 'striped'}},
    {name = 'tint', type = 'color', group = 'Look'},
    {name = 'name', type = 'string', group = 'Look', readOnly = true},
}, values = {speed = 2, heading = 90, sail = 'white', tint = '#ff8800', name = 'Gull'},
onEdit = function(event)
    print('The ' .. event.property .. ' is now ' .. tostring(event.gui:get('boat').values[event.property]) .. '.')
end})

gui:command('boat', 'undo')
```

#### ui.addPropertyEditor(definition)

Adds an editor that inspectors use for the values of a type, or for the values of the properties of one name, and returns a [`Connection`](signal.md#connection) that removes it. The editor lasts until the connection disconnects or its owner ends, and the inspectors that show it change to the editor before it at once. The newest editor of a name or a type comes first, so an editor of an app takes the place of an editor of the engine.

The definition takes these keys:

| Key | Type | Meaning |
| --- | --- | --- |
| `type` | string | The type whose values the editor shows, such as `'number'` or a type of the app, such as `'percent'`. Give either `type` or `property`. |
| `property` | string | The name of the properties whose values the editor shows, whatever their type. |
| `cell` | node table | The template of the cell of the editor, whose nodes bind the fields that `show` returns with `bind`. It binds none of the fields of the row around it, `label`, `hint`, `unit`, `hasUnit` and `editable`. |
| `show` | function | Called as `show(field, value)` with the field and the value of a row, and returns the table of the fields that the cell binds. |
| `read` | function | Called as `read(field, current, changed, value)` when the person changed the field `changed` of the cell to `value`, and returns the new value of the property. A return of `nil` and a sentence refuses the change, and the row shows the current value again. |
| `accepts` | function | Optional. Called as `accepts(field, value)`, and returns whether the editor shows the value, so the editor before it shows the values it leaves. |
| `owner` | table or userdata | Optional. The owner that the editor ends with, the [default owner](events.md#owners) without it. |

The `field` table holds the `name` and the `type` of the property, `readOnly`, and the `min`, `max`, `step`, `unit` and `choices` that the property has. The functions run on the frame thread while the inspector lays out its rows and reads a change, so they compute their result and keep away from slow work.

These errors can happen:

- A definition without a cell raises `A property editor needs the node table of its cell in "cell".`, and one without `show` or `read` raises `A property editor needs the functions "show" and "read".`.
- A definition with both `type` and `property`, or neither, raises `A property editor edits either the values of a type or the values of a property, so give it one of "type" and "property".`.
- A cell that binds a field of the row raises `The template of a property editor binds the field "<field>", which belongs to the row of the tool around it.`.
- A `show` that returns no table raises `The "show" function of the property editor of "<name>" must return a table of the fields of its cell.` on the error screen.

```lua
local ui = require('haylen.ui')

-- Shows every number of the type "percent" as a slider from 0 to 100 over a value from 0 to 1.
local editor = ui.addPropertyEditor{type = 'percent',
    cell = ui.slider{min = 0, max = 100, step = 1, grow = 1, bind = {value = 'percent'}},
    show = function(field, value)
        return {percent = value * 100}
    end,
    read = function(field, current, changed, value)
        return value / 100
    end}

ui.mount(ui.inspector{id = 'sound', height = 200, properties = {{name = 'volume', type = 'percent'}}, values = {volume = 0.8}})
```

### Media

The media views show what a tool or an app looks at closely, as the [media views section of the tools guide](../ui/tools.md#media-views) explains.

#### ui.imageView(properties)

An image view shows an image to look at closely, such as a picture of the package, a texture or a render target that [`ui.addImage`](#uiaddimagename-source-options) names. At a `zoom` of 1 the image fits the view, whole inside it with `fit = 'contain'` or filling it with `fit = 'cover'`, and a larger zoom makes it that many times larger. The vertical wheel and the trackpad zoom in and out around the place under the pointer, and two fingers that pinch the view zoom around the middle between them and move the image with it. While the image is larger than the view, the mouse drags it and a finger moves it along each axis it spills over, while a finger that drags along another axis scrolls the area around the view. The image always covers the view along each axis it is larger than the view and stays in its middle along the others. Without a size of its own, the view takes the natural size of its image.

The view takes the focus as a whole, and while the image is larger than the view the arrow keys, a gamepad and a remote move it by a tenth of the view. Past the end of the image, the direction moves the focus on. It reports the pixel of the image under the mouse, or under the pointer that holds it, each time the pointer moves onto another one, with its color. The color comes from the pixels on the CPU in the same frame while the app keeps the image loaded as an `image` asset, which [`assets.loaded`](assets.md#assetsloadedpath-type-options) tells, and otherwise back from the GPU a frame or more later, which the field `delayed` of the event marks. A checkerboard shows through the transparent parts of the image, or the `background` color when the app gives one. A `channel` of `'red'`, `'green'`, `'blue'` or `'alpha'` shows that channel of the image alone as gray, where the alpha shows the opaque parts white over the checkerboard or the background. Screen readers read the view as an image, with its `text` as the label and the zoom as the value.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | string | `''` | The image, as `image` takes it. |
| `fit` | string | `'contain'` | How the image fits the view at a zoom of 1: `'contain'` or `'cover'`. |
| `zoom` | number from 1 to 64 | `1` | How many times larger than its fit the image shows. The person zooms afterwards, and tweens animate it. |
| `channel` | string | `'all'` | The channels that show: `'all'`, `'red'`, `'green'`, `'blue'` or `'alpha'`. |
| `background` | color | none | The color behind the image, in place of the checkerboard. |

| Event | Fields | When |
| --- | --- | --- |
| `zoom` | `zoom` | The person zoomed with the wheel, the trackpad or two fingers. |
| `pixel` | `x`, `y`, `color`, `delayed` | The pointer moved onto another pixel of the image, counted from 0 at its top left corner. The `color` is straight and written as `'#AARRGGBB'`, or `''` when the device could not read it back, and `delayed` is `true` when it came back from the GPU a frame or more later. |

```lua
local ui = require('haylen.ui')

local gui
gui = ui.mount(ui.column{
    ui.imageView{id = 'texture', image = 'art/tiles.png', width = 480, height = 320, accessibilityLabel = 'Tiles', onPixel = function(event)
        gui:set('where', {text = 'Pixel ' .. event.x .. ', ' .. event.y .. ' is ' .. event.color})
    end},
    ui.segmentedControl{id = 'channel', selected = 'all', items = {
        {id = 'all', text = 'All'}, {id = 'red', text = 'Red'}, {id = 'green', text = 'Green'}, {id = 'blue', text = 'Blue'}, {id = 'alpha', text = 'Alpha'},
    }, onChange = function(event)
        gui:set('texture', {channel = event.selected})
    end},
    ui.label{id = 'where', text = 'Pixel'},
})
```

#### ui.soundView(properties)

A sound view shows a sound file of the package with its waveform and plays it, such as a file that a tool previews or a recording that the person checks. A round button at its start plays and pauses the sound, the bars of the waveform after it show how loud each moment is, and the playhead moves along them as the sound plays, with the part that played in the accent color. A press on the waveform moves the playhead under it and follows the pointer while it drags, as the track of a slider does. The sound loads in the background, and its waveform measures on worker threads with [`sound:waveformAsync`](audio.md#soundwaveformasynccolumns-options), so a flat line shows until it arrives. The view is as tall as one and a half controls, and as wide as the room it gets up to 360 units.

The view takes the focus as a whole. Accept plays and pauses it, and left and right move the playhead by a twentieth of the sound. The voice plays through the audio bus that `bus` names until the person pauses it, the sound ends, the view stops drawing or its node goes, so a view that goes never leaves its sound playing. A sound that played to its end leaves the view paused at the start, unless `loop` repeats it. A change of `sound` stops the voice of the sound before it, and the new sound plays from `time` while `playing` stays `true`, while `bus` and `loop` apply from the next play. A file that does not load, and a bus that does not exist when the sound plays, stop the app with a sentence that names them. Screen readers read the view as a slider, with its `text` as the label and the playhead and the length as the value, such as `0:12 / 3:20`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sound` | string | `''` | The sound file, a path of the package `content/` folder. |
| `bus` | string | `'ui'` | The audio bus that the sound plays through, as [`audio.play`](audio.md#audioplaysound-options) names it. |
| `playing` | boolean | `false` | Whether the sound plays. The person changes it with the button, and the end of the sound sets it to `false`. |
| `time` | number from 0 | `0` | The playhead in seconds. The view moves it as the sound plays, and the person moves it on the waveform. |
| `loop` | boolean | `false` | Whether the sound repeats from its start when it ends. |

| Event | Fields | When |
| --- | --- | --- |
| `change` | `playing` | The person pressed the button, the sound played to its end or the view stopped drawing. |
| `seek` | `time` | The person moved the playhead, in seconds. |

```lua
local ui = require('haylen.ui')

local gui
gui = ui.mount(ui.column{
    ui.soundView{id = 'take', sound = 'audio/take-1.ogg', bus = 'sfx', accessibilityLabel = 'Take 1', onChange = function(event)
        gui:set('state', {text = event.playing and 'Playing' or 'Paused'})
    end},
    ui.label{id = 'state', text = 'Paused'},
})
```

#### ui.videoView(properties)

A video view shows a video file of the package and plays it with its sound, such as a clip that a tool previews or a trailer in a menu. The picture fits the view over black, whole inside it with `fit = 'contain'` or filling it with `fit = 'cover'`, and a bar of controls lies over the bottom of the picture: a round button that plays and pauses the video and a track that shows the playhead, with the part that played in the accent color. A press on the picture plays and pauses the video too, and a press on the track moves the playhead under it and follows the pointer while it drags, as the track of a slider does. The video decodes with the decoder of the platform through [`haylen.video`](video.md), ahead of the playback on worker threads, and without a size of its own the view takes the size of the video in pixels once it is ready.

The view takes the focus as a whole. Accept plays and pauses it, and left and right move the playhead by a twentieth of the video. The sound plays through the audio bus that `bus` names, and the video pauses when the view stops drawing and closes when its node goes, so a view that goes never leaves its video playing. A video that played to its end leaves the view paused on its last frame, unless `loop` repeats it, and the next play starts it from the start. A change of `video` closes the video before it, and the new one plays as soon as it is ready while `playing` stays `true`. A video that the platform cannot decode shows the reason inside the view and reports the event `fail`, while a bus that does not exist when the video opens stops the app with a sentence that names it. Screen readers read the view as a slider, with its `text` as the label and the playhead and the length as the value, such as `0:12 / 3:20`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `video` | string | `''` | The video file, a path of the package `content/` folder. |
| `bus` | string | `'music'` | The audio bus that the sound of the video plays through, which applies when the video opens. |
| `playing` | boolean | `false` | Whether the video plays. The person changes it with the button or the picture, and the end of the video sets it to `false`. |
| `time` | number from 0 | `0` | The playhead in seconds. The view moves it as the video plays, and the person moves it on the track. |
| `loop` | boolean | `false` | Whether the video repeats from its start when it ends. |
| `muted` | boolean | `false` | Whether the sound of the video is silent. |
| `volume` | number from 0 | `1` | The volume of the sound of the video, which tweens animate. |
| `controls` | boolean | `true` | Whether the bar of controls shows. Without it, a press anywhere on the picture plays and pauses the video. |
| `fit` | string | `'contain'` | How the picture fits the view: `'contain'` shows it whole, and `'cover'` fills the view and hides what spills over. |

| Event | Fields | When |
| --- | --- | --- |
| `change` | `playing` | The person pressed the button or the picture, the video played to its end or the view stopped drawing. |
| `seek` | `time` | The person moved the playhead, in seconds. |
| `load` | `path`, `width`, `height` | The video is ready, with its size in pixels. It reports only while the node has a handler for it. |
| `fail` | `path`, `code`, `message` | The video could not play, with the sentence of the reason. The `code` is `'unsupported'` when the platform has no decoder of its format, such as a Linux system without the plugins of GStreamer for it, and `'failed'` otherwise. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.videoView{video = 'videos/trailer.mp4', width = 640, height = 360, accessibilityLabel = 'Trailer', onFail = function(event)
    print('The trailer does not play: ' .. event.message)
end})
```

#### ui.runtimeView(properties)

A runtime view shows an embedded app of [`haylen.embedded`](embedded.md), which `runtime` names by its number, `runtime.id`, and hands it the input of the player, as the [embedded apps guide](../platform/embedded-apps.md#showing-it-in-a-gui) explains. With `fit = 'resize'` the view gives the app its own size, density and safe area, so the app lays out for the space that it has, and with `'contain'`, `'cover'` or `'fill'` the app keeps its size and its picture fits the view whole, fills it or stretches to it, over black and clipped to the view, while the view takes the size of the app without a size of its own. A view that names no app, or an app that was destroyed, shows nothing and takes no input.

The mouse, fingers and pens on the view reach the app in the pixels of its surface, with the hover of the mouse and the wheel, and the view claims every finger that goes down on it, so no area around it scrolls. A press on the view or the focus that moves onto it gives the app the focus, and while it has the focus the app hears every key, the characters they type and the gamepads, and its text fields edit through the text input of the system. The back button of the platform and the keys and actions that `keys` and `actions` name stay with the app around the view, which hears them through the events `key` and `action`. The focus that leaves the view releases every key, button and finger that went down in the app. The view shows the cursor that the app asks for while the pointer is over it, and screen readers read it as a play area with the title of the app as its label.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `runtime` | integer from 0 | `0` | The number of the embedded app, `runtime.id`, or `0` for none. |
| `fit` | string | `'resize'` | How the view and the app fit: `'resize'` gives the app the size of the view, `'contain'` shows the picture of the app whole, `'cover'` fills the view and hides what spills over, and `'fill'` stretches the picture to the view. |
| `alignX`, `alignY` | string | `'center'` | Where the picture of an app that keeps its size lies along each axis that it leaves room on or spills over: `'start'`, `'center'` or `'end'`. Start is the left of a left-to-right UI and the right of a right-to-left one, and the top along the vertical axis. |

```lua
local embedded = require('haylen.embedded')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local game = embedded.newRuntime(storage.root() .. '/projects/racer', {owner = self})
game:start()
ui.mount(ui.runtimeView{runtime = game.id, grow = 1, keys = {'escape'}, onKey = function(event)
    if event.down then
        game:pause()
    end
end}, {owner = self})
```

#### ui.modelView3d(properties)

A model view shows a 3D model of the package, a glTF file, and turns around it, such as a file that a tool previews or a product that a store shows from every side. The [3D renderer](../3d/graphics.md) draws the model into a picture of the size of the view in pixels, lit by a bright sky, a warm ground and a sun that casts shadows, and the camera starts above the front right of the model at the distance that shows the whole model. The model plays the animation that `animation` names in a loop, or its first animation without one, and a model without animations holds still. The sounds of the file stay silent. The model loads in the background and the background fills the view until it arrives, while the first frames of the app wait for it, so the splash screen never gives way to an empty view. The 3D graphics plugin adds the kind, so an app that removes that plugin, the UI or the nodes has no model view. A view without a size of its own is 240 units on a side.

A press of the mouse, a pen or a finger turns the camera around the model as it drags: across turns it around the model and down looks from higher above it, up to a steep angle above or under it. The vertical wheel and the trackpad zoom in as they scroll up, and two fingers zoom as they pinch, from twice the distance that shows the whole model to eight times nearer, and the camera glides to where they send it. The view takes the focus as a whole, and left and right turn the camera a step. A change of `model` loads the new model in a world of its own in place of the one before it, at the first turn and zoom. A model that does not load stops the app with `The model view could not show the model "<model>".` and the reason. Screen readers read the view as an image with its `text` as the label.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `model` | string | `''` | The glTF file, a path of the package `content/` folder, such as `'models/chair.glb'`. |
| `anisotropy` | integer | the `maxAnisotropy` of the device | The most samples of anisotropic filtering of the textures of the model, as the option of the asset type [`model3d`](assets.md#asset-types). |
| `animation` | string | `''` | The animation of the model that plays in a loop, or `''` for its first one. |
| `background` | color | `'#FF2A2F38'` | The opaque color behind the model, a dark slate by default. A color that lets what lies behind the view show through raises an error. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 12,
    ui.modelView3d{model = 'models/chair.glb', width = 320, height = 320, accessibilityLabel = 'Oak chair'},
    ui.modelView3d{model = 'models/fox.glb', animation = 'Run', background = '#FFE8E2D6', grow = 1, accessibilityLabel = 'Fox'},
})
```

#### ui.filePreview(properties)

A file preview shows a file of the package with the view of its asset type, so a file browser previews whatever file the person taps: an [`imageView`](#uiimageviewproperties) for a texture or a vector image, a [`soundView`](#uisoundviewproperties) for a sound, a [`videoView`](#uivideoviewproperties) for a video and a [`modelView3d`](#uimodelview3dproperties) for a 3D model, which take the file in their properties `image`, `sound`, `video` and `model`. The asset type comes from the extension of the file, as [`assets.load`](assets.md) finds it without a type. Plugins and apps add the views of other types with [`ui.addFilePreview`](#uiaddfilepreviewdefinition), such as a view of the levels of a game, and the newest view of a type shows its files. A file whose type has no view shows its name and `noPreviewText` in the middle of the node. The preview holds its view as its one child and takes its size, and a change of `file` builds the view of the new file. A preview with an empty `file` shows nothing.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `file` | string | `''` | The file, a path of the package `content/` folder. |
| `noPreviewText` | text | `{key = 'haylen.ui.noPreview'}` | What the preview says under the name of a file whose type has no view. It reads `This file has no preview.` until the app [translates it](../core/localization.md#texts-of-the-interface). |

```lua
local ui = require('haylen.ui')

local gui
gui = ui.mount(ui.row{
    ui.list{id = 'files', width = 200, items = {
        {id = 'art/island.png', text = 'Island'},
        {id = 'audio/waves.ogg', text = 'Waves'},
        {id = 'videos/intro.mp4', text = 'Intro'},
    }, onSelect = function(event)
        gui:set('preview', {file = event.item})
    end},
    ui.filePreview{id = 'preview', file = 'art/island.png', grow = 1},
})
```

#### ui.addFilePreview(definition)

Adds the view that file previews show the files of an asset type with, and returns a [`Connection`](signal.md#connection) that removes it. The view lasts until the connection disconnects or its owner ends, and the newest view of a type comes first, so a view of an app takes the place of a view of the engine. The previews that a GUI builds or that change their `file` afterwards take it.

| Key | Type | Meaning |
| --- | --- | --- |
| `type` | string | The asset type whose files the view shows, such as `'model3d'` or a type that a plugin adds. |
| `kind` | string | The component kind of the view, such as a kind of a plugin or of [`ui.addComponent`](#uiaddcomponentkind-definition-options). |
| `property` | string | The property of the kind that takes the path of the file. |
| `owner` | table or userdata | Optional. The owner that the view ends with, the [default owner](events.md#owners) without it. |

A definition without `type`, `kind` or `property` raises `A view of file previews needs the asset type of its files, the kind of its node and the property of the kind that takes the file.`.

```lua
local ui = require('haylen.ui')

-- Shows the levels of the app, files of the asset type "level" of a plugin, with a kind of the app.
ui.addFilePreview{type = 'level', kind = 'levelThumbnail', property = 'level'}
```

### Settings

Settings kinds lay out a settings screen.

#### ui.settingsForm(properties)

A settings form is a column of settings rows, section titles and actions. It adds room above every `sectionTitle` child except the first. It holds any number of children and has no properties of its own.

```lua
local ui = require('haylen.ui')

ui.mount(ui.settingsForm{
    ui.sectionTitle{text = 'Video'},
    ui.settingsRow{label = 'Fullscreen', ui.toggle{}},
    ui.sectionTitle{text = 'Audio'},
    ui.settingsRow{label = 'Music', ui.slider{value = 0.7}},
})
```

#### ui.settingsRow(properties)

A settings row shows a setting, with its label and caption on the left and its one child control on the right. The label column is as wide as the theme `settingsLabelWidth` metric, and at most half the row. A `stepper`, a `numberField`, a `combo`, a `datePicker` or a `timePicker` whose longest value needs more room takes it from the label, and lies below the label where the two do not fit side by side, such as on a phone or at a large text scale. Screen readers read the control by the label of the row, and a button also by its own text after it, unless the control has an `accessibilityLabel` of its own.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `label` | text | none | The name of the setting. |
| `caption` | text | none | An explanation under the label, in the caption font. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.settingsRow{
    label = 'Language',
    caption = 'Changes every text at once',
    ui.combo{width = 360, items = {{id = 'en', text = 'English'}, {id = 'pt-BR', text = 'Português'}}, selected = 'en'},
})
```

#### ui.settingsActions(properties)

Settings actions are a row of buttons at the end of a form, such as cancel and save, lined up to the end edge. When the buttons do not fit in one row, they stack across the width of the form, with the last one, usually the main action, on top. It holds any number of children and has no properties of its own.

```lua
local ui = require('haylen.ui')

ui.mount(ui.settingsForm{
    ui.settingsRow{label = 'Subtitles', ui.toggle{checked = true}},
    ui.settingsActions{
        ui.button{text = 'Cancel'},
        ui.button{text = 'Save', variant = 'primary'},
    },
})
```

### Overlays

Overlays show over the rest of the UI: the card of a dialog, which a presentation shows over the dimmed screen, windows and context menus. Toasts, snackbars and banners are [messages](#uishowmessageoptions) of the navigation.

#### ui.dialog(properties)

A dialog is the card of a dialog, with a title, a message, optional children and answer buttons, on the theme `dialog` surface. A [presentation](#uipresentscreen-options) of the `dialog` style shows it over the dimmed screen: the presentation takes the input and the focus of everything under it, fades the card and its backdrop in and out, and closes it with the system back. [`ui.presentAlert`](#uipresentalertoptions) builds the card of the common alerts for you.

- Pressing a button reports `answer`, with the button id as `button`.
- The buttons line up in one row at the end of the dialog while they fit its width. When they do not fit, as on a phone in portrait, they stack across the whole width, with the last button, usually the main answer, on top and the first one at the bottom. A label too long for the width wraps, and its button grows taller.
- A dialog is as wide as the theme `dialogWidth` within the room it has, a `panelPadding` away from its edges, and it sits in the middle of that room unless its `align` says otherwise. It is as tall as its content within the safe area. When its title, message and children are taller than that, they scroll above the buttons with the wheel, the trackpad, a finger and the focus, and fade out along the edges where more continues. The body shows no scroll bar.
- The last button that is not `destructive` takes the focus when the dialog first draws, so an accept pressed without reading never deletes anything. Only a dialog whose buttons are all `destructive` gives the focus to its last button. The focus and screen readers move through the buttons in the order people read them, from the start of the row or the top of the stack.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `title` | text | none | The title, in the heading font. |
| `message` | text | none | The message under the title. |
| `glass` | boolean | `false` | Draws the dialog on [glass](#glass-surfaces), without its shadow, over the dimmed screen behind it. |
| `buttons` | list of buttons | empty | The answer buttons, lined up at the bottom end of the dialog in list order. |

A button is a table with a unique `id` string, a `text` and a `variant`. Buttons without an id raise `The property "buttons" of a "dialog" must hold objects with an id.`. A repeated id raises `The property "buttons" of a "dialog" uses the id "<id>" more than once.`. An unknown variant raises `The property "buttons" of a "dialog" has a variant other than "default", "primary", "destructive", "toolbar", "icon" or "link".`.

```lua
local ui = require('haylen.ui')

-- A dialog with a check box, which a screen of the dialog style shows over the dimmed screen.
local Confirm = {}

function Confirm:build()
    return ui.dialog{
        title = 'Quit the app?',
        message = 'Your progress is saved.',
        buttons = {{id = 'stay', text = 'Stay'}, {id = 'quit', text = 'Quit', variant = 'destructive'}},
        onAnswer = function(event) self.presentation:dismiss({result = event.button}) end,
        ui.checkbox{text = 'Do not ask again'},
    }
end

local answer = ui.present(Confirm, {style = 'dialog'}).result:await()
```

#### ui.window(properties)

A window is a floating panel with a title bar that the pointer drags around, such as an inventory or a map over the game. It holds a column of children and takes the properties of `column` for them. It takes no room in the layout and sizes itself to its children, unless it has a `width` or `height`. It pads its content like a panel. It draws with the theme `window` surface, on a shadow half again as large as the shadow of a card.

A window stays inside the safe area at every scale of the UI, wherever `x` and `y` place it. Only the part of its body below the title bar may leave the bottom. A window without a place of its own opens in the middle of the safe area and goes back there when the safe area changes, while content that grows makes it longer at the bottom. A window that a small screen pushed in goes back to its place once the screen has room for it again. Its close button stands inside the padding of the theme `titleBar` surface, clear of the ends of the bar. Dragging the title bar reports `reposition`, with the new `x` and `y` in the same coordinates, once the pointer lets go. Closing reports `close`. Moves of the focus reach the controls of the window from the rest of its GUI and bring it to the front. The action `uiCancel` closes a closable window while the focus is inside it.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `title` | text | none | The title in the title bar. |
| `x`, `y` | number | the middle of the safe area | The position of the top left corner, in the design coordinates of screen canvases like `gui:bounds`, so a window opens over a node at its bounds at every UI scale and screen shape. Setting them moves the window there. Setting only one keeps the other coordinate where the window is. |
| `open` | boolean | `true` | Shows the window. A window that the player closed shows again when `set` sets `open = true`. |
| `closable` | boolean | `false` | Adds the close button to the title bar and lets `uiCancel` close the window. |
| `movable` | boolean | `true` | Lets the pointer drag the title bar. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{
    ui.window{id = 'map', title = 'Map', x = 120, y = 120, width = 640, closable = true,
        onClose = function(event) print('The map closed.') end,
        onReposition = function(event) print('The map is at ' .. event.x .. ', ' .. event.y .. '.') end,
        ui.image{image = 'ui/map.png', fit = 'contain', height = 400},
        ui.button{text = 'Center on me', autofocus = true},
    },
}, {placement = 'screen'})
```

#### ui.contextMenu(properties)

A context menu is a menu of items that opens over the one child of the node. Of menus inside each other, the innermost around the pointer or the focus opens. It opens with a right click on the child, a long press on a touch screen, `uiMenu` while the focus is inside it, the long press of a screen reader, or the `open` command. The child may be anything, also a text or a picture that is no control, so the menu takes the pointer over its whole child. Picking an item reports `select`, with the item id as `item`. The action `uiCancel`, or a click outside, closes the menu. The menu takes the focus while it is open and gives it back when it closes.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `items` | items | empty | The menu entries. Items use `id`, `text`, `caption`, `image`, `iconColor` and `enabled`. |

```lua
local ui = require('haylen.ui')

local slots = ui.mount(ui.contextMenu{
    id = 'slotMenu',
    items = {{id = 'rename', text = 'Rename'}, {id = 'delete', text = 'Delete'}},
    onSelect = function(event)
        print('Save slot: ' .. event.item .. '.')
    end,
    ui.button{text = 'Save slot 1', width = 480},
})
slots:command('slotMenu', 'open')
```

#### Popups

The list of a `combo`, the menu of a `menuButton`, a `contextMenu`, the picker of a `colorField`, the choices of a cell of a `dataGrid` and the tooltips are popups. A popup floats over every GUI, next to what opened it.

- It stays inside the popup area: the safe area above the on-screen keyboard, inside a small margin. The function [`ui.popupArea`](#uipopuparea) returns it.
- It hangs below its control, or above it when the room below is too short and the room above is larger. It moves along that side to stay inside the area, and content taller than the room scrolls inside the popup.
- Its shadow and its outline show around it, past its frame, where they take no press. A style of the part `popup` with an empty list in `shadows` takes the shadow away.
- A press outside every open popup closes them and presses nothing under them. The action `uiCancel` and the system back close the popup on top. The focus then goes back to where it was before the popup opened.
- While a popup is open, the focus moves only among its rows and controls, and the rest of the UI takes no pointer.
- The rows of lists and menus are at least as tall as the theme `controlHeight`, the height of a button, so a finger picks one as surely as it presses a control.

The function [`ui.placePopup`](#uiplacepopupanchor-size-area-options) runs the same placement for what an app draws itself.

#### ui.placePopup(anchor, size, area, options)

Places a popup of a size next to an anchor inside an area, and returns a table with the `frame` of the popup as a `Rect2D`, the `side` it took and the `arrow`, the distance along that side from the start of the frame to the middle of the anchor. The anchor and the area are rectangles and the size is a vector, in any units, as long as they are the same. The popup keeps its `side` when the content fits there, takes the opposite side when the content fits there, and otherwise takes the side with more room. It then moves along that side to stay inside the area and shrinks to it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `side` | string | `'bottom'` | The side of the anchor the popup prefers: `'bottom'`, `'top'`, `'right'` or `'left'`. |
| `align` | string | `'start'` | Where the popup lines up along its side: with the left or top edge of the anchor (`'start'`), its middle (`'center'`) or its right or bottom edge (`'end'`). |
| `gap` | number | `0` | The space between the anchor and the popup. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.button{id = 'map', text = 'Map', onClick = function(event)
    local placed = ui.placePopup(event.gui:bounds('map'), {x = 320, y = 240}, ui.popupArea(), {side = 'top', align = 'center', gap = 8})
    print(placed.side, placed.frame.x, placed.frame.y, placed.arrow)
end})
```

#### ui.popupArea()

Returns the popup area as a `Rect2D` in design units: the safe area above the on-screen keyboard, inside the margin that popups keep from its edges.

```lua
local ui = require('haylen.ui')

local area = ui.popupArea()
print(area.width, area.height)
```

### Touch controls

Touch controls are on-screen controls that drive the virtual buttons and sticks of the action map. Actions of [`haylen.input`](input.md) read them through the bindings `virtual:<name>` and `virtualStick:<name>`. The [UI guide](../ui/ui.md#touch-controls) shows how to place them.

- Every control follows its own finger, so a stick and several buttons work at the same time. The mouse and a pen drive them too, unless the control shows only to touch.
- A finger that lands on a control belongs to it until it lifts, wherever it slides. The control claims the finger in its [gesture arena](../ui/pointer.md#the-gesture-arena) at once, so the finger never scrolls the area around it and never counts as a second finger that cancels the press of another finger on a button. Nothing else receives it: not the app, whose `input.touches`, gestures and mouse of `input.setTouchAsMouse` never show it, and not another control, not even a `touchButton` with `slideIn`. The fingers list in [`input.controlTouches`](input.md#inputcontroltouches) instead. The mouse that presses a control stays with it the same way. Until the finger lifts, `ui.usingPointer(id)` is `true` for it, and `ui.usingPointer()` is `true` for the mouse until it is released.
- They keep the pointer from reaching the app behind them.
- A control that stops drawing lets go of the virtual button or stick it held, in that same frame. That happens when it, a container around it or its GUI is hidden or removed. A touch button that was pressed then reports `release`, unless its GUI was unmounted.
- A control that shows again under a finger that is still down waits for a new press, while one that its GUI [builds again](../ui/ui.md#screens-that-change) with the same `id` keeps the finger that holds it.
- A control with `enabled = false` lets go the same way and ignores fingers and the mouse. Once enabled again, it waits for a new press.

#### ui.touchStick(properties)

A touch stick is a virtual analog stick. While a finger drags it, it sets the virtual stick `action` to a vector of length 0 to 1. Several sticks work at once, each with its own finger. It reports only the events of every kind.

The `stickBase` and `stickKnob` surfaces of its theme or [style](#styles) draw it when they have images. Otherwise it draws flat in the theme colors: a ring around a guide ring where the knob turns, and a knob raised over a soft shadow and rimmed in the accent color.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `action` | string | required | The name of the virtual stick it drives. |
| `radius` | number from 8 to 2048 | `110` | The radius of the stick ring. |
| `deadZone` | number from 0 to 0.95 | `0.15` | The share of the radius near the center that counts as zero. |
| `mode` | string | `'fixed'` | Where the ring sits. The value `'fixed'` keeps it at the center of the control. The value `'floating'` centers it where the finger lands inside the control. The value `'following'` also moves it after a finger that leaves the ring, so the finger always sits on its rim, inside the control. Without a finger, the ring rests at the center of the control. |
| `touchOnly` | boolean | `false` | Shows the stick only while the last input came from a touch screen. |

A missing or empty action raises `The property "action" of a "touchStick" names the virtual stick to drive and cannot be empty.`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.loadActions({actions = {
    {name = 'move', type = 'vector', bindings = {'virtualStick:move', 'stick:left'}},
}})
ui.mount(ui.touchStick{action = 'move', radius = 140, mode = 'floating', touchOnly = true, align = 'end'}, {placement = 'screen'})

scene.push({
    update = function(self, dt)
        local x, y = input.vector('move')
        self.speedX, self.speedY = x * 200, y * 200
    end,
})
```

#### ui.touchButton(properties)

A touch button holds the virtual button `action` down while a finger or the mouse presses it. It reports `press` and `release` for any finger, in place of the `press` and `release` of every kind. The theme `touchButton` and `touchButtonPressed` surfaces draw it when the theme has them.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `action` | string | required | The name of the virtual button it drives. |
| `text` | text | none | A label in the middle of the button. It keeps the theme `contentSpacing` from the ring. When it is wider than the room the ring leaves, it draws smaller, down to half its size. |
| `image` | image | none | A picture in the middle of the button. |
| `size` | number from 8 to 2048 | `120` | The width and height. |
| `touchOnly` | boolean | `false` | Shows the button only while the last input came from a touch screen. |
| `slideIn` | boolean | `false` | Takes a finger, or the held left mouse button, that moves onto the button after it went down elsewhere, unless another control holds it, such as the finger of a stick. It lets go when the finger moves off. So a thumb that slides along a row of buttons presses each one in turn. Without it, the button takes only a finger that lands on it. |

A missing or empty action raises `The property "action" of a "touchButton" names the virtual button to drive and cannot be empty.`.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.loadActions({actions = {
    {name = 'jump', type = 'button', bindings = {'virtual:jump', 'key:space', 'button:south'}},
}})
ui.mount(ui.row{
    align = 'end',
    padding = 48,
    ui.touchButton{action = 'jump', text = 'A', onPress = function() print('Pressed.') end, onRelease = function() print('Released.') end},
}, {placement = 'screen'})

scene.push({
    update = function(self, dt)
        if input.pressed('jump') then
            print('Jump.')
        end
    end,
})
```

### Play areas

A play area marks where the game shows inside a GUI, so the focus can go to the game. The [UI guide](../ui/ui.md#share-the-screen-with-the-game) shows how a screen shares the devices with the game, and the [input guide](../input/input.md#who-owns-the-keyboard-and-the-gamepad) explains the whole model.

#### ui.playArea(properties)

A play area is the part of a screen where the game shows, as a place the focus can go, such as the space a level leaves between its controls. It draws nothing but the focus ring, and its rounded corners when it has a `radius`. It takes its size from `width`, `height` or `grow`.

- While it has the focus, the directions, accept and menu of the keyboard, gamepads and TV remotes reach the action map of the app. They do not move the focus or press a control.
- Cancel still reaches the `onCancel` handlers of the GUI. Tab and `uiFocus` move the focus to the controls of the GUI and back.
- It never takes the pointer. A click or a touch on it gives it the focus and reaches the game too, which reads `mouse:` bindings and touches as usual. A control drawn over it, such as a touch button, takes the press instead. A [GUI panel](../3d/world-guis.md#pointing-at-a-panel) of a 3D world that shows inside it takes the pointer over its items too.
- It reports `focus` and `blur` like every node. The method `gui:bounds(id)` tells where it lies, so a camera can draw the world inside it.
- Screen readers read it as one play area. The method [`gui:describeElements(id, elements)`](#guidescribeelementsid-elements) describes the pieces that the game draws inside it, which screen readers read and activate.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `radius` | number from 0 to 10000 | `0` | Rounds the corners of the area and of its focus ring. The game draws below every GUI, so the area covers the corners of the game outside the curve with `cornerColor`. |
| `cornerColor` | color | the theme `background` color | The color around the area, which its rounded corners take, such as the `clearColor` of the app or the fill of the card the area sits in. Without it the corners take the theme `background`, the color of the screen behind the GUIs, so an app that paints that screen with it gets matching corners in every theme. |

```lua
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

input.defineAction({name = 'move', type = 'vector', up = {'key:up'}, down = {'key:down'}, left = {'key:left'}, right = {'key:right'}, bindings = {'stick:left'}})

scene.push({
    enter = function(self)
        self.gui = ui.mount(ui.row{
            ui.playArea{id = 'world', grow = 1, radius = 16, cornerColor = haylen.config.clearColor, autofocus = true, onFocus = function()
                print('The arrows move the hero.')
            end},
            ui.column{width = 360, ui.button{id = 'map', text = 'Map'}},
        }, {owner = self})
    end,
    update = function(self, dt)
        local dx, dy = input.vector('move')
        if dx ~= 0 or dy ~= 0 then
            print('The hero walks ' .. dx .. ', ' .. dy .. '.')
        end
    end,
})
```

### Layout

Layout decides where every node sits. The [containers](#containers) place their children, and every node takes the common properties below. This section also covers anchors, scroll bars, the scale of the UI, the safe area and right-to-left layouts. The [UI guide](../ui/ui.md#lay-out-the-nodes) teaches layout step by step.

#### Common properties

Every kind takes these properties. A hidden node takes no room.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `visible` | boolean | `true` | A hidden node takes no room and does not draw. |
| `enabled` | boolean | `true` | A disabled node draws dimmed and ignores the player. |
| `tooltip` | text | none | Text that shows next to the pointer after it rests on the node for the theme `tooltipDelay`, half a second by default. |
| `grow` | number from 0 to 1000 | `0` | The share of the free space the node takes along a column or a row. A growing node starts from nothing rather than from its content. So two nodes with `grow = 1` split the free space in half, and a growing `scroll` scrolls inside its share. A column or row that takes the size of its content gives every growing node at least the room its content needs. Only `minWidth`, `maxWidth`, `minHeight` and `maxHeight` hold a growing node back. In a row, a growing node is as tall as its content at the width it grows to, also when it has a `width` of its own. So a scroll with `grow = 1` and `height = 0` measures as nothing and fills the room the others leave. |
| `width` | length | `'auto'` | A fixed width. At a text scale above 1, a `stepper`, a `numberField`, a `combo`, a `datePicker` or a `timePicker` grows past it as far as its longest value needs and its room goes. |
| `height` | length | `'auto'` | A fixed height. |
| `minWidth` | number | `0` | The smallest width, which holds a `width` below it up as well. |
| `maxWidth` | number | unbounded | The largest width, which holds a `width` above it back as well. |
| `minHeight` | number | `0` | The smallest height, which holds a `height` below it up as well. |
| `maxHeight` | number | unbounded | The largest height, which holds a `height` above it back as well. |
| `align` | string | depends on the kind | The value `'start'`, `'center'`, `'end'`, `'stretch'` or `'baseline'`. The value `'baseline'` lines up the first line of text of the node with that of its neighbors in a row, as [row](#uirowproperties) describes, and works as `'start'` elsewhere. A column places the node across its width with it, a row across its height, and a grid inside its cell. A stack or the GUI root places it in both directions. Without `align`, rows center their children. Everywhere else, these kinds use `'start'`: labels, buttons, image buttons, menu buttons, chips, check boxes, toggles, radio groups, badges, status indicators, circular progress indicators, icons, images, avatars, rich text and touch controls. The busy indicator and the dialog use `'center'`, and every other kind stretches. |
| `anchor` | string | none | Takes the node out of the layout of its parent and places it against the safe area, the screen or its parent, as [anchors](#anchors) describes. The value `'none'` puts it back in the layout. |
| `anchorTo` | string | `'safe'` | The area an anchored node is placed in: `'safe'`, `'screen'` or `'parent'`. The value `'parent'` is the bounds of the parent, which for the root of a GUI is the area of the GUI. |
| `margin` | insets | `0` | The space around the node. Its parent places it that far from the nodes and edges around it, and an anchored node keeps that distance from the edges of its area. It takes the [sides](#sides) by name, such as `{start = 16}`. |
| `position` | string | `'relative'` | The value `'absolute'` takes the node out of the flow of its parent and places it at its `inset`, as [absolute position](#absolute-position) describes. |
| `inset` | sides | none | The distances of an absolute node from the edges of its parent, such as `{top = 8, ['end'] = 8}`. It takes the [sides](#sides) of a margin, negative ones too. |
| `zIndex` | integer from -1000000 to 1000000 | `0` | The order of the node among its siblings. A higher one draws above the others and takes the pointer first where they overlap, and siblings with the same one keep the order of the tree. |
| `overflow` | string | `'visible'` | The value `'clip'` cuts what the node and its children draw at the edges of the node. The value `'visible'` lets them draw past them. |
| `pointer` | string | `'auto'` | The value `'none'` lets the pointer through the node and every node inside it to what lies under them, in [`gui:hitTest`](#guihittestx-y), in the [gesture arena](../ui/pointer.md#the-gesture-arena) and for touch controls, and their cards and panels keep no pointer from the app, such as a decoration that lies over a play area. The value `'auto'` takes the pointer as the kind does. |
| `aspectRatio` | number from 0.01 to 100 | none | The width divided by the height, which the node keeps, such as `16 / 9` for a video frame. Its height follows its width, and its width follows a fixed `height`. Without a fixed size, it takes the whole width it is offered. A place of another shape shrinks around its center to the ratio. |
| `focusable` | boolean | `true` | The value `false` keeps the node, its controls and those of every node inside it out of keyboard, gamepad and remote navigation. A click then presses them without moving the focus there, which suits HUD buttons that share keys with gameplay. |
| `focusMode` | string | `'navigation'` | The ways that reach the controls of the node and of every node inside it. The value `'navigation'` lets the keyboard, gamepads, remotes, screen readers, presses and code move the focus there. The value `'accessibility'` leaves them out of the directions and Tab, so only screen readers, presses and code focus them, and Tab moves on from them. |
| `autofocus` | boolean | `false` | Gives the node the focus when it appears, such as when its GUI mounts or its dialog opens. It does nothing when the focus is already on a control of the same GUI and window. |
| `focusScope` | boolean | `false` | Keeps the focus inside the node while it is there, and makes the node hear `cancel`. |
| `focusWrap` | string | `'none'` | The value `'horizontal'`, `'vertical'` or `'both'` wraps a move that would leave the node around to its other side. |
| `keys` | list of strings | `{}` | The [keys](input.md#key-names) that the node takes while the focus is on it or on a node inside it, such as `{'enter', 'f2'}`, which it reports with its `key` event, as [keys of a node](#keys-of-a-node) describes. |
| `actions` | list of strings | `{}` | The navigation actions that the node takes the same way, such as `{'uiAccept'}`, which it reports with its `action` event. |
| `draggable` | boolean | `false` | Lets the pointer drag the node and the keyboard, gamepads, remotes and screen readers carry it onto a node that accepts its `dragType`, as [drag and drop](#drag-and-drop) describes. The node needs an `id`. A `list` and a `slotGrid` drag their rows and slots instead of the node, and a `slotGrid` is draggable by default. |
| `dragType` | string | `'item'` | The type of what the node gives when it is dragged, such as `'card'`, which targets accept by name. |
| `accepts` | list of strings | `{}` | The types of the payloads that drop on the node, such as `{'card'}`. A `list` and a `slotGrid` take payloads of the type `'item'` by default, so their rows and slots move between them. |
| `focusRing` | boolean | `true` | Shows the focus ring around the node and its children while they have the focus. A node that draws the focus its own way turns it off and reacts to its `focus` and `blur` events, such as a card that grows and glows. The focus still moves to it. |
| `focusLeft`, `focusRight`, `focusUp`, `focusDown` | string | none | The id of the node the focus moves to in that direction, instead of the nearest one. A node that names itself keeps the focus in that direction. |
| `maxTextScale` | number from 1 | unbounded | The largest factor that the text of the node and of the nodes inside it grows by with the text size of the system or `ui.setTextScale`, such as `1.5` for a title that would no longer fit at the largest sizes. |
| `touchTarget` | number from 0 | the theme `touchTarget` | The least width and height of the area where a finger presses the node, such as `64` for a small button that matters much, or `0` to keep the finger to what shows. [Touch targets](../ui/pointer.md#touch-targets) explains the area. |
| `direction` | string | `'inherit'` | The value `'leftToRight'` or `'rightToLeft'` lays out the node and every node inside it in that direction, whatever the direction of the UI. The value `'inherit'` takes the direction of the parent. [Right-to-left interfaces](#right-to-left-interfaces) lists what mirrors. |
| `language` | string | inherited | The BCP 47 tag of the language of the text of the node and of every node inside it, such as `'ar'` or `'hi'`. The shaper uses it to pick the letter forms a language prefers. It defaults to the current language of [`haylen.localization`](localization.md). |
| `theme` | string | inherited | The name of a registered theme that the node and every node inside it draw with, whatever the active theme, such as a light card in a dark screen. A name that is not registered stops the app with `The UI has no theme named "<name>".` when the node draws. |
| `variant` | string | none | The variant of the kind that the theme styles, such as `'primary'`. A variant that the kind does not draw takes its default look, which the theme can style under that name. |
| `class` | string or list | none | The classes of the theme that style the node, in their order, as a name, a list of names or names separated by spaces. Any other value raises `The property "class" of a "<kind>" must be a class name, a list of class names or names separated by spaces.`. |
| `style` | table | none | The own look of the node and the parts of its kind, with blocks of states and conditions, as [styles](#styles) describes. Setting it again replaces the whole style, and an empty table or `nil` goes back to the look of its layers. |
| `bind` | table | none | Maps properties of the node to fields of the [model](#uinewmodelfields) of its GUI, such as `{checked = 'music'}` or `{value = 'volume', enabled = 'unlocked'}`. The node shows the value of each field and writes the values that the person changes back into it. A name that is not a property of the kind, an empty field or a value that is not a table raises an error that names the property. |
| `animateLayout` | boolean or transition | `false` | Slides the children of the node from where they drew to where a new layout puts them, such as items that a list adds, removes or reorders, and resizes them the same way. The value `true` takes the `motion.medium` duration and the `motion.standard` easing of the theme, and a [transition](#styles) without `properties` gives the motion. Children keep their places through their `id`. The layout runs once, and the children draw through the transforms of their paint while they slide, while their input already lies at the new place. A decorative slide does not play under reduced motion, and an essential one fades the child in at its new place. |
| `transitionId` | string | none | Pairs the node with the node of the same `transitionId` in the screen that comes when a [navigation stack](#navigation) changes screens, so that node flies from the place of this one to its own as a shared element. |
| `cursor` | string | none | The shape of the mouse cursor over the node: `'default'`, `'arrow'`, `'iBeam'`, `'crosshair'`, `'pointingHand'`, `'resizeHorizontal'`, `'resizeVertical'`, `'resizeDiagonalDown'`, `'resizeDiagonalUp'`, `'resizeAll'` or `'notAllowed'`. The innermost node under the pointer with a cursor wins. |
| `accessibilityLabel` | text | none | What screen readers say the node is, as [screen readers](#screen-readers) describes. |
| `accessibilityHint` | text | the tooltip | What screen readers say the node does, after a pause. |
| `accessibilityRole` | string | from the kind | What screen readers say the kind of the node is. |
| `accessibilityRoleDescription` | text | none | The name of the role that screen readers say in place of the name of `accessibilityRole`, as [roles of their own](accessibility.md#screen-readers) describes. |
| `accessibilityLive` | string | from the kind | How screen readers tell a change of the label or the value of the node: `'off'`, `'polite'` or `'assertive'`. An `alert` is `'assertive'`, and every other kind is `'off'`. |
| `accessibilityHidden` | boolean | `false` | Leaves the node and every node inside it out of what screen readers read. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    align = 'start',
    width = 900,
    ui.button{text = 'Back', tooltip = 'Return to the map', cursor = 'pointingHand'},
    ui.spacer{grow = 1},
    ui.image{image = 'ui/preview.png', aspectRatio = 16 / 9, width = 320, margin = {0, 16}},
    ui.button{text = 'Buy', enabled = false, minWidth = 200},
})
```

#### Drag and drop

Every node with an `id` can be dragged with `draggable = true` and can take what drops on it with `accepts`. What moves is a payload: its `dragType`, the node it left and the entry of that node. One drag and drop serves every GUI, so a payload moves between GUIs too.

- The mouse and a pen drag a node once they move past the slop of the [gesture arena](../ui/pointer.md#the-gesture-arena), and a finger once it held the node for the theme `longPressDuration`, since a finger that moves at once scrolls. The node follows the pointer above every GUI, held by the point that the press landed on also while the area around it scrolls, and drops where the pointer lets go. What no node takes glides back to its place, or is back at once with the reduced motion of the system. A drag whose press the system takes away, such as for its own swipe to the home screen, or that the window that loses the focus ends, drops nowhere.
- A dragged node near an end of a `scroll` or a `collection` scrolls that area, faster the closer it gets.
- The keyboard, gamepads, remotes and screen readers carry a node. Accept, or the activate action of a screen reader, picks the focused node up, the focus moves, and accept drops it on a node that accepts its type. Accept on the carried node, or `uiCancel`, puts it back, and a node whose `accepts` does not name its type keeps it carried.
- The action `uiCancel`, such as Escape, also puts back what the pointer drags, before it closes anything.
- A node that drags or takes payloads takes the focus itself, and the [states](#styles) `dragging` and `dropTarget` style the node that is dragged and the node that a payload it accepts lies over.

The nodes only report the move with `dragEnter`, `dragOver`, `dragLeave`, `drop` and the `dragEnd` of the source, so the app moves its own data. A payload of a type that no node under it accepts drops nowhere.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    gap = 24,
    ui.card{id = 'apple', width = 96, height = 96, draggable = true, dragType = 'fruit', ui.label{text = 'Apple'}},
    ui.card{id = 'stone', width = 96, height = 96, draggable = true, dragType = 'rock', ui.label{text = 'Stone'}},
    ui.card{id = 'basket', width = 200, height = 140, accepts = {'fruit'}, ui.label{text = 'Basket'},
        onDragEnter = function(event) print('A ' .. event.type .. ' came over the basket.') end,
        onDrop = function(event) print('The basket took ' .. event.sourceItem .. '.') end},
})
```

#### Sides

The `padding` of a container, the `margin` of every node and the `inset` of an absolute node take their sides in one of these forms:

- One number for every side, such as `16`.
- Two numbers, `{vertical, horizontal}`, or four numbers, `{top, right, bottom, left}`.
- A table of the sides it sets, with the keys `top`, `bottom`, `left`, `right`, `start`, `end`, `horizontal` and `vertical`, in any order. A side of its own wins over the axis that holds it. A side that the table leaves out is `0` in a padding or a margin, and free in an inset.

The sides `start` and `end` follow the direction of the node, so `start` is the left side in a left-to-right node and the right side in a [right-to-left](#right-to-left-interfaces) one. The sides `left` and `right` never move. Lua needs `['end']` as a key, since `end` is a word of the language.

A padding or a margin with a negative side raises `The property "<key>" of a "<kind>" must be one, two or four non-negative numbers, or an object of sides such as "top" and "start".`, and an inset that is not made of numbers raises the same without `non-negative`. A table with another key raises `The property "<key>" of a "<kind>" has no side "<side>", and takes "top", "bottom", "left", "right", "start", "end", "horizontal" and "vertical".`, a side that is not a number raises `The property "<key>" of a "<kind>" must hold a non-negative number for each side.`, or `must hold a number for each side.` for an inset, and a table with both kinds of horizontal sides raises `The property "<key>" of a "<kind>" takes either "left" and "right" or "start" and "end", never both.`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    padding = {vertical = 24, start = 48, ['end'] = 24},
    ui.label{text = 'Inventory', font = 'heading', margin = {bottom = 12}},
    ui.label{text = 'Wood 12', margin = {start = 16}},
})
```

#### Absolute position

A node with `position = 'absolute'` takes no room in the flow of its parent, and the other children lay out as if it were not there. It lies over its parent at the distances of its `inset` from the outer edges of the parent, which the padding of the parent does not move:

- A node with one side of an axis set, such as `top`, keeps that distance from that edge, at the size it measures.
- A node with both sides of an axis set stretches between them, unless its `width` or `height` fixes its size.
- A node with no side of an axis sits at the start of it, the top or the start edge.

A negative side places the node past the edge, such as a badge that hangs over a corner. An absolute node draws over the children in the flow of its parent, and the nodes out of the flow draw among themselves by their `zIndex`. Set `overflow = 'clip'` on the parent to cut what lies past its edges. An absolute node lies over its parent, while an [anchored](#anchors) node can lie over the safe area or the screen.

A `position` other than `'relative'` or `'absolute'` raises `The property "position" of a "<kind>" must be "relative" or "absolute".`, an `overflow` other than `'visible'` or `'clip'` raises `The property "overflow" of a "<kind>" must be "visible" or "clip".`, a `pointer` other than `'auto'` or `'none'` raises `The property "pointer" of a "<kind>" must be "auto" or "none".`, and a `zIndex` out of range raises `The property "zIndex" of a "<kind>" must be from -1000000 to 1000000.`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.stack{width = 480, height = 280,
    ui.card{id = 'map', align = 'stretch', ui.label{text = 'Map'},
        ui.badge{text = '3', tone = 'danger', position = 'absolute', inset = {top = -10, ['end'] = -10}},
    },
    ui.card{id = 'quests', width = 240, height = 160, align = 'end', ui.label{text = 'Quests'}},
})

gui:set('map', {zIndex = 1})
```

#### Anchors

An anchored node leaves the layout of its parent. It takes no room there and draws over it. It sits against the safe area, the whole visible screen or the bounds of its parent. The GUI root can be anchored too, which places the whole GUI. The app draws under notches, dynamic islands, rounded corners and gesture bars on every platform, and anchors choose where each part of the interface sits.

| Anchor | Place |
| --- | --- |
| `'topLeft'`, `'top'`, `'topRight'` | The top corners and the middle of the top edge, at the measured size. |
| `'left'`, `'center'`, `'right'` | The middle of the left edge, the center and the middle of the right edge. |
| `'bottomLeft'`, `'bottom'`, `'bottomRight'` | The bottom corners and the middle of the bottom edge. |
| `'stretch'` | The whole area. |
| `'stretchTop'`, `'stretchBottom'` | The top or the bottom edge, as wide as the area. |
| `'stretchLeft'`, `'stretchRight'` | The left or the right edge, as tall as the area. |
| `'stretchHorizontal'`, `'stretchVertical'` | A band across the middle, as wide or as tall as the area. |

The property `margin` keeps the node away from the edges of its area. The properties `width` and `height` fix the size along the axes that do not stretch. Anchored nodes follow the safe area when it changes, such as when a phone turns. A node anchored to its parent moves and resizes with it, such as the touch controls in the corners of a play area beside a panel.

An unknown anchor raises `The property "anchor" of a "<kind>" must be "none" or an anchor name such as "topLeft", "center" or "stretchHorizontal".`. An `anchorTo` other than `'safe'`, `'screen'` or `'parent'` raises `The property "anchorTo" of a "<kind>" must be "safe", "screen" or "parent".`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{
    ui.image{image = 'ui/sky.png', fit = 'cover', anchor = 'stretch', anchorTo = 'screen'},
    ui.button{id = 'pause', icon = 'ui/pause.png', variant = 'icon', anchor = 'topRight', margin = 16},
    ui.panel{anchor = 'stretchBottom', height = 120, margin = {0, 24}, ui.label{text = 'Wood 12'}},
    ui.label{text = 'Day 3', font = 'heading', anchor = 'top', margin = {24, 0}},
}, {placement = 'screen'})

ui.mount(ui.stack{width = 1200, height = 700,
    ui.playArea{id = 'stage', align = 'stretch'},
    ui.touchButton{action = 'jump', text = 'Jump', touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = 24},
})
```

#### Scroll bars

Areas that scroll show no scroll bar by default. A finger, the wheel, the trackpad and the focus scroll them, and their fades show where the content continues. A `scroll`, a `collection` and a `textArea` show a bar with `scrollbar = true`, which an app asks for only where the position in the content matters, as the [design guidelines](../ui/ui.md#design-guidelines) explain. The popups of `combo`, `menuButton`, `contextMenu`, `colorField`, `datePicker` and `timePicker` and the body of `dialog` never show one. The windows of the debug tools keep their bars, as tools with long lists.

A bar runs in a lane of its own along the end edge of its area. The bar never covers the content and never touches it. For content that scrolls up and down, the end edge is the right edge, or the left one in a right-to-left interface. For content that scrolls sideways, it is the bottom edge.

| Metric | Default | Part of the lane |
| --- | --- | --- |
| `scrollbarGap` | `8` | The space between the content and the bar. It never spans fewer than 4 points of the screen, whatever the scale mode, the factor of `ui.setScale` or the scaling of the design area. So on a small window or with a small factor, it grows in UI units until it spans 4 points. With the built-in themes, it spans 6 points in the physical scale mode. |
| `scrollbarSize` | `10` | The thickness of the bar. |
| `scrollbarInset` | `4` | The space between the bar and the edge of its area. The ends of the bar keep it from the other edges, and from the rounded corners of text areas and immediate windows. |

The lane takes room from the content only while the content is longer than its area, so content that fits keeps the whole width. Padding on the side of the bar counts toward the lane. So the content of a collection with enough padding keeps its width when the bar shows. A horizontal `scroll` and a horizontal `collection` add the lane to their height, so their content keeps its height.

The layout never changes back and forth as the bar comes and goes. A scroll decides from the size of its content at the whole width. A collection and a text area take the lane from the frame after their content grew longer than the view, and show the bar from then on.

Every area that scrolls fades its content out to transparent along each edge where the content continues past the area: a `scroll`, a `collection`, a `textArea`, the strip of `tabs`, a popup and the body of a `dialog`. The fade is a mask on the alpha of the content, not a color painted over it, so whatever lies below shows through: a card, a gradient, an image or the page. The fade is as long as the theme metric `scrollFade`, and it shows whether a bar shows or not. It grows in as the content moves away from that end, and it is gone once the content rests at that end. An edge of a `scroll` or of the body of a `dialog` that falls in the gap between two rows has nothing to fade there, so the fade ends with the row next to the gap, and the person still sees that the content goes on. Content that rests at both ends, or fits, fades nothing and costs nothing. An area inside another area that scrolls fades inside the fade of the outer area. A theme sets the metric to `0` to draw no fade.

The thumb runs in a groove along the whole bar, as wide as the thumb and with the same round ends. So the bar shows how long the content is and where the view lies in it. The colors `scrollbar` and `scrollbarHover` paint the thumb, and `scrollbarTrack` paints the groove, which a transparent color leaves out. The [surfaces](#theme-surfaces) `scrollbar`, `scrollbarHover` and `scrollbarTrack` paint the thumb and its groove with images in the same place. A `style` changes all of them for one node and the nodes inside it.

```lua
local ui = require('haylen.ui')

local lines = {}
for index = 1, 60 do
    lines[index] = ui.label{text = 'Entry ' .. index}
end
ui.mount(ui.scroll{height = 400, scrollbar = true, style = {metrics = {scrollbarGap = 12, scrollbarSize = 14, scrollFade = 0}}, ui.column{children = lines}})
```

#### Scroll physics

The scroll physics of an area decides how its content flings and what it does past its ends. The property `scrollPhysics` of a `scroll`, a `collection` and a `textArea` names it, and the key `scrollPhysics` of a [theme file](#theme-files) names it for every area that names none.

| Value | Meaning |
| --- | --- |
| `'auto'` | The feel of the system the app runs on. Apple platforms bounce and Android stretches. On Windows, Linux and the web a finger bounces, and a wheel or a trackpad stops at the ends. It is the default. |
| `'bounce'` | A fling keeps 0.998 of its speed each millisecond, or 0.99 in an area that snaps, so it slows down gently. A pull past an end moves the content like a rubber band, and the content springs back. |
| `'stretch'` | A fling follows a curve whose reach and length come from its speed, and it stops in a fixed time. A pull past an end leaves the content at the end and stretches it along the axis, away from the edge it is pulled from, by at most about 3 percent of the view, as the lists of Android do. |
| `'clamp'` | A fling slows down at a steady rate, and the content stops at its ends. |

A gesture keeps the physics it started with until it ends. The `textArea`, a popup and the body of a `dialog` fling along the curve of their physics and always stop at their ends. A `timeline` and the columns of a `dataGrid` and of a `treeTable` stop at their ends where the physics stretches. Any other value raises an error that lists these four.

```lua
local ui = require('haylen.ui')

local rows = {}
for index = 1, 80 do
    rows[index] = ui.label{text = 'Row ' .. index}
end
ui.addTheme({name = 'calm', scrollPhysics = 'clamp'})
ui.setTheme('calm')
ui.mount(ui.scroll{height = 400, scrollPhysics = 'stretch', ui.column{children = rows}})
```

#### Pens in the UI

A pen that touches the screen acts as a finger, as an Apple Pencil and the stylus of Android do in the apps of their systems. It presses a control once it lifts within the slop, and a drag past the slop scrolls the area under it, so a pen scrolls a list. The events of the nodes still carry what the pen reports, such as `pressure`, `tiltX` and `tiltY`. A pen that hovers above the screen moves the pointer as the mouse does.

An area whose `penScrolls` is `false` makes a pen that goes down inside it a precise pointer, for that area and every area around it. A precise pen presses at once like the mouse, keeps its press while it moves, drags a source of drag and drop past the slop and scrolls no area. A finger still scrolls the area. So a drawing app turns `penScrolls` off on the area that holds its canvas, and the pen draws while a finger pans. The property `penScrolls` belongs to a `scroll`, a `collection` and a `textArea`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.scroll{height = 600, penScrolls = false,
    ui.panel{id = 'canvas', height = 1600, onDrag = function(event) print('Pressure ' .. event.pressure) end},
})
```

#### Scale

A GUI lays out in UI units. The scale mode decides how large a UI unit is, and the scale factor multiplies it. The [UI guide](../ui/ui.md#scale-and-screen-density) explains when to use each mode. Sizes, positions, `gui:bounds` and the values of events stay in design coordinates in both modes. Only the room the UI has changes.

#### ui.setScaleMode(mode)

Sets how large the interface draws, from the next frame on. The `haylen.json` key `ui.scaleMode` sets it at start.

- The mode `'design'` is the default. A UI unit is a design unit, so the UI grows and shrinks with the screen like the rest of the app.
- The mode `'physical'` gives a UI unit the same size on every screen: three quarters of a point. So the default control height of 64 units is 48 points on a phone, a tablet and a desktop. The shorter side of the visible area never holds fewer than 480 UI units, so a layout always has room. A layout that grows with `grow`, `wrap` and `minColumnWidth` follows the room it gets.

A point is the unit that the platform reports through [`window.pixelDensity()`](window.md). It is a point on Apple platforms, a density-independent pixel on Android and a CSS pixel on the web. An unknown mode raises `The UI scale mode "<mode>" is unknown. It is "design" or "physical".`.

```lua
local system = require('haylen.system')
local ui = require('haylen.ui')

if system.info().deviceKind == 'phone' then
    ui.setScaleMode('physical')
end
```

#### ui.scaleMode()

Returns the scale mode, `'design'` or `'physical'`.

```lua
local ui = require('haylen.ui')

print(ui.scaleMode())
```

#### ui.setScale(factor)

Multiplies the size of the interface by a factor from 0.25 to 4, in both modes, such as a size setting of the player. The `haylen.json` key `ui.scale` sets it at start. A factor out of range raises `The UI scale must be from 0.25 to 4.`.

```lua
local ui = require('haylen.ui')

ui.setScale(1.25)
```

#### ui.scale()

Returns the factor that `ui.setScale` set, or `1`.

```lua
local ui = require('haylen.ui')

print('The interface draws at ' .. ui.scale() .. ' times its size.')
```

#### ui.scaling()

Returns what one UI unit spans in the last frame, as a table.

| Field | Type | Meaning |
| --- | --- | --- |
| `units` | number | The design units, which the physical mode takes from the density of the screen. |
| `points` | number | The points of the screen. |

```lua
local ui = require('haylen.ui')

local scaling = ui.scaling()
print('A control of 64 units spans ' .. 64 * scaling.units .. ' design units and ' .. 64 * scaling.points .. ' points.')
```

#### The safe area

The safe area is the part of the screen that notches, rounded corners and system bars leave free. A GUI mounted with the default `placement = 'safe'` lays out its root inside it. A GUI mounted with `placement = 'screen'` covers the whole visible screen, and a [`safeArea`](#uisafeareaproperties) node or an [anchor](#anchors) keeps its controls inside the safe area. The functions [`viewport.safeRect`](viewport.md) and [`viewport.setSafeAreaSimulation`](viewport.md#viewportsetsafeareasimulationvalue) read and simulate it.

#### ui.setSafeAreaVisible(visible)

Shows or hides the debug view of the safe area. The view shades the screen outside the safe area and outlines it. It prints the insets by name in the widest shaded band that holds them, so they cover no interface. In the top or bottom band they take one line, and in a side band one line per edge. When no band holds them, they show on a dark pill at the bottom of the screen. The option `debug.showSafeArea` of `haylen.json` turns the view on at start. Together with [`viewport.setSafeAreaSimulation`](viewport.md#viewportsetsafeareasimulationvalue), it checks a layout against notches, rounded corners and gesture bars on a desktop.

```lua
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

viewport.setSafeAreaSimulation('iphoneDynamicIsland')
ui.setSafeAreaVisible(true)
```

#### ui.safeAreaVisible()

Returns `true` while the debug view of the safe area shows.

```lua
local ui = require('haylen.ui')

print(ui.safeAreaVisible())
```

#### Right-to-left interfaces

The text layout of the engine shapes every text of every component and orders it for display. So labels, buttons, fields, lists, tables, tooltips and rich text show Arabic, Hebrew, Persian, Urdu, Hindi, Thai and every other script that their font role covers. Each paragraph reads in the direction of its first strong letter. The [text guide](../graphics/text.md#scripts-and-directions) explains shaping and directions.

The direction of the layout is separate from the direction of each text. The call `ui.setDirection('rightToLeft')`, or a node with `direction = 'rightToLeft'`, mirrors the layout inside it:

- Rows place their first child at the right, and grids fill their rows from the right. The values `start` and `end` of `align`, `justify` and `textAlign` name the right and the left.
- Check boxes, radio buttons and toggles put their box on the right of their text, and buttons put their icon on the right. List rows, form fields, settings rows, tabs, accordions, trees, tables and alerts start from the right.
- Sliders, range sliders, progress bars and toggles fill from the right. The left and right arrow keys move sliders, steppers, segmented controls, carousels and splitters the way they point on screen.
- Steppers and carousels swap their ends, so the arrow that points left moves forward. The closed arrows of trees and accordions point left, and the arrow of a combo stands at its left. Menus, combo lists and context menus open from the right edge of their button.
- Text fields line their text up on the right. In every direction, the caret stands on the side of the letter it follows, and the left and right arrow keys move it the way they point on screen. A selection across a change of direction covers every run it spans.

Some things never mirror. Anchors, sides given as numbers or as `left` and `right`, and the properties `focusLeft` and `focusRight` name fixed sides, while the sides `start` and `end` of a padding, a margin or an inset follow the direction, as [sides](#sides) describes. Images and icons draw as they are. A node with `direction = 'leftToRight'` inside a right-to-left UI keeps its own direction, for a phone number, a code or a game board. A `soundView` and a `videoView` read from left to right in every interface, since their track runs the way the triangle of play points, as in the players of every system. A `codeEditor` reads from left to right in every interface too, since code does, with its line numbers on the left and its minimap on the right, and so does a `timeline`, whose time runs like the track of a player. Set the `direction` of any of them to `'inherit'` to mirror it.

```lua
local ui = require('haylen.ui')

ui.setDirection('rightToLeft')
ui.mount(ui.card{gap = 16,
    ui.row{gap = 12, ui.checkbox{text = 'تذكرني', checked = true}, ui.button{text = 'دخول', variant = 'primary'}},
    ui.slider{value = 0.3},
    ui.row{direction = 'leftToRight', gap = 8, ui.label{text = '+1 555 0100'}},
})
```

#### ui.setDirection(direction)

Sets the direction of the whole UI, from the next frame on:

- The value `'leftToRight'` is the default.
- The value `'rightToLeft'` mirrors every GUI.
- The value `'auto'` follows the direction that the current language of [`haylen.localization`](localization.md#localizationdirectionlanguage) declares. So picking Arabic mirrors every GUI, and picking English again restores it.

An unknown name raises `bad argument #1 to 'setDirection' (unknown value '<name>')`.

```lua
local localization = require('haylen.localization')
local ui = require('haylen.ui')

ui.setDirection('auto')
localization.setLanguage('ar')
```

#### ui.direction()

Returns the direction that `ui.setDirection` set for the whole UI: `'leftToRight'`, `'rightToLeft'` or `'auto'`.

```lua
local ui = require('haylen.ui')

print('The interface follows the language: ' .. tostring(ui.direction() == 'auto'))
```

#### ui.resolvedDirection()

Returns the direction the UI draws in, `'leftToRight'` or `'rightToLeft'`. An automatic direction takes it from the language at the start of every frame.

```lua
local ui = require('haylen.ui')

local arrow = ui.resolvedDirection() == 'rightToLeft' and 'icons/left.svg' or 'icons/right.svg'
```

### Themes

A theme holds every color, metric, font, surface and sound the components use. The engine ships the themes `dark`, which is active at start, and `light`. Each has a high contrast theme, `darkHighContrast` and `lightHighContrast`, which the UI draws instead while the system asks for higher contrast. The theme `debug` draws the windows of the debug tools, so no theme of an app takes that name. An app adds its own themes from JSON files or Lua tables. The [UI guide](../ui/ui.md#give-it-a-look) explains how to design a theme.

#### ui.setTheme(name, options)

Switches every GUI to the registered theme `name`, at once or through a transition. Only the kinds of nodes that read a value that changed draw again, and the focus, the scroll and the selection stay. An unknown name raises `The UI has no theme named "<name>".`. The [styles guide](../ui/styles.md#switching-themes) explains the transition.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `transition` | string, number or table | `'none'` | How the switch moves: `'none'` at once, a duration of the theme such as `'motion.medium'`, a number of seconds from 0 to 10, or a table with its `duration`, `'motion.medium'` by default, and its `ease`, an easing of the theme such as `'motion.emphasized'` or the four numbers of a cubic Bézier curve, `'motion.standard'` by default. Reduced motion of the system makes every transition instant. |

A wrong transition raises `The duration of a theme transition must be a number of seconds or a duration of the theme: "motion.short", "motion.medium" or "motion.long".`, `The duration of a theme transition must be from 0 to 10 seconds.` or `The ease of a theme transition must be an easing of the theme, such as "motion.standard" or "motion.emphasized", or the four numbers of a cubic Bezier.`.

```lua
local ui = require('haylen.ui')

ui.setTheme('light')
ui.setTheme('dark', {transition = {duration = 'motion.long', ease = 'motion.emphasized'}})
```

#### ui.themeToken(name)

Returns the value of a token of the theme on screen: a space or a radius such as `'space.medium'` and a duration such as `'motion.medium'` as a number, an easing such as `'motion.standard'` as its four numbers, a spring such as `'motion.bouncy'` as `{stiffness, damping, mass}`, a step of the type scale such as `'type.bodyLarge'` as `{font, size, weight, italic}`, a level such as `'elevation.2'` as `{key, ambient, tint}`, whose shadows hold `x`, `y`, `blur`, `spread`, `opacity` and the `color` role, and a color of the palette such as `'palette.brand'` as a color. An unknown token raises `The theme has no token named "<name>".` with the kinds of tokens, and a color the palette lacks raises `The palette of the theme has no color named "<name>".`.

```lua
local ui = require('haylen.ui')

local gap = ui.themeToken('space.medium')
local title = ui.themeToken('type.titleLarge')
print('Titles draw at ' .. title.size .. ' with the weight ' .. title.weight .. '.')
```

#### ui.theme()

Returns the name of the theme that the app chose. It keeps returning it while the UI draws the high contrast theme of that theme, or the theme `dark` because no theme of the name is left.

```lua
local ui = require('haylen.ui')

if ui.theme() == 'dark' then
    ui.setTheme('light')
end
```

#### ui.themes()

Returns a sorted list of the names of every registered theme.

```lua
local ui = require('haylen.ui')

print(table.concat(ui.themes(), ', '))
```

#### ui.loadTheme(path, options)

Loads a [theme file](#theme-files) from the package assets as the asset type `theme` of [`haylen.assets`](assets.md#asset-types), adds the theme under the `name` of the file and returns the [`Connection`](signal.md#connection) that takes it out. It does not switch to the theme, which [`ui.setTheme`](#uisetthemename-options) does.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `base` | string | `'dark'` | The name of the theme that this one starts from, so the file lists only what it changes. |
| `owner` | table or userdata | the [default owner](../core/lifecycle.md#subscription-scopes) | Takes the theme out when it ends. |

The theme builds again whenever its file changes and whenever another theme answers the name of its base, such as after a hot reload of the file of the base, through any number of bases. Once no theme of that name is left, it keeps its look and the log says so, until one comes back. The images of its surfaces and the fonts that `fontFiles` lists load first, and the theme brings [those fonts](#fonts). A theme with the name of another theme takes its place, and when that theme is active, the change shows at once. The theme stays while something else holds the same file on the same base, such as another scene that loaded it.

These errors can happen:

- An unknown base raises `The UI has no theme named "<base>" to start from.`.
- A base that starts from a theme of the same name itself raises `The theme "<name>" cannot start from the theme "<base>", which starts from "<name>" itself. Give one of them another base.`. A theme with the name of its own base starts from the one whose place it takes.
- A font role that names an unknown font raises `The theme "<name>" uses the font "<font>", which is neither a family of "text.addFontFamily" nor listed in "fontFiles".`.
- A missing file raises the error of the asset system, and an invalid file raises the errors of [theme files](#theme-files).

```lua
local ui = require('haylen.ui')

ui.loadTheme('themes/wood.json', {base = 'light'})
ui.setTheme('wood')
```

#### ui.addTheme(definition, options)

Adds a theme from a Lua table in the [theme file](#theme-files) format, the way `ui.loadTheme` adds a file, and returns the [`Connection`](signal.md#connection) that takes it out. The options are the `base` and the `owner` of [`ui.loadTheme`](#uiloadthemepath-options), and the theme follows its base as a loaded theme does. The theme added last under a name answers, and the one before it answers again once that one ends. An owner holds one theme of a name, so another call with the same name and owner, or with no owner at all, puts its theme in the place of the one before it. The UI keeps the name that the app chose, so it draws the theme `dark` once the last theme of that name ends, with a line in the log, and shows a theme of the name again once one is added. It raises the errors of `ui.loadTheme`, and a `definition` that is not a table raises an argument error.

```lua
local ui = require('haylen.ui')

ui.addTheme({
    name = 'night',
    colors = {accent = '#FF00AA88'},
    metrics = {controlHeight = 72},
    fonts = {title = {size = 64}},
})
ui.setTheme('night')
```

#### Theme files

A theme file is a JSON object in the package assets. It starts from a base theme and lists only what it changes. The same object, as a Lua table, goes to `ui.addTheme`.

| Key | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the theme. It is required and not empty. |
| `colors` | object | [Color roles](#theme-colors) mapped to colors. |
| `metrics` | object | [Metrics](#theme-metrics) mapped to non-negative numbers in design units. |
| `fonts` | object | [Font roles](#theme-fonts) mapped to `{"font": name, "size": number, "bold": boolean, "italic": boolean, "ligatures": boolean}`, where every key is optional and the size is the size of the em square. |
| `fontFiles` | object | Font names mapped to TrueType or OpenType files in the package assets. The theme brings them, unless the app or the engine has a font family of that name, and they leave with the theme. |
| `surfaces` | object | [Surfaces](#theme-surfaces) mapped to nine-slice images, or to `null` to go back to flat colors. |
| `sounds` | object | [Interactions](#theme-sounds) mapped to the sounds they play, or to `null` or `false` to play nothing. |
| `imageFilter` | string | The texture filter of the pictures components show: `'linear'` for painted art that the screen scales, `'nearest'` for pixel art at whole scales or `'pixelArt'` for pixel art at any scale. Without it the pictures take the filter of the app, `graphics.textureFilter` of [`haylen.json`](../reference/haylen-json.md#content-native-libraries-the-engine-and-plugins). It covers the pictures of `image`, `icon`, `imageButton`, `avatar`, `circularProgress` and the touch controls. A switch to a theme with another filter loads the pictures again. |
| `scrollPhysics` | string | The [scroll physics](#scroll-physics) of every area that names none: `'auto'`, the default, `'bounce'`, `'stretch'` or `'clamp'`. |
| `components` | object | Kinds mapped to their [styles](#styles), each with `variants`, which maps the names of variants to their styles, such as `{"button": {"radius": 999, "variants": {"primary": {"elevation": 1}}}}`. A kind that the UI does not know raises `The theme "<name>" styles the component "<kind>", which the UI does not know.`, and a style raises the errors of [styles](#styles) for the property `components.<kind>` of a `theme`. |
| `classes` | object | Class names mapped to the [styles](#styles) that the nodes with the class in `class` take, over the component styles of the theme and under their own style. The `colors`, `metrics`, `fonts`, `surfaces` and `sounds` of a class reach the nodes inside too. |
| `palette` | object | Names mapped to colors, or to objects of more names, such as `{"brand": "#FF2F6FDE", "blue": {"500": "#FF2F6FDE"}}`, which the colors of the theme and the colors of styles name as `palette.brand` and `palette.blue.500`. |
| `tokens` | object | The `space`, `radius`, `elevation`, `motion` and `type` tokens and the `density`, which the [styles guide](../ui/styles.md#tokens-and-themes) explains. |
| `forcedColors` | object | Color roles mapped to the color of the system they take while the system forces its colors, `canvas`, `canvasText`, `linkText`, `grayText`, `highlight`, `highlightText`, `buttonFace` or `buttonText`, or to `{"color": name, "alpha": number}` for a role that only tints. |
| `highContrast` | string or `false` | The name of the theme the UI draws while the system asks for higher contrast, or `false` to keep this theme. A theme that leaves it out takes the one of its base. So themes built on `dark` and `light` switch to `darkHighContrast` and `lightHighContrast`. |

Unknown keys, roles, metrics and surfaces are errors, so a typo never goes unnoticed. Every error names the theme file, or the table of `ui.addTheme`, with the key that holds the wrong value and what the key needs. A theme raises these errors:

- `The file "<path>" lacks the key "name".` and `The key "name" of "<path>" needs the name of the theme, not "".`
- `The file "<path>" has the unknown key "<key>". It takes ...`, and `The key "<section>" of "<path>" has the unknown key "<name>".` for a color role, a metric, a font role, a surface, a sound, a token or any other name that the section does not take.
- `The key "<section>" of "<path>" needs an object, not <value>.` for a section that is not an object.
- `The key "imageFilter" of "<path>" needs "nearest", "linear" or "pixelArt", not <value>.`, and the same for `scrollPhysics`, `tokens.density`, the `filter` and `fill` of surfaces and the colors of `forcedColors`.
- `The key "highContrast" of "<path>" needs the name of a theme or false, not <value>.`
- `The key "colors.<name>" of "<path>" needs a color such as "#RRGGBB" or "#AARRGGBB", not <value>.`, and `The key "colors.<name>" of "<path>" names the palette color "<color>", which the palette of the theme does not hold.`
- `The key "metrics.<name>" of "<path>" needs a number of 0 or more, not <value>.`, and the same for durations, lengths and the other amounts of the theme.
- `The key "fonts.<role>.size" of "<path>" needs a number above 0, not <value>.`, and the same for the sizes of the type scale and the numbers of a spring.
- `The key "tokens.elevation.<level>.tint" of "<path>" needs a number from 0 to 1, not <value>.`, and the same for the `opacity` of a shadow and the `alpha` of a forced color.
- `The key "fonts.<role>.bold" of "<path>" needs true or false, not <value>.`, and the same for `italic` and `ligatures`.
- `The key "fonts.<role>.font" of "<path>" needs the name of a font, not "".`, and the same for the fonts of the type scale.
- The errors of [surface images](#theme-surfaces) and of [theme sounds](#theme-sounds).

A theme of `ui.addTheme` names `the table of "ui.addTheme"` in place of the file, such as `The key "colors.accent" of the table of "ui.addTheme" needs a color such as "#RRGGBB" or "#AARRGGBB", not "brown".`.

```json
{
    "name": "wood",
    "colors": {"accent": "#FF8B5A2B", "text": "#FF1B1E2B"},
    "metrics": {"controlHeight": 80, "panelPadding": 36},
    "fontFiles": {"pixel": "fonts/pixel.ttf"},
    "fonts": {"title": {"font": "pixel", "size": 72}, "body": {"size": 34}},
    "imageFilter": "linear",
    "highContrast": false,
    "surfaces": {
        "panel": {"image": "ui/panel.png", "slice": 8, "scale": 2, "padding": [4, 6]},
        "button": {"image": "ui/button.png", "slice": 6, "padding": 4},
        "buttonPressed": {"image": "ui/button-pressed.png", "slice": 6, "padding": 4},
        "track": {"image": "ui/bar.png", "slice": 4, "filter": "linear"},
        "trackFill": {"image": "ui/bar-fill.png", "slice": 4, "fill": "tile"}
    }
}
```

```lua
local ui = require('haylen.ui')

ui.loadTheme('themes/wood.json', {base = 'light'})
ui.setTheme('wood')
ui.mount(ui.panel{
    align = 'center',
    ui.pageHeader{title = 'Workshop'},
    ui.progress{value = 0.5},
    ui.button{text = 'Craft'},
})
```

#### Styles

A style gives one node its own look on top of its theme, as the [styles guide](../ui/styles.md) explains. Set it with the [common property](#common-properties) `style` or with [`gui:setStyle`](#guisetstyleid-style). A node resolves its look through layers, each over the one before: the look of its kind from the theme, the component style of the theme for the kind and then for its `variant`, the [classes](#theme-files) it names in `class`, and its own `style`. A style is a table of these keys:

| Key | Value | Meaning |
| --- | --- | --- |
| `background` | paint or list of paints | The background layers from the bottom one up. A color layer blends over the color under it by its alpha, a gradient paints over the colors, and a surface draws the nine-slice image of the theme surface when the theme has one, the top one that it has. The colors under the surface layers fill the box, or tint the image when it has `colorize`. The colors over them paint over the image inside the corners of the box, and paint nothing when the theme has no image. |
| `border` | width or table | One width for every side, or a table with `width`, `color`, `style` (`'solid'`, `'dashed'` or `'dotted'`), `dash` and `gap`, and sides `top`, `bottom`, `start`, `end`, `horizontal` and `vertical`, each a width or `{width, color}`. A side without a color takes the theme color `border`. The border runs inside the box. |
| `borderAlign` | string | `'inside'`, `'center'` or `'outside'`. |
| `radius` | length, percentage or table | One radius for every corner, a percentage of the side such as `'50%'`, or a table of the corners `topStart`, `topEnd`, `bottomStart` and `bottomEnd`, each a radius or `{x, y}`. Radii that together run longer than a side shrink alike, so `999` rounds the ends of any box into half circles. |
| `cornerShape` | string or table | `'round'`, `'cut'`, `'superellipse'` or `'continuous'`, or `{shape, exponent}` with an exponent from 1 to 32. |
| `polygon` | table or string | A rounded polygon that the box takes as its form in place of its corners, a table with the options of [`graphics2d.newPolygon`](graphics2d.md#graphics2dnewpolygonoptions), such as `{kind = 'star', points = 8, rounding = 0.2}`, or a table with the polygons `start` and `finish` and the `progress` between them. The value `'none'` gives the box back its corners. |
| `shadows` | list | Shadows, each a table with `x`, `y`, `blur`, `spread`, `color`, which defaults to the theme color `shadow`, and `inset`. |
| `elevation` | number from 0 to 5 | Casts the shadow of the theme for that level under the shadows of the box. Level 2 casts the shadow of a dialog. |
| `outline` | width or table | A line outside the border, a width or a table with `width`, `color`, which defaults to the theme color `focus`, `style` and `offset`. It takes no room. |
| `padding` | sides | One, two or four non-negative numbers, or a table of sides `top`, `bottom`, `start`, `end`, `horizontal` and `vertical`, or the physical `left` and `right`. The content of the node lies inside it. |
| `margin` | sides | The sides of `padding`, negative ones too. It replaces the property `margin` of the node. |
| `width`, `height`, `minWidth`, `maxWidth`, `minHeight`, `maxHeight` | number | Sizes that replace the properties of the same names. |
| `color` | color | The text color of the node and of every node inside it. |
| `font` | string | A theme font role, such as `'title'`, whose family, size and weight the node and the nodes inside take, or a font family that the UI registered. |
| `size`, `bold`, `italic` | number or boolean | The size and the weight of the text of the node and the nodes inside. |
| `opacity` | number from 0 to 1 | Fades the node and everything it draws. |
| `tint` | color | Multiplies the colors of the node and everything it draws. |
| `transform` | table | `{translateX, translateY, scale}`, or `scaleX` and `scaleY` instead of `scale`, which move the node and scale it around its center without moving its input. |
| `transition` | transition | How the values of the style move when the style changes, such as on a hover or a press. A table of it may name the `properties` it moves. |
| `transitions` | table | Transitions of single values by their names, such as `{background = 'motion.short', transform = {spring = 'motion.bouncy'}}`, which take precedence over `transition`. A name that no value of every style takes names a style property of the kind. |
| `filter` | list | Filter functions in their order, such as `{{blur = 4}, {saturate = 0.5}}`: `blur`, `brightness`, `contrast`, `saturate`, `grayscale`, `sepia`, `invert`, `hueRotate`, `colorMatrix` with 20 numbers and one `dropShadow` with `x`, `y`, `blur` and `color`, which defaults to black at 40 percent. A `blur` also takes the table of a [progressive blur](graphics2d.md#progressive-blurs) over the box of the node, without `area` and with the path of a picture of the package as its `image`. The node and everything inside it draw as one group, as the [filters of `haylen.graphics2d`](graphics2d.md#filters) do. |
| `backdrop` | string, table or list | Blurs what lies behind the box: `'glass'` for the glass of the theme, a table with `blur`, `saturation`, `brightness`, `tint`, `rim`, `rimWidth` and `refraction`, or a list of filter functions without a drop shadow. Its `blur` takes the table of a progressive blur as `filter` does. |
| `blendMode` | string | A blend mode of the [draw order](graphics2d.md#blend-modes), such as `'multiply'` or `'overlay'`, which mixes the node with what lies below as one group. |
| `mask` | table | A gradient paint over the box, or `{image = 'path'}`, each with a `mode` of `'inside'` or `'outside'`, which cuts the node and everything inside it as one group. |
| `clip` | string | `'none'`, `'bounds'`, which clips the content of the node and every node inside it to its box, or `'shape'`, which clips to its corners or its polygon too. The shadows and the outline of the box stay whole. |
| `properties` | table | The values of the [style properties](../ui/styles.md#style-properties) that the kind declares, each a color or a number by its name, such as `{needle = 'accent', needleWidth = 3}`. They move through `transition` and `transitions` like the other values. |
| `colors`, `metrics`, `fonts`, `surfaces`, `sounds` | table | Theme roles for the node and every node inside it, as the sections of a [theme file](#theme-files) give them. Every layer may set them, each over the one before, so the own `style` of a node wins over its classes. |

A color is a theme color role, such as `'accent'`, a color such as `'#FF2E9E62'`, `'#2E9E62'` or the short `'#F80'`, an `'oklch(0.7 0.15 250)'` color with an optional `/ alpha`, or a table `{r = 1, g = 0.5, b = 0, a = 1}`. A paint is a color, a gradient table such as `{gradient = 'linear', angle = math.pi / 2, stops = {'accent', {color = 'accentStrong', at = 0.8}}}`, where `gradient` is `'linear'`, `'radial'` or `'conic'`, `angle` is in radians clockwise from the x axis, so `math.pi / 2` runs from the top down, and `center` and `radius` are shares of the box, or a surface table such as `{surface = 'card'}`.

A key made of the names of states and conditions joined with dots, such as `hovered`, `dark` or `'checked.hovered'`, holds a block of values, which applies while every name of its key holds. Blocks apply in a fixed order: blocks of fewer names first, conditions before states, states in the order `selected`, `checked`, `indeterminate`, `expanded`, `empty`, `loading`, `invalid`, `readOnly`, `editing`, `dropTarget`, `dragging`, `hovered`, `focusWithin`, `focused`, `focusVisible` and `pressed`, and blocks with `disabled` last. The conditions are `compact` and `regular`, the width class of the area of the GUI below and from 600 points, `portrait` and `landscape`, `dark` and `light`, `highContrast`, `forcedColors`, `reducedMotion`, `reducedTransparency`, `rtl`, `coarsePointer`, `finePointer`, `hoverCapable`, `screenReader`, and the platforms `ios`, `ipados`, `tvos`, `visionos`, `macos`, `android`, `androidTv`, `web`, `windows` and `linux`, and `watch`, `car` and `headset` on a watch, in a car and on a headset, beside the platform `android` or `visionos`. The condition `forcedColors` holds while the system forces its colors, which Windows and browsers report, or while the app gives colors with [`ui.setForcedColors`](#uisetforcedcolorscolors).

A transition is `'none'`, a number of seconds, a duration of the theme (`'motion.short'`, `'motion.medium'` or `'motion.long'`), a spring of the theme (`'motion.snappy'` or `'motion.bouncy'`), or a table with these keys:

| Key | Value | Default | Meaning |
| --- | --- | --- | --- |
| `duration` | seconds or duration of the theme | `'motion.medium'` | How long the curve takes. |
| `delay` | seconds or duration of the theme | `0` | How long the transition waits before it moves. |
| `ease` | easing of the theme or `{x1, y1, x2, y2}` | `'motion.standard'` | The curve, `'motion.standard'`, `'motion.emphasized'`, `'motion.decelerate'` or `'motion.accelerate'`, or a cubic Bézier curve whose x values lie from 0 to 1. |
| `spring` | spring of the theme or `{stiffness, damping, mass}` | none | Moves the values by a spring instead of a curve. It takes no `duration` or `ease`, and keeps its speed when the target changes. Its `stiffness`, `damping` and `mass` are above 0, and `mass` defaults to 1. |
| `motion` | string | `'decorative'` | The value `'decorative'` ends at once under reduced motion. The value `'essential'` becomes a short cross-fade of the colors and the opacity there, while its geometry changes at once. |
| `properties` | list | every value | The values that `transition` moves: `'background'`, `'border'`, `'radius'`, `'shadows'`, `'outline'`, `'color'`, `'opacity'`, `'tint'`, `'transform'`, `'padding'`, `'margin'`, `'width'` and `'height'`. |

A value moves from the look on the screen, so a press that ends halfway turns back from where it is. Colors blend in Oklab, gradients stop by stop, shadows one by one, lengths side by side and corner by corner, corner shapes through the exponent of a superellipse, two polygons morph into each other with `radius`, a box that takes a polygon or gives it up switches halfway, and values without a number, such as the style of a border, switch halfway. Text values other than `color` and the sections of theme roles change at once. The [styles guide](../ui/styles.md#motion) explains how motion works.

The keys `appear` and `disappear`, at the top of a style or of a part, hold the values that the node moves from by its transitions when it shows for the first time and moves to when it leaves its GUI, such as `appear = {opacity = 0, transform = {translateY = 12}}`. They hold values only. A node that disappears stays on the screen, without input and focus and hidden from screen readers, until its motion ends.

Any other key names a part of the kind and holds a table of values and blocks for that part. Every kind has the part `focusRing`, whose `outline` draws the focus ring. These kinds paint their parts from a style:

| Kind | Parts |
| --- | --- |
| `button` | `icon`, `label` |
| `menuButton` | `icon`, `label`, `item`, `popup` |
| `xrButton` | `icon`, `label` |
| `checkbox` | `box`, `mark` with its `color`, `label` |
| `toggle` | `track`, `knob`, `label` |
| `slider` | `track`, `fill`, `knob` |
| `progress` | `track`, `fill`, `label` |
| `splitter` | `handle` |
| `combo`, `contextMenu`, `colorField`, `datePicker`, `timePicker`, `codeEditor`, `dataGrid` | `popup` |

The part `popup` paints the surface of the popup of its node with its box, and its `opacity` and `transform` move the popup around the middle of its edge next to the control. The node holds the state `expanded` while its popup is open, so the values of the part under `expanded` are the look of the open popup and its other values the look it grows from as it opens and fades to as it closes, by the transitions of the part. By default the popup grows from `scale = 0.96` and `opacity = 0` over `'motion.short'` with `'motion.decelerate'`. A popup that closes draws on, without input, focus or elements for screen readers, until its part ends its motion. The lists of a `codeEditor` and of the cells of a `dataGrid` take no motion by default, since they show and go with the edit they belong to.

```lua
local ui = require('haylen.ui')

ui.mount(ui.combo{id = 'mode', selected = 'easy', items = {{id = 'easy', text = 'Easy'}, {id = 'hard', text = 'Hard'}}, style = {
    popup = {
        radius = 16, opacity = 0, transform = {translateY = -8},
        transition = {duration = 'motion.medium', ease = 'motion.emphasized', properties = {'opacity', 'transform'}},
        expanded = {opacity = 1, transform = {translateY = 0}},
    },
}})
```

The values at the top of a style paint the box of the node of every kind, and its text values pass to every node inside. A color, a shadow or a radius repaints the node, while a value that takes room, such as a padding, a margin, a size, a border width or a text size, lays it out again.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 12,
    ui.button{text = 'Styled', style = {
        radius = 12, cornerShape = 'superellipse', border = {width = 2, color = 'accent'},
        shadows = {{y = 4, blur = 12}},
        background = {gradient = 'linear', angle = math.pi / 2, stops = {'accent', 'accentStrong'}}, color = 'onAccent',
        hovered = {background = 'accentHover'}, focusVisible = {outline = {width = 3, offset = 2}},
        compact = {padding = {4, 8}},
    }},
    ui.slider{value = 0.5, style = {track = {radius = 2}, knob = {radius = 4, shadows = {{y = 2, blur = 6}}}}},
    ui.row{gap = 12, style = {colors = {accent = '#FF2E9E62'}, metrics = {controlRadius = 40}},
        ui.button{text = 'Rounder and greener', variant = 'primary'},
    },
})
```

A role of the sections `colors` and the others takes its color each frame from the theme of the node, when the node gives a `theme`, or from the theme and styles around it, never from the colors of the same style. So `{colors = {accent = '#FFFF0000', border = 'accent'}}` gives the border the accent of the theme around the node.

Each error of a style starts with the property that holds it, such as `The property "style.border" of a "button"`:

- `The property "style" of a "<kind>" must be a table of style values, parts and blocks of states and conditions.`
- `... "style.<part>" ... names no part of a "<kind>", whose parts are "<part>", ... and "<part>".`
- `... "style.<part>" ... must be a table, since a key that is not a style value, a state or a condition names a part.`
- `... "style.<part>.<key>" ... is not a style value, a state or a condition.`
- `... "style.<block>" ... must be a table of the values of that case.`
- `... "style.<block>.<key>" ... is not a style value. A block holds values only and joins states and conditions with a dot, such as "selected.hovered".`
- `... must be a paint or a list of paints: a color such as "#FF2E7D32" or "accent", a gradient such as {gradient = "linear", stops = {"accent", "accentStrong"}}, or a theme surface such as {surface = "card"}.`
- `... must be a color such as "#FF2E7D32", "oklch(0.7 0.15 250)" or {r = 1, g = 0.5, b = 0, a = 1}, or a theme color such as "accent".`
- `... names a surface that the theme does not have, such as {surface = "card"}.`
- `... must name its gradient "linear", "radial" or "conic".`, `... must give its angle in radians.`, `... must give its center as {x, y} shares of the box.`, `... must give a radius above 0.`, `... must list its stops, such as {"accent", {color = "accentStrong", at = 0.8}}.` and `... must place its stops from 0 to 1 in order.`
- `... must be a width or a table with "width", "color", "style" and the sides.`, `... must give each side as a width or a table with "width" and "color".`, `... must give its width as a non-negative number.` and `... must give its style as "solid", "dashed" or "dotted".`
- `... must be a non-negative length, a percentage of the side such as "50%", or a table of the corners "topStart", "topEnd", "bottomStart" and "bottomEnd", each a radius or {x, y}.`
- `... must be "round", "cut", "superellipse" or "continuous", or a table with the "shape" and the "exponent" from 1 to 32.`
- `... must be "none", a table of a polygon such as {kind = "star", points = 8, rounding = 0.2}, or a table with a polygon in "start", one in "finish" and the "progress" between them.`, `... must give the polygons at both ends of its way, "start" and "finish".`, `... must name its kind "regular", "star", "circle", "rectangle", "pill" or "custom".`, `... must give its "points" as a whole number from 3 to 128.` and `... must list its "vertices" as tables with the shares "x" and "y" of the box and an optional "rounding" and "smoothing".`
- `... "style.polygon" ... describes no polygon.`, followed by the sentence that [`graphics2d.newPolygon`](graphics2d.md#graphics2dnewpolygonoptions) gives for its wrong value.
- `... must be a list of shadows, each a table with "x", "y", "blur", "spread", "color" and "inset".`
- `... must be a width or a table with "width", "color", "style" and "offset".`
- `... must be one, two or four non-negative numbers, or a table of sides such as "top" and "start".`, the same without `non-negative` for `margin`, and `... sets either "start" and "end" or "left" and "right", never both.`
- `... must name a theme font role such as "title" or a font family that the UI registered.`
- `... has the unknown key "<key>".` for a key that a table of a value does not take.
- `... must be "none", a number of seconds, a duration or a spring of the theme such as "motion.short" or "motion.snappy", or a table with "duration", "delay", "ease" or "spring" and "motion".`, `... must name a duration of the theme such as "motion.short", "motion.medium" or "motion.long", or a spring of the theme such as "motion.snappy" or "motion.bouncy".` and `... takes a "duration" and an "ease", or a "spring", which has no duration of its own.`
- `... must give its ease as an easing of the theme such as "motion.standard", or as the four numbers x1, y1, x2 and y2 of a cubic Bézier curve whose x values lie from 0 to 1.`, `... must give its spring as a spring of the theme such as "motion.snappy", or as a table with "stiffness" and "mass" above 0 and "damping" above 0.`, `... must give its duration and its delay as a number of seconds or a duration of the theme such as "motion.short".` and `... must give its motion as "decorative" or "essential".`
- `... must name its properties as a list such as {"background", "opacity"}.` and `... must name each of its properties, a value of every style among ... or a style property of the kind.`
- `... must be a table with "translateX", "translateY" and "scale", or "scaleX" and "scaleY".` and `... takes either "scale" or "scaleX" and "scaleY".`
- `The property "style.appear" of a "<kind>" must be a table of the style values the node moves from as it appears or to as it disappears.` and `... "style.appear.<key>" ... is not a style value that a node appears from or disappears to.`
- The range errors of numbers, such as `... must be from 0 to 5.` for `elevation`, and the errors of the sections of theme roles, which name the key inside the style, such as `The key "colors" of the property "style" of a "<kind>" has the unknown key "<name>".`, `The key "colors.<name>" of the property "style" of a "<kind>" needs a color such as "#FF2E7D32" or a theme color such as "accent" or "textMuted", not <value>.` and `The key "metrics.<name>" of the property "style" of a "<kind>" needs a number of 0 or more, not <value>.`

#### Theme colors

Colors are `'#RRGGBB'` or `'#AARRGGBB'` strings. The accent and the four tones `success`, `warning`, `danger` and `information` each come in four colors. They are a fill, the ink written on that fill, a subtle background, and a text color that reads on the window. The table lists the colors of `dark` and `light`.

| Role | Dark | Light | Used for |
| --- | --- | --- | --- |
| `background` | `#FF101418` | `#FFDDE2EC` | The screen behind the GUIs, which an app paints where no game shows, such as behind a menu, and the corners around a rounded `playArea`. The engine paints nothing with it on its own. |
| `window` | `#FF1B1E2B` | `#FFF4F5F9` | The background of floating windows and the outline of progress text. |
| `panel` | `#FF232739` | `#FFFFFFFF` | The fill of panels and dialogs. |
| `raised` | `#FF2C3147` | `#FFFFFFFF` | The fill of cards, buttons, fields and chips. |
| `tooltip` | `#FF0F111A` | `#FF1B1E2B` | The background of tooltips, messages and the counts of slots. |
| `overlay` | `#A0000000` | `#66000000` | The backdrop behind dialogs and the base of touch controls. |
| `shadow` | `#66000000` | `#291B1E2B` | The soft shadow under dialogs, windows, messages, tooltips, popovers and the popups of combos, menus and color fields. |
| `hover` | `#14FFFFFF` | `#0F000000` | The layer over hovered controls and rows. |
| `pressed` | `#24FFFFFF` | `#1F000000` | The layer over pressed controls. |
| `selection` | `#404C7DFF` | `#334C7DFF` | Selected rows, checked buttons and selected text. |
| `focus` | `#FF7AA2FF` | `#FF3A66E0` | The border of focused fields and the focus ring of the navigation target. |
| `caret` | `#FF7AA2FF` | `#FF3A66E0` | The text cursor of fields. |
| `border` | `#FF3A4058` | `#FFD6D9E4` | Borders and dividers. |
| `borderStrong` | `#FF525A7A` | `#FFB3B8CC` | Strong borders, hovered fields and empty slider tracks. |
| `scrollbar` | `#FF3A4058` | `#FFC9CDDB` | The thumb of scroll bars. |
| `scrollbarHover` | `#FF525A7A` | `#FFA9AEC2` | The thumb of hovered or held scroll bars. |
| `scrollbarTrack` | `#4D000000` | `#14000000` | The groove that the thumb of a scroll bar runs in, a shade of the surface under it. |
| `track` | `#FF3A4058` | `#FFCDD1DD` | The track of a switch that is off, and the color a `scrollbarTrack` image with `colorize` takes. |
| `knob` | `#FFFFFFFF` | `#FFFFFFFF` | The knob of switches. |
| `text` | `#FFE8EAF2` | `#FF1B1E2B` | The main text. |
| `textMuted` | `#FFA3A8BF` | `#FF5C6380` | Captions, placeholders, help lines and inactive tabs. |
| `textDisabled` | `#FF6A7090` | `#FFA3A8BF` | The text of disabled items. |
| `onTooltip` | `#FFE8EAF2` | `#FFF4F5F9` | The text of tooltips, messages and the counts of slots. |
| `accent` | `#FF4C7DFF` | `#FF3A66E0` | The accent fill of primary buttons, checked boxes, slider fills and the selected tab. |
| `accentHover` | `#FF6690FF` | `#FF4C7DFF` | The hovered accent fill and hovered links. |
| `accentStrong` | `#FF3A66E0` | `#FF2C52C0` | The pressed accent fill. |
| `onAccent` | `#FFFFFFFF` | `#FFFFFFFF` | Text and marks on the accent fill. |
| `accentBackground` | `#264C7DFF` | `#1F3A66E0` | The subtle accent background of selected chips and avatars. |
| `accentText` | `#FF8FB0FF` | `#FF2C52C0` | Accent text, such as links. |
| `success` | `#FF3DBE7A` | `#FF2E9E62` | The fill of the success tone. |
| `onSuccess` | `#FFFFFFFF` | `#FFFFFFFF` | The ink on the success fill. |
| `successBackground` | `#263DBE7A` | `#1F2E9E62` | The subtle background of the success tone. |
| `successText` | `#FF6FDCA0` | `#FF1F7A49` | The text of the success tone. |
| `warning` | `#FFF2B23A` | `#FFD9941C` | The fill of the warning tone. |
| `onWarning` | `#FF1B1E2B` | `#FFFFFFFF` | The ink on the warning fill. |
| `warningBackground` | `#26F2B23A` | `#1FD9941C` | The subtle background of the warning tone. |
| `warningText` | `#FFF7CB70` | `#FF9A6508` | The text of the warning tone. |
| `danger` | `#FFE5534B` | `#FFD0433B` | The fill of the danger tone and of destructive buttons. |
| `dangerHover` | `#FFEE6B64` | `#FFE5534B` | Hovered destructive buttons. |
| `dangerStrong` | `#FFC8423B` | `#FFB0352E` | Pressed destructive buttons. |
| `onDanger` | `#FFFFFFFF` | `#FFFFFFFF` | The ink on the danger fill. |
| `dangerBackground` | `#26E5534B` | `#1FD0433B` | The subtle background of the danger tone. |
| `dangerText` | `#FFFF8A84` | `#FFA8322B` | The text of the danger tone and of form errors. |
| `information` | `#FF3AA8E0` | `#FF2A8CC0` | The fill of the information tone. |
| `onInformation` | `#FFFFFFFF` | `#FFFFFFFF` | The ink on the information fill. |
| `informationBackground` | `#263AA8E0` | `#1F2A8CC0` | The subtle background of the information tone. |
| `informationText` | `#FF7FCBF2` | `#FF1D6A93` | The text of the information tone. |
| `glass` | `#8C1B1E2B` | `#8CFFFFFF` | The tint of [glass surfaces](#glass-surfaces), mixed over what lies behind them by its alpha. An opaque glass color draws them as plain surfaces. |
| `surfaceTint` | `#FF4C7DFF` | `#FF3A66E0` | The color a surface takes over its background by the tint of its level of elevation, which dark themes use more than shadows. |
| `codeKeyword` | `#FFB48CF2` | `#FF7A3FD1` | The color of the token `keyword` in a [code editor](#uicodeeditorproperties): the words of a language, such as `local`, `if` and `return`. |
| `codeType` | `#FFE8C46A` | `#FF9A6A00` | The color of the token `type` in a [code editor](#uicodeeditorproperties): the names of types, such as `float` and `vec3`. |
| `codeFunction` | `#FF5FA8F5` | `#FF1F5FC4` | The color of the token `function` in a [code editor](#uicodeeditorproperties): the names that a call names. |
| `codeConstant` | `#FFF09A5C` | `#FFB4530F` | The color of the token `constant` in a [code editor](#uicodeeditorproperties): the constants of a language, such as `true` and `nil`. |
| `codeNumber` | `#FFF09A5C` | `#FFB4530F` | The color of the token `number` in a [code editor](#uicodeeditorproperties): numbers. |
| `codeString` | `#FF8CCB6E` | `#FF3B7F1E` | The color of the token `string` in a [code editor](#uicodeeditorproperties): strings. |
| `codeEscape` | `#FF4FC6C0` | `#FF0A7F7A` | The color of the token `escape` in a [code editor](#uicodeeditorproperties): the escapes inside strings, such as a quote after a backslash. |
| `codeComment` | `#FF7C8499` | `#FF6B7385` | The color of the token `comment` in a [code editor](#uicodeeditorproperties): comments. |
| `codeOperator` | `#FF4FC6C0` | `#FF0A7F7A` | The color of the token `operator` in a [code editor](#uicodeeditorproperties): operators, such as `=` and `..`. |
| `codePunctuation` | `#FFA9B1C6` | `#FF4A5266` | The color of the token `punctuation` in a [code editor](#uicodeeditorproperties): brackets, commas and the other punctuation. |
| `codeProperty` | `#FFEE7A84` | `#FFB3303E` | The color of the token `property` in a [code editor](#uicodeeditorproperties): the keys of objects, such as the keys of JSON. |
| `codeDirective` | `#FFB48CF2` | `#FF7A3FD1` | The color of the token `directive` in a [code editor](#uicodeeditorproperties): the directives of a language, such as `@feature` of the Haylen shader language. |

#### ui.themeColor(role)

Returns a [color role](#theme-colors) of the active theme as a `haylen.Color` of [`haylen.math`](math.md). It returns what the UI draws, so it follows higher contrast and reduced transparency. An unknown role raises `The theme has no color role named "<role>".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({40, 40, 200, 12}, ui.themeColor('accent'))
    end,
})
```

#### Theme metrics

Metrics size the parts of the components. Both built-in themes share these values, in design units unless the table says seconds or a count.

| Metric | Default | Used for |
| --- | --- | --- |
| `controlHeight` | `64` | The height of buttons, fields, combos, sliders and the tab strip, and the least height of the rows of check boxes, radio buttons and toggles. So every control is a touch target of the same size, the size that the accessibility audits of the platforms ask for at the scales of phones. |
| `controlRadius` | `12` | The corner radius of controls, panels and windows. |
| `controlPaddingX` | `24` | The horizontal padding inside buttons, fields, alerts and messages. A button too narrow for its label with this padding keeps `contentSpacing` instead. |
| `controlPaddingY` | `12` | The vertical padding of settings rows, alerts, messages and text areas. |
| `itemSpacing` | `16` | The default gap of columns, rows and grids, and the space between the parts of a component. |
| `panelPadding` | `28` | The default padding of cards, panels and dialogs, and the margin of messages. |
| `borderWidth` | `2` | The width of borders and dividers. |
| `focusWidth` | `3` | The thickness of the focus ring and of the line under the selected tab. |
| `scrollbarSize` | `10` | The thickness of [scroll bars](#scroll-bars). |
| `scrollbarGap` | `8` | The space between scrolling content and its scroll bar, never fewer than 4 points of the screen. |
| `scrollbarInset` | `4` | The space between a scroll bar and the edges and rounded corners of its area. |
| `iconSize` | `36` | The size of button icons, row pictures and icons without a size, and the indent of tree levels. It grows with the text beside it, up to the `maxTextScale` of the node, while an icon with a `size` of its own keeps that size. |
| `choiceSize` | `36` | The size of check boxes and radio marks. |
| `sliderTrackHeight` | `10` | The height of the slider track. |
| `sliderKnobSize` | `34` | The size of the slider knob. |
| `toggleWidth` | `72` | The width of the toggle switch. |
| `toggleHeight` | `38` | The height of the toggle switch. |
| `progressHeight` | `22` | The smallest height of progress bars. |
| `badgePaddingX` | `14` | The horizontal padding of badges. |
| `badgePaddingY` | `4` | The vertical padding of badges. |
| `tabPaddingX` | `24` | The horizontal padding of each tab, and of the labels of segmented controls with room. |
| `listRowHeight` | `64` | The height of list, tree and table rows, and the smallest height of settings rows. A larger text scale makes the rows taller by what their lines grow, a caption included. |
| `dialogWidth` | `760` | The width of dialogs. |
| `toastWidth` | `560` | The widest a toast grows at a text scale of 1, and the width of snackbars, banners and the messages of a deck. |
| `tooltipWidth` | `520` | The width at which tooltips wrap. |
| `settingsLabelWidth` | `420` | The width of the label column of settings rows. |
| `caretWidth` | `2` | The width of the text cursor in fields. |
| `circularProgressSize` | `72` | The size of circular progress indicators without a size. |
| `circularProgressThickness` | `8` | The width of the ring of circular progress indicators without a thickness. |
| `slotSize` | `96` | The size of the slots of slot grids without a slot size. |
| `windowTitleHeight` | `56` | The height of the title bar of windows. |
| `pageIndicatorSize` | `14` | The size of the page dots of carousels. |
| `toggleKnobInset` | `4` | The space between the knob of a switch and the edge of its track, and between the picked segment of a segmented control and the border of its track. |
| `transitionDuration` | `0.15` | The seconds the transitions of the UI take: the knob of a switch, the fades of dialogs and their backdrops, and the fades and moves of messages. |
| `toastLimit` | `3` | The toasts one list of messages shows at once, while the others wait, and the messages a closed deck shows, while older ones hide behind them. The value `0` shows them all. |
| `toastRadius` | `999` | The corner radius of toasts, at most half the height of a toast of one line. So the default rounds every toast of one line into a pill, while snackbars take `controlRadius` and banners `panelRadius`. |
| `toastPeek` | `14` | How far each message behind the front of a closed deck of messages peeks out past the message in front of it. |
| `toneBarWidth` | `6` | The width of the tone bar of alerts. |
| `panelRadius` | `16` | The corner radius of panels, cards, dialogs, windows, banners and popups. The rows of a popup, the highlighted rows of a list or a collection in a card, and the title bar of a window follow it inside. |
| `contentSpacing` | `12` | The space between the box, the switch or the icon of a control and its text. |
| `focusGap` | `3` | The space between a control and its focus ring. |
| `disabledOpacity` | `0.5` | The opacity of disabled nodes. |
| `tooltipDelay` | `0.5` | The seconds the pointer rests on a node before its tooltip shows. |
| `longPressDuration` | `0.5` | The seconds a finger holds a context menu before it opens, and holds a row, a slot or an item before it lifts it. A theme that does not name it takes the time of the system on Android, which the person sets, as [`accessibility.settings()`](accessibility.md#accessibilitysettings) tells. |
| `touchTarget` | `44` | The least width and height of the area where a finger presses a control. A theme that does not name it takes the size that the system asks for, as [touch targets](../ui/pointer.md#touch-targets) lists. The value `0` keeps the finger to what shows. |
| `shadowSize` | `24` | How far the soft shadow of floating surfaces reaches past their edge. The shadow starts at half its color along the edge. A message casts it at a share of this reach, nearer and lighter. The value `0` turns shadows off. |
| `shadowOffset` | `6` | How far below its surface a shadow falls. |
| `chipHeight` | `48` | The height of chips. |
| `chipRadius` | `999` | The corner radius of chips, at most half their height. So the default rounds every chip into a pill. |
| `strokeWidth` | `2` | The width of the lines of drawn icons, such as the cross of a removable chip and the lens of a filter field. |
| `rowPadding` | `16` | The padding at the start and end of the rows of lists, trees, tables, popups and accordions. |
| `checkRadius` | `8` | The corner radius of check boxes. |
| `menuPadding` | `8` | The space between the edge of the popup of a combo, a menu button or a context menu and its rows. |
| `splitterSize` | `10` | The gap between the panes of a splitter, where its handle lies. |
| `scrollLine` | `64` | The distance that one step of a mouse wheel scrolls a `scroll`, a `collection`, a `textArea`, a `dialog` and a popup. A trackpad scrolls them by the points it moves instead. |
| `sliderValueWidth` | `96` | The least room a slider or a range slider keeps for the value it shows. So the tracks of the sliders of one column line up, whatever their ends. |
| `scrollFade` | `32` | The length of the fade to transparent along each edge of an area that scrolls where its content continues past the area. The value `0` draws none. |
| `readingWidth` | `880` | The widest line of the title and the message of an empty state, which keeps a long message easy to read on a wide screen. |
| `cellRadius` | `12` | The corner radius of the backgrounds of interactive collection cells and of the focus ring around them. |
| `refreshDistance` | `120` | How far a finger pulls past the start of a refreshable collection until letting go refreshes it. |
| `glassBlur` | `24` | The radius of the blur of [glass surfaces](#glass-surfaces). |
| `glassSaturation` | `1.6` | How much richer glass surfaces make the colors behind them. |
| `glassRim` | `0.5` | The strength of the rim of light along the edge of glass surfaces, from 0 to 1. |
| `glassRefraction` | `10` | How far past their edge glass surfaces bend the image behind them. |
| `overlayBlur` | `0` | The radius that blurs what lies behind the surfaces of [presentations](#uipresentscreen-options) and the lists of menus and pickers, which shows only through a surface that does not cover it. |
| `overlayOpacity` | `1` | How much of the color of those surfaces covers what lies behind them, from 0 to 1. Reduced transparency of the system covers it whole. |

#### ui.themeMetric(name)

Returns a [metric](#theme-metrics) of the active theme. The heights that hold a line of text come as the UI draws them, grown with the [text scale](#uisettextscalescale). An unknown metric raises `The theme has no metric named "<name>".`.

```lua
local ui = require('haylen.ui')

local rowHeight = ui.themeMetric('listRowHeight')
ui.mount(ui.list{height = rowHeight * 5, items = {{id = 'first', text = 'First'}}})
```

#### Theme fonts

A font role names a registered font and a size. Every role starts with the built-in font `default` in its regular style. The role `monospace` starts with the built-in font `monospace`, Space Mono, whose characters all take the same width. So code, tables of numbers and clocks line up in columns and keep their width as their digits change. Fonts are sized when drawn, so one registered font serves every role and size.

A role that sets `bold` or `italic` draws with that face of its font, when the font is a family that has it, and with its regular face otherwise. A [`richText`](#uirichtextproperties) of that role starts in that style, as if inside `[b]` or `[i]`.

A role joins letters such as f and i into the ligatures of its font, as prose takes them. A role with `ligatures = false` keeps a glyph for every letter. The `monospace` role does that, so code keeps its letters, and a `style` can do it for one node, such as a title that names a function or a list of keys. Labels and rich text of the `monospace` role also lay their text out as [code](../graphics/text.md#code), which breaks lines only between tokens, so a string or a path in a line of code never splits while it fits on a line.

The size of a role is the size of its em square in UI units. The em square is the square that the designer of a font draws every letter in, and it is what a font size means in every module of the engine and in design tools. So two fonts at one size draw their letters at one scale, whatever their ascents and descents, and a type scale works with any font without converting its sizes. A line of a role is as tall as its face from ascent to descent at that size, plus the line gap of the font. So a font with tall ascenders or deep descenders gets taller lines, not smaller letters. The function [`ui.themeFont`](#uithemefontrole) reports that height as `lineHeight`. The components and the `richText` of a role draw at that size.

| Role | Size | Used for |
| --- | --- | --- |
| `body` | `26` | Labels, fields, list rows and most text. |
| `caption` | `20` | Captions, badges, chips, tooltips and form field labels. |
| `button` | `26` | Button and tab labels, alert titles and avatar initials. |
| `heading` | `32` | Section titles, dialog titles and empty state titles. |
| `title` | `48` | Page header titles. |
| `monospace` | `18` | The text of color fields, code and columns of numbers. |

A font role with an empty font name or a size that is not above 0 raises the errors of [theme files](#theme-files). A font name that no TrueType family of the font library answers and that `fontFiles` does not list makes `ui.addTheme` and `ui.loadTheme` fail.

#### Fonts

The UI draws with the families of the font library of [`haylen.text`](text.md#textaddfontfamilyname-family-options). Theme font roles and the `[font=name]` tags of `ui.richText` name a family of the library, and `text.addFontFamily(name, familyOrFont, {owner})` adds one for as long as its owner lives. The families `default`, the default font of the engine, and `monospace` are always there, and `engine` and `engineMonospace` always mean the fonts that the engine embeds. A name that a later family covers draws with that family from the next frame, and with the family before it again once its owner ends.

A family gives every text component of the roles that name it its faces and fallback fonts:

- Labels, buttons and the other components draw with its regular face. They draw with its bold, italic or bold italic face when the role asks for that style and the family has that face.
- Every character that a face lacks draws from the fallback fonts, such as Japanese text from a font of Chinese, Japanese and Korean characters. It draws at the size of the em square of the face.
- A `ui.richText` draws with every face and fallback of the family, mono faces included.
- A theme role can name a family whose regular face is a TrueType or OpenType font, and the components take the TrueType faces and fallbacks of the family.
- A bitmap font, or a family with a bitmap regular face, serves only `ui.richText` and `[font=name]` tags.

The `fontFiles` of a theme add a family for each file, which belongs to the theme and leaves with it. So a theme file that names another font file after a hot reload draws its text with that one. A name that a family of the app or of the engine answers keeps that family, and of two themes that bring a family of one name, the one added last answers. A theme role whose name no family answers raises `The theme "<theme>" uses the font "<font>", which is neither a family of "text.addFontFamily" nor listed in "fontFiles".`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')
local ui = require('haylen.ui')

text.addFontFamily('story', text.newFontFamily({regular = assets.font('fonts/serif.ttf'), bold = assets.font('fonts/serif-bold.ttf'), fallbacks = {assets.font('fonts/cjk.ttf')}}), {owner = self})
text.addFontFamily('pixel', assets.font('fonts/pixel.fnt', {filter = 'nearest'}), {owner = self})

-- Labels draw Japanese from the fallback, and headings draw with the bold face.
ui.addTheme({name = 'story', fonts = {body = {font = 'story'}, heading = {font = 'story', bold = true}}})
ui.setTheme('story')
ui.mount(ui.column{ui.label{text = 'Chapter 1', font = 'heading'}, ui.label{text = '灯台守の物語'}})
```

#### ui.themeFont(role)

Returns a [font role](#theme-fonts) of the active theme as a table. The field `font` is the registered font name, and `size` is the size of its em square in UI units. The field `lineHeight` is the height of a line of the role at that size. The fields `bold` and `italic` are the style of the face the role draws with, and `ligatures` tells whether its letters join into the ligatures of the font. An unknown role raises `The theme has no font role named "<role>".`.

```lua
local ui = require('haylen.ui')

local title = ui.themeFont('title')
print(title.font, title.size, title.lineHeight, title.bold, title.italic, title.ligatures)
```

#### Theme surfaces

A surface paints a part of a component with a nine-slice image instead of flat colors, such as the wooden panels and ribbons of a textured game. A nine-slice image keeps its corners at their size times `scale`, while its edges and its center stretch or tile. When the bounds are too small for the borders of an axis, every border shrinks by the same factor, so the corners keep their shape and a round bar thinner than its image keeps round ends. The built-in themes have no surfaces. A hover or pressed surface that a theme leaves out falls back to the normal surface of the same button.

| Surface | Used by |
| --- | --- |
| `panel` | `panel`. |
| `card` | `card`. |
| `dialog` | `dialog`. |
| `tooltip` | The tooltips of every node. The text stays inside the `padding` of the surface. |
| `toast` | The toasts, snackbars and banners of [`ui.showMessage`](#uishowmessageoptions). Their text and indicator stay inside the `padding` of the surface. |
| `banner` | `pageHeader` with `banner = true`. |
| `button`, `buttonHover`, `buttonPressed` | Default, toolbar and icon buttons, menu buttons, dialog buttons and the buttons of number fields. |
| `buttonPrimary`, `buttonPrimaryHover`, `buttonPrimaryPressed` | Primary buttons. |
| `buttonDestructive`, `buttonDestructiveHover`, `buttonDestructivePressed` | Destructive buttons. |
| `field`, `fieldFocused` | Text fields, secret fields, text areas, filter fields, number fields, combos, color fields, steppers and key captures. |
| `check`, `checkChecked` | Check boxes. |
| `radio`, `radioSelected` | The marks of radio groups, empty and selected. The selected mark takes the `accent` color with `colorize`. |
| `track`, `trackFill`, `knob` | Toggles, sliders, range sliders and progress bars. The fill of toggles, sliders and progress bars stays inside the `padding` of the `track` surface, so a framed bar keeps its frame. A toggle fills its groove as its knob slides on. |
| `stickBase`, `stickKnob` | The ring and the knob of touch sticks. |
| `touchButton`, `touchButtonPressed` | Touch buttons. |
| `tab`, `tabSelected` | Tabs. |
| `chip`, `chipSelected` | Chips. |
| `badge` | Badges. |
| `segment`, `segmentSelected` | The strip of segmented controls and their selected segment. |
| `menu` | The popups of combos, menu buttons, context menus and color fields. |
| `window` | Windows. With a `titleBar` image, the window starts behind the middle of its title bar, so the bar caps it and no corner of the window shows around the ends of the bar. |
| `titleBar` | The title bar across the top of windows, and the band behind the title of dialogs across the content of the dialog, which only an image draws. The title stays inside the `padding` of the surface. |
| `close`, `closeHover`, `closePressed` | The close button of windows and messages, in place of the cross, drawn over the whole button. The `danger` color fills it with `colorize`. |
| `slot`, `slotHighlighted` | The slots of slot grids, and the selected or hovered slot. |
| `cell`, `cellHover`, `cellPressed`, `cellSelected` | The backgrounds of interactive collection cells: always, while hovered, while pressed and while selected. The state surfaces also mark the rows of lists, trees, tables, accordions and popups. Without images, the state surfaces paint the `hover`, `pressed` and `selection` colors, and `cell` paints nothing. |
| `scrollbar`, `scrollbarHover` | The thumb of [scroll bars](#scroll-bars), and the thumb while hovered or held, which falls back to `scrollbar`. |
| `scrollbarTrack` | The groove that the thumb of a scroll bar runs in, which the color `scrollbarTrack` paints without an image. |
| `focusRing` | The frame around the control that has the focus, in place of the line of the focus ring. It lies where the ring runs, `focusGap` and `focusWidth` away from the control. |

A surface image is an object with these keys. Insets of four numbers run clockwise from the top: top, right, bottom and left.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `image` | string | required | The texture path relative to the package `content/` folder, or an SVG document. The UI rasters an SVG document for the pixels its borders cover on the screen, at every scale and density, so its corners stay sharp. The regions of an SVG document are in its own units, `source` defaults to the whole document, and it draws with the `imageFilter` of the theme instead of `filter`. |
| `source` | `[x, y, width, height]` | whole texture | The region of the texture that holds the frame. |
| `slice` | insets | `0` | The border sizes cut from `source`, in texture pixels, as one, two or four numbers. Without it, the whole region is the center and stretches to the bounds, which suits round images. |
| `pieces` | list of nine `[x, y, width, height]` | none | The nine regions given one by one instead of `source` and `slice`, for art that ships as separate pieces. They go in reading order: top left, top, top right, left, center, right, bottom left, bottom and bottom right. |
| `scale` | number above 0 | `1` | The scale of the borders on screen. |
| `padding` | insets | `0` | The space in design units between the edge of the image and the content. It adds to the padding of the component. |
| `tint` | color | `'#FFFFFFFF'` | A color multiplied with the image. |
| `colorize` | boolean | `false` | Also multiplies the image with the color the component would fill the area with, such as the tone of a progress bar or the accent of a slider. So one light image serves every color. Without it, the image ignores that color. |
| `filter` | string | the filter of the app | The texture filter, `'linear'`, `'nearest'` or `'pixelArt'`. |
| `fill` | string | `'stretch'` | The value `'stretch'` or `'tile'` for the edges and the center. A tiled edge or center that is not empty must be at least 1 design unit wide and tall at `scale`. |

A surface image raises these errors, where `<surface>` is the key of the surface, such as `surfaces.panel`:

- `The key "<surface>" of "<path>" has the unknown key "<key>". ...` and `The file "<path>" lacks the key "<surface>.image".`
- `The key "<surface>.filter" of "<path>" needs "nearest", "linear" or "pixelArt", not <value>.` and `The key "<surface>.fill" of "<path>" needs "stretch" or "tile", not <value>.`
- `The key "<surface>.colorize" of "<path>" needs true or false, not <value>.`
- `The key "<surface>.pieces" of "<path>" needs nine rectangles, not <value>.`, and `The key "<surface>.pieces[0]" of "<path>" needs four numbers: x, y, width and height, not <value>.`, the same for `source`.
- `The key "<surface>.slice" of "<path>" needs one, two or four numbers, not <value>.`, the same for `padding`, and `The key "<surface>.slice[0]" of "<path>" needs a number of 0 or more, not <value>.` for a side that is negative.
- `The key "<surface>.slice" of "<path>" does not fit inside the picture. The left and right borders together take at most its width, and the top and bottom borders at most its height.`
- `The key "<surface>.scale" of "<path>" needs a number above 0, not <value>.`
- `The key "<surface>.tint" of "<path>" needs a color such as "#RRGGBB" or "#AARRGGBB", not <value>.`
- `The key "<surface>" of "<path>" tiles an edge or the center at less than 1 unit at its scale. Each tiled piece must be at least 1 unit wide and tall.`

A surface of the `style` of a node names the surface and the property in place of the file, such as `The key "tint" of the surface "panel" of the property "style" of a "button" needs a color such as "#RRGGBB" or "#AARRGGBB", not 3.`.

Borders of an SVG surface that do not fit inside the document stop the app once the document has loaded, with `The borders of a nine-slice must fit inside its source rectangle, with the left and right borders at most its width and the top and bottom borders at most its height.`.

```json
{
    "name": "parchment",
    "surfaces": {
        "dialog": {"image": "ui/parchment.png", "source": [0, 0, 96, 96], "slice": [24, 20], "scale": 2, "padding": 12},
        "badge": {"image": "ui/badge.png", "pieces": [[0, 0, 4, 4], [4, 0, 4, 4], [8, 0, 4, 4], [0, 4, 4, 4], [4, 4, 4, 4], [8, 4, 4, 4], [0, 8, 4, 4], [4, 8, 4, 4], [8, 8, 4, 4]], "tint": "#FFFFE0B0"},
        "card": null
    }
}
```

```lua
local ui = require('haylen.ui')

ui.loadTheme('themes/parchment.json')
ui.setTheme('parchment')
```

#### ui.themeSurface(surface)

Returns the image that the active theme paints a [surface](#theme-surfaces) with, or `nil` when the theme paints it with flat colors. The table holds these fields:

- `slice`, a `haylen.NineSlice2D` for `graphics2d.drawNineSlice`, and `scale`.
- `padding` as `{top, right, bottom, left}`.
- `tint`, a `haylen.Color`, and `colorize`.
- `vector`, the path of the SVG document, for a surface drawn from one. Its `slice` and `scale` then come from the raster that covers its borders on the screen at this moment, and `slice` is absent while that raster loads.

An unknown surface raises `The theme has no surface named "<surface>".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    render = function(self)
        local panel = ui.themeSurface('panel')
        if panel then
            graphics2d.beginScreen()
            graphics2d.drawNineSlice(panel.slice, {100, 100, 400, 240}, panel.tint, {borderScale = panel.scale})
        end
    end,
})
```

#### ui.themeImageFilter()

Returns the texture filter that the pictures of components load with in the active theme: `'nearest'`, `'linear'` or `'pixelArt'`. The key `imageFilter` of a [theme file](#theme-files) sets it, and a theme without it takes the filter of the app.

```lua
local ui = require('haylen.ui')

ui.addTheme({name = 'painted', imageFilter = 'linear'})
ui.setTheme('painted')
print(ui.themeImageFilter())
```

#### Theme sounds

A theme may give the interactions of the UI a sound each, such as a click for every press. The built-in themes play nothing. A theme starts loading its sounds in the background once it is registered, and the mixer plays them on the frame thread. The [UI guide](../ui/ui.md#sounds) explains how to choose them.

| Interaction | When it plays |
| --- | --- |
| `press` | A press of a button, an image button, a menu button, a combo, a tab, a list row, a table row, a tree row, a slot, a collection item, an item of a menu or a context menu, a dialog button, a message or its action, the clear button of a filter field or the header of an accordion section. |
| `focus` | The player moves the focus with the keyboard, a gamepad or a remote: a direction, Tab, `uiFocus` or a page of a collection. A pointer, a script and a screen reader move the focus without it. |
| `toggle` | A choice changes: a checkbox, a toggle, a radio group, a selectable chip, a segmented control or the pick of a combo. |
| `step` | A slider, a range slider or a stepper changes its value, or a step button of a number field is pressed. |
| `type` | The text of a text field, a secret field, a text area, a filter field or a number field changes as the player types, deletes or pastes. |

Each interaction maps to a table with these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sound` | string | | The sound file in the package assets. It is required. |
| `bus` | string | `'ui'` | The [audio bus](audio.md#buses) the sound plays through, so the bus mutes it and sets its volume. |
| `volume` | number | `1` | The volume of the sound, from 0. |
| `interval` | number | `0.05` | The shortest time in seconds between two plays of the interaction. |

An interaction plays one sound at a time. A play fades out the sound of the last play of the same interaction over 10 milliseconds, and a play that comes sooner than `interval` after the last play of the interaction plays nothing, so a held direction that moves the focus fast plays a steady row of ticks instead of a pile of them. The sounds play in the high contrast theme too, which takes the sounds of the theme the app chose, and screen readers and reduced motion never silence them. A sound that is still loading plays nothing.

These errors can happen:

- `The theme has no sound named "<name>".`
- `The key "sounds.<name>" of "<path>" needs an object, not <value>.` and `The key "sounds.<name>" of "<path>" has the unknown key "<key>". It takes "sound", "bus", "volume" or "interval".`
- `The file "<path>" lacks the key "sounds.<name>.sound".` and `The key "sounds.<name>.sound" of "<path>" needs the path of a sound file, not "".`
- `The key "sounds.<name>.bus" of "<path>" needs the name of an audio bus, not "".`
- `The key "sounds.<name>.volume" of "<path>" needs a number of 0 or more, not <value>.` and the same for `interval`.
- `The theme "<theme>" plays the sound file "<path>", which the package does not hold.`, when `ui.loadTheme` or `ui.addTheme` registers the theme.
- A sound file that cannot be decoded raises `The UI sound "<path>" could not be loaded.` with the reason when its interaction plays, and a bus that the mixer does not have raises `The UI sound "<path>" plays through the audio bus "<bus>", which does not exist. Add it with "audio.addBus" first.` then.

```lua
local audio = require('haylen.audio')
local ui = require('haylen.ui')

ui.addTheme({name = 'arcade', sounds = {
    press = {sound = 'audio/ui/click.ogg', volume = 0.8},
    focus = {sound = 'audio/ui/tick.ogg', interval = 0.08},
    toggle = {sound = 'audio/ui/switch.ogg'},
    step = {sound = 'audio/ui/step.ogg', volume = 0.6},
    type = {sound = 'audio/ui/key.ogg', volume = 0.7},
}})
ui.setTheme('arcade')

ui.mount(ui.column{
    ui.button{text = 'Play'},
    ui.button{text = 'Quiet', style = {sounds = {press = false}}},
    ui.toggle{text = 'Interface sounds', checked = true, onChange = function(event)
        audio.setBusMuted('ui', not event.checked)
    end},
})
```

#### ui.themeSound(interaction)

Returns the sound that the active theme gives an [interaction](#theme-sounds) as `{sound, bus, volume, interval}`, or `nil` when the interaction plays nothing. An unknown interaction raises `The theme has no sound named "<name>".`.

```lua
local ui = require('haylen.ui')

local press = ui.themeSound('press')
if press then
    print(press.sound, press.bus, press.volume)
end
```

### Focus and navigation

The focus marks the control that the keyboard, gamepads and TV remotes act on. Buttons, choices, inputs, list rows, slots, play areas and the other interactive parts of a GUI take it. The [UI guide](../ui/ui.md#move-the-focus-with-every-device) explains how the player moves it with each device.

#### Navigation actions

The UI moves the focus with these actions of [`haylen.input`](input.md#action-map). An app remaps one by defining an action with the same name in its action map, and the others keep their built-in bindings.

| Action | Built-in bindings | Use |
| --- | --- | --- |
| `uiAccept` | `key:enter`, `key:keypadEnter`, `key:space`, `button:south` | Presses the focused control. |
| `uiCancel` | `key:escape`, `button:east` | Goes back: closes the open popup or dialog, puts back a carried item, or sends `cancel`. |
| `uiLeft`, `uiRight`, `uiUp`, `uiDown` | the arrow keys, the directional pad and the left stick | Moves the focus. |
| `uiMenu` | `key:menu`, `button:north` | Opens the context menu around the focus. |
| `uiFocus` | `button:back` | Moves the focus from a play area to the control of its GUI that last had it, or to its first control, and back. |
| `uiPagePrevious`, `uiPageNext` | `key:pageUp` and `button:leftShoulder`, `key:pageDown` and `button:rightShoulder` | Scrolls the innermost collection around the focus by one view, and moves the focus to the first item of the new view. |
| `uiFirst`, `uiLast` | `key:home`, `key:end` | Moves the focus to the first or the last item of the innermost collection around the focus. |

```lua
local input = require('haylen.input')

-- The shoulder buttons also accept and go back, while every other action keeps its built-in bindings.
input.defineAction({name = 'uiAccept', type = 'button', bindings = {'key:enter', 'key:space', 'button:south', 'button:rightShoulder'}})
input.defineAction({name = 'uiCancel', type = 'button', bindings = {'key:escape', 'button:east', 'button:leftShoulder'}})
```

#### How the focus moves

- A direction moves the focus to the nearest control in that direction, and prefers controls in line with the focused one. A node that names a neighbor with `focusLeft`, `focusRight`, `focusUp` or `focusDown` sends it there instead.
- Some controls use left and right themselves while they have the focus: sliders, range sliders, steppers, segmented controls, the page dots of a carousel and the handle of a splitter.
- Tab and Shift Tab walk the controls in the order they draw, also out of a text field being edited. A text field they reach starts editing. While nothing has the focus, Tab goes to the first control of the topmost GUI with controls, and Shift Tab to its last one. So a keyboard alone, as a screen reader user has, enters a GUI that focuses nothing by itself.
- The focus stays inside its GUI, or inside the GUIs that share it with [`sharedFocus`](#guisharedfocus). A modal presentation and a menu keep it until they close, and then it returns to where it was.
- A GUI that stops drawing keeps the control that had the focus. That happens to the GUI of a covered scene, or to a GUI with `visible` set to `false`. Once the GUI draws again, the control gets the focus back, unless the focus moved elsewhere meanwhile. It keeps the control also when other GUIs covered it one after the other, and when it draws again while the one over it still slides away.
- When the GUI that holds the focus closes and nothing takes the focus back, such as a panel of an app beside its dock, the next direction moves it to the nearest control of the GUIs that share the focus with it.
- A control that goes away while its GUI still draws, such as a button that its own press disables, hands the focus of a player who navigates to the control nearest to it. A player of the mouse or a finger, who did not navigate, only loses the focus.
- A screen that a stack or a modal presentation shows gives its first control to a player who navigates, or who plays on a device without a pointer, such as a TV, while nothing has the focus. A control with `autofocus` takes it instead, also one that appears later, and [`ui.clearFocus`](#uiclearfocus) leaves the screen without a focus.
- A `window` belongs to the navigation of its GUI. A move reaches its controls from the rest of the GUI and brings it to the front. Closing it returns the focus to where it was.
- A node with `focusScope = true` keeps the focus while the focus is inside. A move never enters a scope from outside: only `autofocus`, the `focus` command or a click do.
- The property `focusWrap` wraps a move that would leave a node around to its other side, such as from the end of a row of cards back to its first card.
- A scroll brings the focused control into view, and so does a collection. A collection also keeps the focus on an item whose cell the wheel or a finger took out of view. The next direction or accept only brings that item back into view, and the one after it moves on or presses it.
- The directions also [scroll an area](#scrolling-with-the-focus) whose next control lies far away, so its text reads without a pointer.
- A collection binds the items around the focused one, so the focus reaches items that do not show yet. The property `focusWrap` of a collection, along its axis, wraps from its last item to its first, even when they do not show.
- The focused node reports `focus`, and the node that had the focus reports `blur`, as long as that node still draws.
- The action `uiCancel` closes the open popup or dialog, or puts back an item carried from a slot grid or a list. Otherwise it sends `cancel` to the innermost node with `focusScope` around the focus. Without one, it sends `cancel` to the root of the GUI that holds the focus, or of the topmost GUI when nothing has the focus. For a screen that a stack, tabs or a split show in a region, that is the root of the GUI of the region. A screen goes back from the `onCancel` handler of its root, as in the example below.
- The first press of a direction while the focus ring is hidden only shows where the focus is. The first accept shows the ring and presses the control.
- A [`playArea`](#uiplayareaproperties) takes the focus like a control: from a click, a touch, Tab, `uiFocus`, a move or the `focus` command. While it has the focus, the directions, accept and menu belong to the game, so they never move the focus or press a control. Cancel, Tab and `uiFocus` stay with the UI.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 16,
    -- The arrows walk the row of cards and wrap from the last one to the first.
    ui.row{id = 'cards', focusWrap = 'horizontal',
        ui.button{id = 'sword', text = 'Sword', autofocus = true, focusDown = 'buy'},
        ui.button{id = 'shield', text = 'Shield', focusDown = 'buy'},
        ui.button{id = 'bow', text = 'Bow', focusDown = 'buy'},
    },
    -- The focus stays inside the panel once it is there, and the action "uiCancel" reaches its "cancel" handler.
    ui.panel{focusScope = true, onCancel = function(event)
        event.gui:command('sword', 'focus')
    end,
        ui.button{id = 'buy', text = 'Buy'},
        ui.button{id = 'sell', text = 'Sell'},
    },
})
```

#### Scrolling with the focus

The directions of the keyboard, a gamepad or a remote also scroll, so the person reads the text above, between and below the controls of an area with the five keys of a remote. The rule holds for a `scroll` and a `collection` along their axis, the body of a `dialog`, a popup and a `textArea` that has the focus without editing:

- A direction moves the focus to the next control of the area when that control lies in view or up to half a view past it. The area then brings the control into view.
- A control that lies farther waits. The direction scrolls the area by half of its view, and the focus stays where it was. The direction that finds the control close enough moves the focus to it.
- Without another control that way, the direction scrolls the area until its content ends. Only then does the focus leave the area. A rest shorter than an eighth of the view, such as the padding of a page, scrolls in as the focus leaves.
- The opposite direction scrolls back, and it brings back the control that has the focus once it lies close enough. Accept brings that control back at once and presses nothing.
- An area that holds no control, such as a page of text, takes the focus itself, with the focus ring around it. Set `focusable = false` on it to keep it out of the navigation, such as the log of a HUD.
- Inside areas that sit in one another, the innermost one scrolls first.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 16,
    ui.scroll{id = 'terms', height = 480, ui.label{text = ('Keep the harbor clean. '):rep(200)}},
    ui.button{id = 'accept', text = 'Accept', onClick = function()
        print('Accepted.')
    end},
})
```

#### The focus ring

The ring shows around the focus once the player navigates, and a click or a touch hides it. On a device without a pointer, such as an Apple TV or an Android TV, it shows from the start. The theme colors it with `focus` and sizes it with the metrics `focusWidth` and `focusGap`. It follows the corners of the control. The theme surface `focusRing` replaces the line with an image, such as brackets at the corners or a glow. The property `focusRing = false` leaves it out of a node that draws the focus itself.

```lua
local math2d = require('haylen.math')
local ui = require('haylen.ui')

-- The button grows while it has the focus instead of showing the ring.
local shop = ui.mount(ui.button{id = 'offer', text = 'Lantern, 20 coins', focusRing = false,
    onFocus = function(event)
        event.gui:transform('offer').scale = math2d.vec2(1.05, 1.05)
    end,
    onBlur = function(event)
        event.gui:transform('offer').scale = math2d.vec2(1, 1)
    end,
})
```

#### Presses the UI keeps

A press that the UI answers itself never reaches the actions of the app. These presses read as up in the action map until they are released:

- Every navigation key and button, and the left stick, while a control has the focus.
- The keys and buttons of `uiCancel` and `uiFocus`, and Tab, while a play area has the focus.
- The keys and buttons of `uiCancel` that close a popup, a dialog, a closable window or a carried item, or that end the editing of a control.
- Every key while a text field edits, and every key and button while a `keyCapture` listens.

The functions [`input.keyCaptured`](input.md#inputkeycapturedkey), [`input.gamepadButtonCaptured`](input.md#inputgamepadbuttoncapturedbutton-index) and [`input.gamepadAxisCaptured`](input.md#inputgamepadaxiscapturedaxis-index) tell when a press belongs to the UI. A press that started in the game stays with the game until it is released, even once the focus moved to a control.

On an Apple TV and an Android TV, the player leaves the app by going back from its root screen, as Apple and Google ask. On other screens, [`window.setBackLeavesApp`](window.md#windowsetbackleavesappenabled) keeps that press inside the app, and an open popup or dialog always keeps it.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Options = {}
Options.__index = Options

function Options:enter()
    window.setBackLeavesApp(false)
    self.gui = ui.mount(ui.column{
        onCancel = function()
            scene.pop()
        end,
        align = 'center',
        focusWrap = 'vertical',
        ui.toggle{id = 'music', text = 'Music', autofocus = true},
        ui.toggle{id = 'sound', text = 'Sound'},
        ui.button{id = 'back', text = 'Back', focusUp = 'sound', onClick = function()
            scene.pop()
        end},
    })
end

function Options:exit()
    self.gui:close()
    window.setBackLeavesApp(true)
end

scene.push(setmetatable({}, Options))
```

#### ui.focused()

Returns a table that tells what holds the keyboard, gamepad and remote focus, or `nil` when no mounted GUI holds it. While a [surface](#surfacefocused) holds the keys, it tells the focus of its GUIs in place of that of the screen. The field `gui` is the [`Gui`](#gui), and `id` is the id of the focused node, which is `nil` for a node without an id. Inside a cell of a [`collection`](#uicollectionproperties), `id` is the id of the collection and `item` is the id of the item. Then `part` is the part of the template that holds the focus, or `nil` for a cell that takes the focus as a whole.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local menu = ui.mount(ui.column{
    ui.button{id = 'play', text = 'Play', autofocus = true},
    ui.button{id = 'quit', text = 'Quit'},
    ui.label{id = 'hint', text = ''},
})

scene.push({
    update = function(self, dt)
        local focus = ui.focused()
        if focus and focus.gui == menu then
            menu:set('hint', {text = focus.id == 'quit' and 'Leave the island' or 'Start a new run'})
        end
    end,
})
```

#### ui.focusOwner()

Returns what holds the keyboard, gamepad and remote focus. The value `'control'` means a control of a GUI. The value `'playArea'` means a [play area](#uiplayareaproperties), whose game gets the directions, accept and menu. The value `'none'` means nothing. While a [surface](#surfacefocused) holds the keys, the answer is about its GUIs in place of those of the screen.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    update = function(self, dt)
        if ui.focusOwner() == 'control' then
            return
        end
        local dx, dy = input.vector('move')
        print('The game moves by ' .. dx .. ', ' .. dy .. '.')
    end,
})
```

#### ui.clearFocus()

Takes the focus away from every GUI, those of [surfaces](#surface) included. Call it when gameplay starts, so a key that plays the game never presses a menu control that kept the focus. The directions stay with the app until a control takes the focus again.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.button{id = 'pause', text = 'Pause', align = 'end'})
ui.clearFocus()
```

#### ui.focusRingVisible()

Returns `true` while the focus ring shows. It shows once the player navigates with the keyboard, a gamepad or a remote, and always on a device without a pointer, such as a TV. A mouse click or a touch hides it again.

```lua
local ui = require('haylen.ui')

if ui.focusRingVisible() then
    print('The player navigates with keys, a gamepad or a remote.')
end
```

#### ui.usingPointer(id)

Without `id` it returns `true` while the mouse is over something the interface owns. That is an interactive component, an open dialog, menu or picker, or a card, a panel, a touch stick or a touch button. Empty space inside columns, rows and stacks lets the pointer through, even while a mouse button is held down on it. A [layer of a plugin](../ui/ui.md#layers-and-the-input-router) counts too, over what it covers and while it holds a press. While a finger drives the mouse through [`input.setTouchAsMouse`](input.md#inputsettouchasmouseenabled), it answers for that finger. The action map of [`haylen.input`](input.md) checks it by itself: while it is `true`, `mouse:` bindings read as released. So a click on a menu button never triggers an action bound to the same mouse button.

With the `id` of a finger of [`input.touches`](input.md#inputtouches) or [`input.controlTouches`](input.md#inputcontroltouches), it answers for that finger alone. A finger is the interface's when it landed on a touch control or pressed on something the interface owns, until it lifts, and also in the frame in which it lifts, when `input.touches` reports it as `'ended'`. Every other finger is the app's, a finger on a `playArea` among them, so a second finger on the world turns a camera while the thumb holds a touch stick. Check it before you treat a raw click or tap as an action in the world.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') and not ui.usingPointer() then
            print('The player clicked the world.')
        end
        for _, touch in ipairs(input.touches()) do
            if touch.phase == 'began' and not ui.usingPointer(touch.id) then
                print('The player touched the world.')
            end
        end
    end,
})
```

#### ui.covering(x, y)

Returns `true` where the interface covers the point `x` and `y` of the screen, in design units, with what it drew in the last frame, wherever the mouse and the fingers are. It counts what [`ui.usingPointer`](#uiusingpointerid) counts for a mouse at that point, so empty space and a `playArea` cover nothing. Use it for a point that no pointer gives, such as an aim in the middle of the view or the place of a character on the screen.

```lua
local ui = require('haylen.ui')

local x, y = camera:project(shop.position)
if not ui.covering(x, y) then
    print('The person sees the shop.')
end
```

#### ui.usingWheel()

Returns `true` while the interface uses the wheel of the mouse, such as over a list, a dialog or a panel of a 3D world. Over a node of the 3D world that the person may drag, `ui.usingPointer()` is `true` and `ui.usingWheel()` is `false`, so a camera of your own still zooms there. The function [`input.scrollCaptured`](input.md#inputscrollcaptured) gives the answer of the end of the frame before, as the camera controls read it.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    zoom = 1,
    update = function(self, dt)
        local _, scroll = input.mouseScroll()
        if not ui.usingWheel() then
            self.zoom = self.zoom * 1.1 ^ scroll
        end
    end,
})
```

#### ui.usingKeyboard()

Returns `true` while the interface uses the keyboard, such as while a text field has the focus or a [layer of a plugin](../ui/ui.md#layers-and-the-input-router) holds a key it took. Check it before you treat key presses as gameplay input.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    update = function(self, dt)
        if input.keyPressed('space') and not ui.usingKeyboard() then
            print('Jump.')
        end
    end,
})
```

#### ui.gestureDecisions()

Returns how the [gesture arenas](../ui/pointer.md#the-gesture-arena) of the last pointers that went down on the GUIs ended, at most 16 and the oldest first, such as for a panel that shows what a finger did while you tune a screen. Each one is a table with these fields:

| Field | Type | Description |
| --- | --- | --- |
| `pointer` | integer | The id of the pointer among those of its device. The mouse is `0`. |
| `device` | string | The value `'mouse'`, `'touch'` or `'pen'`. |
| `reason` | string | Why the arena ended: `'claimed'` by a control that claims the pointer, `'caught'` by a finger on content that glides, `'slop'` once the pointer travelled past the slop, `'longPress'` once it was held still, `'released'` when it went up, `'cancelled'` when its presses ended without a winner, `'unwanted'` when no node wanted it and `'pinched'` when two fingers started a pinch. |
| `gesture` | string | The gesture that won: `'tap'`, `'longPress'`, `'dragSource'`, `'claim'`, `'scrollHorizontal'`, `'scrollVertical'`, `'panHorizontal'`, `'panVertical'`, `'pinch'` or `'swipe'`. It is absent when no gesture won. |
| `id`, `kind` | string | The id and kind of the node whose gesture won, absent when no gesture won or the node is gone. |
| `time` | number | The real time of the UI when the arena ended, in seconds. |

```lua
local ui = require('haylen.ui')

for _, decision in ipairs(ui.gestureDecisions()) do
    print(decision.device .. ' ' .. decision.pointer .. ': ' .. (decision.gesture or 'nothing') .. ' (' .. decision.reason .. ')')
end
```

### Accessibility

The UI works with the screen readers and the accessibility settings of each platform. The [UI guide](../ui/ui.md#accessibility) explains what it does on its own.

#### Screen readers

The GUIs describe themselves to the screen readers of each platform. Every control, text and heading becomes an element with its role, label, value and state. The page of [`haylen.accessibility`](accessibility.md#screen-readers) lists what each kind says and where each platform reads it. These [common properties](#common-properties) say what a kind cannot know:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `accessibilityLabel` | text | none | What screen readers say the node is, instead of what its kind describes, such as the name of an icon button. A node with a label is an element of the screen reader tree, even when its kind is not. |
| `accessibilityHint` | text | the tooltip | What screen readers say the node does, after a pause. The tooltip of a control that has no other name, such as a button with an icon alone, is its label instead. |
| `accessibilityRole` | string | from the kind | What screen readers say the node is. It is one of the roles of [`accessibility.elements`](accessibility.md#accessibilityelements), such as `'heading'` for a label that titles a section. |
| `accessibilityRoleDescription` | text | none | The name of the role that screen readers say in place of the name of the role, such as `'Gauge'` for a slider that the app draws as a gauge. The node keeps the actions and the states of its role. Where each platform says it, the [screen readers](accessibility.md#screen-readers) table of roles of their own tells. |
| `accessibilityLive` | string | from the kind | How screen readers tell a change of the label or the value of the node: `'off'` until the person reaches it, `'polite'` after what the reader says now, or `'assertive'` at once, such as a score or the status of a download. An `alert` is `'assertive'`, and every other kind is `'off'`. |
| `accessibilityHidden` | boolean | `false` | Leaves the node and every node inside it out of what screen readers read, such as decoration that repeats a text. |

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{
    ui.label{text = 'Inventory', accessibilityRole = 'heading'},
    ui.label{id = 'saving', text = 'Saved', accessibilityLive = 'polite'},
    ui.button{icon = 'ui/gear.png', variant = 'icon', accessibilityLabel = 'Settings', accessibilityHint = 'Opens the settings of the game'},
    ui.image{image = 'ui/divider-vine.png', accessibilityHidden = true},
})
```

#### Accessibility settings

The UI follows the [accessibility settings](accessibility.md) of the system without any code:

- While the system asks for higher contrast, the UI draws the theme that the `highContrast` key of the chosen theme names.
- While the system asks for reduced transparency, it draws the colors `window`, `panel`, `raised`, `tooltip` and `glass` of the theme opaque, so [glass surfaces](#glass-surfaces) draw as plain ones.
- While the system forces its own colors, it draws every color role in one of those colors, as the `forcedColors` of the theme maps them, until the app gives colors of its own with `ui.setForcedColors`.
- Its text follows the text size of the system along the curve of the system, so each step of the type scale grows by its own factor, until the app sets a text scale of its own with `ui.setTextScale`. A node bounds the growth of its text with `maxTextScale`.

#### ui.setForcedColors(colors)

Draws every color role of the themes in forced colors that the app gives, by the meaning of each role, as the UI does while the system forces its own colors, such as for a contrast mode of the app or to check how it looks in that mode. The `colors` table gives every color of the system, `canvas`, `canvasText`, `linkText`, `grayText`, `highlight`, `highlightText`, `buttonFace` and `buttonText`, and `nil` follows the colors that the system forces again, which is how the UI starts. A table without a color raises `The forced colors of the UI need the color "<name>".`.

```lua
local ui = require('haylen.ui')

ui.setForcedColors({canvas = '#000000', canvasText = '#FFFFFF', linkText = '#FFFF00', grayText = '#3FF23F', highlight = '#1AEBFF', highlightText = '#000000', buttonFace = '#000000', buttonText = '#FFFFFF'})
ui.setForcedColors(nil)
```

#### ui.setTextScale(scale)

Sets how much larger the text of every GUI draws than the font sizes of its theme and styles. The `scale` is a number from 0.5 to 4. Without one, or with `nil`, the text follows the text size of the system, as [`accessibility.settings().textScale`](accessibility.md#accessibilitysettings) reports it, and it is how the UI starts. Controls grow with their text: the metrics `controlHeight`, `listRowHeight`, `chipHeight` and `windowTitleHeight` grow by as much as the line of text that they hold. So a layout made for the normal size keeps its text inside its controls. Any other value raises `The text scale of the UI is a number from 0.5 to 4. Leave it out to follow the text size of the system.`.

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

ui.setTextScale(preferences.get('textScale'))
```

#### ui.textScale()

Returns the text scale that `ui.setTextScale` set, or `nil` while the text follows the system, so the value goes back into the setter.

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

preferences.set('textScale', ui.textScale())
```

#### ui.resolvedTextScale()

Returns the text scale the UI draws with, the one that the app set or the one of the system.

```lua
local ui = require('haylen.ui')

print('Text draws at ' .. ui.resolvedTextScale() .. ' times its size.')
```

### Inspecting GUIs

These functions show the development tools what the GUIs hold, so a tool or a test finds why a node sits where it sits, looks the way it looks or takes the focus. The [developer tools guide](../tools/developer-tools.md#the-gui-inspector) explains how to use them. The tree and the style of one GUI come from its methods [`gui:inspect`](#guiinspect) and [`gui:inspectStyle`](#guiinspectstyleid). They cover the GUIs of the screen and those of every [surface](#surface). Sizes and positions are in the design coordinates of screen canvases or in the UI units of the surface of the GUI, like `gui:bounds`. A UI that nobody inspects records nothing, so these tools cost nothing until they are on.

#### ui.setInspecting(inspecting)

Turns the inspector of the GUIs on or off. While it is on, every node records the clip it draws in, which [`gui:inspect`](#guiinspect) reports, and the events of the nodes join the [event log](#uieventlog). Turning it off clears the log.

```lua
local ui = require('haylen.ui')

ui.setInspecting(true)
```

#### ui.inspecting()

Returns `true` while the inspector of the GUIs is on.

```lua
local ui = require('haylen.ui')

print('The inspector is ' .. (ui.inspecting() and 'on' or 'off') .. '.')
```

#### ui.setLayoutBoundsVisible(visible)

Draws the layout of every node over the GUIs, or stops drawing it. The margin of a node shades in orange, its padding in green, its border box outlines in blue, and a clip that cuts the node outlines in red, so a node that takes more or less room than you expect shows at once.

```lua
local ui = require('haylen.ui')

ui.setLayoutBoundsVisible(true)
```

#### ui.layoutBoundsVisible()

Returns `true` while the layout of the nodes draws over the GUIs.

```lua
local ui = require('haylen.ui')

ui.setLayoutBoundsVisible(not ui.layoutBoundsVisible())
```

#### ui.focusPath()

Returns the path of the focus, or `nil` when no mounted GUI holds it. The field `gui` is the [`Gui`](#gui) that holds it, `nodes` lists the nodes from the root of that GUI to the focused node, each a table with its `kind` and its `id`, which is `nil` for a node without one, and `item` and `part` tell the item and the part of a [collection](#uicollectionproperties) cell that holds the focus, as in [`ui.focused`](#uifocused).

```lua
local ui = require('haylen.ui')

local path = ui.focusPath()
if path then
    local names = {}
    for _, node in ipairs(path.nodes) do
        names[#names + 1] = node.id or node.kind
    end

    print('The focus is on ' .. table.concat(names, ' > ') .. '.')
end
```

#### ui.focusTargets()

Returns the controls that the focus could move to in the last frame, those of the screen and then those of every [surface](#surface) that drew, in the order they drew. Each target is a table with its `gui`, its `surface`, which is `nil` on the screen, the `id` of its node, the `item` and the `part` of a collection cell, its `bounds`, and the booleans `focused` for the target that holds the focus, `playArea` for a [play area](#uiplayareaproperties), `shown` for a target that the screen shows and `editable` for a field that takes text. A tool draws them to show where the arrows, the gamepad and the remote can go.

```lua
local ui = require('haylen.ui')

for _, target in ipairs(ui.focusTargets()) do
    if target.focused then
        print('The focus is on ' .. tostring(target.id) .. ' at ' .. target.bounds.x .. ', ' .. target.bounds.y .. '.')
    end
end
```

#### ui.eventLog()

Returns the events that the nodes reported while the inspector was on, the oldest first, up to the newest 200. Each event is a table with the `frame` it came in, the `kind` and the `id` of its node, its `name` as handlers hear it, its fields in `value`, and the `item` and the `index` of a collection cell that reported it.

```lua
local ui = require('haylen.ui')

for _, event in ipairs(ui.eventLog()) do
    print(event.frame .. ': ' .. event.kind .. ' ' .. tostring(event.id) .. ' reported ' .. event.name .. '.')
end
```

#### ui.clearEventLog()

Empties the [event log](#uieventlog).

```lua
local ui = require('haylen.ui')

ui.clearEventLog()
```

#### ui.counters()

Returns how much work the UI did in the last frame, so a frame that lays out or paints more than it should shows in numbers. The windows of the debug tools stay out of them. The table holds three groups:

| Field | Description |
| --- | --- |
| `layout.measures` | The measures that worked out the content of a node. |
| `layout.cacheHits` | The measures that the cache of a node answered. |
| `layout.arranges` | The arranges that placed the content of a node. |
| `layout.roots.area`, `layout.roots.environment` and `layout.roots.change` | The subtrees that laid out again because their GUI got another area, because what every node reads changed, such as the theme or the text scale, or because a node in them changed. |
| `style.changes` | The nodes whose states or conditions changed. |
| `style.resolves` | The changes that resolved the style again. |
| `style.cacheHits` | The changes that the style cache of the node answered. |
| `paint.records` | The nodes that recorded their paint again. |
| `paint.kept` | The nodes that kept the paint they recorded before. |
| `paint.highlights` | The nodes that only changed their highlight, such as a hover or a press. |

```lua
local ui = require('haylen.ui')

local counters = ui.counters()
print(counters.layout.measures .. ' measures and ' .. counters.paint.records .. ' records in the last frame.')
```

### Collections

A [`collection`](#uicollectionproperties) builds its cells from templates and binds them to the items of the app. This section describes the types, templates and bindings that the property `types` holds, how the player reorders items, and complete examples. The [`UiCollection`](#uicollection) gives a collection its items, and a [`UiCell`](#uicell) is one of its cells. The [long lists guide](../ui/ui.md#long-lists) explains the ideas behind them.

#### Types and templates

Each entry of `types` names a type and holds its definition. Every item names its type in its `type` field. A collection of one type does not need it.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `template` | node | required | The tree that every cell of the type is built from, in the [screen format](#screen-format). |
| `estimatedSize` | number from 0 to 100000 | `0` | The length along the axis of an item of the type before it is measured. The value `0` learns it from the measured items of the type, starting from the theme `listRowHeight`. |
| `span` | integer from 1 to 64, or `'full'` | `1` | The lanes a cell of a grid takes. The value `'full'` takes the whole line. In a staggered grid, a cell that spans more than one lane takes the whole line below the longest lane, as a section header does. |
| `sticky` | boolean | `false` | Pins the current item of the type at the start of the view while the items after it scroll under it, until the next one pushes it out, as section headers do. An item whose template has no background or glass of its own ends the others at its edge, where they fade out. |
| `interactive` | boolean | automatic | Makes the whole cell one focus target. It reports `select` when pressed and paints the cell surfaces of the theme behind it. By default, a cell is interactive when its template has no part that takes the focus. So a row of labels and pictures takes the focus as a whole, and a row with a toggle lets the toggle take it. |

A template is a node tree with two keys that only templates take:

- The key `part` names a node of the template, unique in it, so that binders, events and `cell:set` can refer to it. A template takes no `id`, since it is built many times. It takes no handlers either, since the events of every part arrive at the collection with the part name.
- The key `bind` maps properties of the node to fields of the item, such as `bind = {text = 'title', image = 'picture'}`. The pseudo fields `'$index'`, the index of the item from 1, and `'$selected'`, whether it is selected, bind what the item does not hold. When the item lacks a field, the property takes its value in the template. So give templates a value for every property that some items leave out, which keeps reuse cheap.

Templates do not hold a `scroll` or another `collection`, whose offsets and nested items a cell cannot reuse. The cells of a collection never count against the node limit of their GUI.

```lua
local ui = require('haylen.ui')

-- Headers of one type stay pinned over the rows of the other type until the next header pushes them out.
local gui = ui.mount(ui.collection{id = 'shop', height = 600, types = {
    header = {template = ui.sectionTitle{part = 'title', bind = {text = 'title'}}, sticky = true, estimatedSize = 48},
    item = {template = ui.row{gap = 16,
        ui.label{part = 'name', bind = {text = 'name'}, grow = 1},
        ui.label{part = 'price', bind = {text = 'price'}},
    }},
}})

gui:collection('shop'):setItems({
    {id = 'tools', type = 'header', title = 'Tools'},
    {id = 'axe', type = 'item', name = 'Axe', price = 12},
    {id = 'rope', type = 'item', name = 'Rope', price = 3},
    {id = 'food', type = 'header', title = 'Food'},
    {id = 'bread', type = 'item', name = 'Bread', price = 2},
})
```

#### Bindings

Bindings write back. When the player changes a bound property, such as the `checked` of a toggle bound to `on`, the collection stores the new value in that field of the item. It does so before the handlers of the event run. So the handlers read the item already changed, and the next bind of the item shows it.

Before a cell shows another item, every part takes the values of its template again. Properties that a binder or `cell:set` changed go back to their template values. A part that the player changed, or whose changed property the template leaves out, is built again from the template. Controls keep the state the UI keeps for them, such as the knob of a toggle, by the item they show, never by the cell. So no state passes from one item to the next.

A binder, which [`collection:setBinder`](#collectionsetbindertype-binder) registers, fills in what a binding cannot express. Page loaders and the binders of the items ahead of the view run before the GUIs draw, once per frame, and the binders of the items that a jump brings run as the collection draws. Lua code may change the properties of nodes while a binder or a page loader runs, but not the items of the collection or the nodes of its GUI.

```lua
local ui = require('haylen.ui')

local alarms = {{id = 'dawn', time = '06:00', on = true}, {id = 'noon', time = '12:00', on = false}}
local gui = ui.mount(ui.collection{id = 'alarms', height = 400, types = {
    alarm = {template = ui.row{gap = 16,
        ui.label{part = 'time', bind = {text = 'time'}, grow = 1},
        ui.toggle{part = 'switch', bind = {checked = 'on'}},
    }},
}, onChange = function(event)
    -- The toggle already wrote its value into the field "on" of the item.
    print(event.cell.item, alarms[event.cell.index].on)
end})

gui:collection('alarms'):setItems(alarms)
```

#### Reordering

A collection with `reorderable = true` lets the player move its items. It reports each move as `reorder` and does not change the items itself. The app moves the item in its data, usually with `collection:move(event.from, event.to)`, and the other items slide to their new places.

- The mouse lifts an item that it drags past a few units. A finger lifts an item that it holds still for the theme `longPressDuration`, since a finger that moves at once scrolls.
- The lifted item follows the pointer above the other cells, along the axis of a list and freely in a grid, and the other items open the place where it lands. A grid with items that span lanes and a staggered grid keep their items in place, and a bar in the gap marks where the item lands. The item slides from the hand into its place, and an item that lands nowhere, or whose press the system takes away, slides back. With `animateChanges = false` or the reduced motion of the system, every item takes its place at once.
- Near an end, the item scrolls the view, faster the closer it gets. It scrolls the `scroll` around a collection that shows all its items.
- The pointer starts a lift from any part of a cell, also from a control inside it, which then does not report its press.
- The keyboard, gamepads and remotes move the items of interactive cells. Accept on the item pressed last picks it up, so the first accept presses an item and the second one picks it up. The focus moves to another item, and accept there drops it. Accept on the carried item, or `uiCancel`, puts it back.
- The action `uiCancel`, such as Escape, also puts back the item that the pointer holds. The event `dragEnd` tells the end of every lift, with `dropped` as `true` when the collection reported a `reorder`.

```lua
local ui = require('haylen.ui')

local tasks = {{id = 'wood', text = 'Gather wood'}, {id = 'fire', text = 'Light the fire'}, {id = 'fish', text = 'Catch a fish'}}
local gui = ui.mount(ui.collection{id = 'tasks', height = 400, reorderable = true, types = {
    task = {template = ui.label{part = 'text', bind = {text = 'text'}}},
}, onReorder = function(event)
    event.gui:collection('tasks'):move(event.from, event.to)
end})
gui:collection('tasks'):setItems(tasks)
```

#### Template errors

The collection reports these errors when the GUI mounts or a `set` changes it:

- `A "collection" needs at least one type in "types".` and `The property "types" of a "collection" must map type names to type definitions.`, which a table of more than 4096 types raises too.
- `The template of the type "<type>" has a problem. A template is limited to 64 levels.` and `The component kind "<kind>" takes at most <count> children.`
- `The type "<type>" of a "collection" needs a "template" node.` and `Unknown key "<key>" in "collection.types.<type>".`
- `The "estimatedSize" of the type "<type>" must be a number from 0 to 100000.`
- `The "span" of the type "<type>" must be a whole number from 1 to 64 or "full".`
- `The "sticky" of the type "<type>" must be "true" or "false".`, and the same for `interactive`.
- `A node inside a collection template names itself with "part", not "id".` and `The "part" of a "<kind>" in the template of the type "<type>" must be a non-empty string.`
- `A collection template takes no handlers. Handle the events of its parts on the collection, where they arrive with "part" and "cell".`
- `The part "<part>" is used more than once in the template of the type "<type>".`
- `The "bind" of a "<kind>" in the template of the type "<type>" must map property names to field names.`
- `The template of the type "<type>" cannot hold a "scroll" or a kind of collection, such as "collection" or "dataGrid".`
- `The template of the type "<type>" has a problem.`, followed by the error of the node, such as `The property "width" of a "label" must be a non-negative number or "auto".`
- `The property "placeholder" of a "collection" names the type "<type>", which it does not declare.`
- `The sticky type "<type>" of a grid collection must span the whole line.`, or of a `staggered` collection.
- `The property "selected" of a "collection" must be a list of item ids.`, and the usual property errors, such as `The property "axis" of a "collection" must be "vertical" or "horizontal".`

An item whose bound value a part does not accept stops the app when its cell binds. The message is `The item "<item>" gives the part "<part>" a value it does not accept.`, followed by the property error. For a node without a part, it names `a "<kind>" of its cell` instead.

#### Examples

A chat of mixed message types with a binder:

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Chat = {}
Chat.__index = Chat

function Chat:enter()
    self.sent = 0
    self.messages = {
        {id = 'day-1', type = 'day', text = 'Monday'},
        {id = 'm-1', type = 'incoming', author = 'Ana', text = 'Ready for the night watch?'},
        {id = 'm-2', type = 'outgoing', text = 'Almost, my bow needs a new string.'},
        {id = 'n-1', type = 'notice', text = 'Leo joined the camp'},
    }
    self.gui = ui.mount(ui.column{padding = 24, gap = 16, onCancel = function() scene.pop() end,
        ui.collection{id = 'chat', grow = 1, stickToEnd = true, types = {
            day = {template = ui.label{part = 'text', bind = {text = 'text'}, font = 'caption', color = 'textMuted', textAlign = 'center'}, interactive = false},
            incoming = {template = ui.card{ui.label{part = 'author', bind = {text = 'author'}, font = 'caption', color = 'accentText'}, ui.label{part = 'text', bind = {text = 'text'}}}},
            outgoing = {template = ui.card{ui.label{part = 'text', bind = {text = 'text'}}, ui.label{part = 'state', text = '', font = 'caption', color = 'textMuted'}}},
            notice = {template = ui.alert{part = 'notice', bind = {message = 'text'}, tone = 'information'}, interactive = false},
        }, onSelect = function(event) print('Opened the message ' .. event.item .. '.') end},
        ui.textField{id = 'draft', placeholder = 'Message', returnKey = 'send', onSubmit = function(event) self:send(event.value) end},
    }, {owner = self})
    self.chat = self.gui:collection('chat')
    self.chat:setItems(self.messages)
    self.chat:setBinder('outgoing', function(cell, item)
        cell:set('state', {text = item.pending and 'Sending' or 'Delivered'})
    end)
end

-- The new message lands at the end, and the chat stays at the end because it sticks to it.
function Chat:send(value)
    if value == '' then
        return
    end
    self.sent = self.sent + 1
    self.chat:insert(#self.messages + 1, {{id = 'out-' .. self.sent, type = 'outgoing', text = value, pending = true}})
    self.gui:set('draft', {value = ''})
end

scene.push(setmetatable({}, Chat))
```

A store grid with sticky sections and multiple selection:

```lua
local ui = require('haylen.ui')

local catalog = {}
for section, title in ipairs({'Tools', 'Food', 'Boats'}) do
    catalog[#catalog + 1] = {id = 'section-' .. section, type = 'section', title = title}
    for item = 1, 30 do
        catalog[#catalog + 1] = {id = title .. '-' .. item, type = 'product', name = title .. ' ' .. item, price = (item * 7) .. ' coins'}
    end
end

local gui = ui.mount(ui.collection{
    id = 'store',
    layout = 'grid',
    minCellSize = 320,
    cellAspect = 0.75,
    selection = 'multiple',
    padding = 24,
    types = {
        section = {template = ui.sectionTitle{part = 'title', bind = {text = 'title'}}, span = 'full', sticky = true},
        product = {template = ui.card{
            ui.label{part = 'name', bind = {text = 'name'}, wrap = false},
            ui.badge{part = 'price', bind = {text = 'price'}, tone = 'accent'},
            ui.label{part = 'chosen', text = 'In the cart', color = 'successText', bind = {visible = '$selected'}},
        }},
    },
    onSelect = function(event)
        print(event.item .. (event.selected and ' was added to' or ' was removed from') .. ' the cart.')
    end,
})

local store = gui:collection('store')
store:setItems(catalog)

-- A filtered list compares with the list shown by id, so the products that stay keep their cells, selection and focus.
local function showOnly(prefix)
    local shown = {}
    for _, entry in ipairs(catalog) do
        if entry.type == 'section' or entry.id:sub(1, #prefix) == prefix then
            shown[#shown + 1] = entry
        end
    end
    store:setItems(shown)
end

showOnly('Tools')
```

Settings rows whose controls write back to their items:

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

local rows = {
    {id = 'audio', type = 'header', title = 'Audio'},
    {id = 'music', type = 'slider', label = 'Music', value = preferences.get('music', 0.7)},
    {id = 'video', type = 'header', title = 'Video'},
    {id = 'fullscreen', type = 'toggle', label = 'Fullscreen', on = preferences.get('fullscreen', false)},
}
local fields = {slider = 'value', toggle = 'on'}

local gui = ui.mount(ui.panel{
    ui.collection{id = 'settings', grow = 1, types = {
        header = {template = ui.sectionTitle{part = 'title', bind = {text = 'title'}}, sticky = true, interactive = false},
        slider = {template = ui.settingsRow{part = 'row', bind = {label = 'label'}, ui.slider{part = 'value', bind = {value = 'value'}, width = 440}}},
        toggle = {template = ui.settingsRow{part = 'row', bind = {label = 'label'}, ui.toggle{part = 'value', bind = {checked = 'on'}}}},
    },
    -- The item already holds the new value when the handler runs, because the bound value writes back.
    onChange = function(event)
        local row = rows[event.cell.index]
        preferences.set(row.id, row[fields[row.type]])
    end},
})
gui:collection('settings'):setItems(rows)
```

A hundred thousand entries loaded in pages:

```lua
local jobs = require('haylen.jobs')
local ui = require('haylen.ui')

local gui = ui.mount(ui.column{padding = 24, gap = 12,
    ui.label{id = 'where', text = 'Entry 1'},
    ui.collection{id = 'entries', grow = 1, placeholder = 'loading', types = {
        entry = {template = ui.row{gap = 16,
            ui.label{part = 'number', bind = {text = '$index'}, width = 160, color = 'textMuted'},
            ui.label{part = 'title', bind = {text = 'title'}, grow = 1},
        }, estimatedSize = 64},
        loading = {template = ui.row{height = 64, ui.busyIndicator{size = 32}}, interactive = false},
    }, onVisibleChange = function(event)
        event.gui:set('where', {text = 'Entries ' .. event.first .. ' to ' .. event.last})
    end},
})

local entries = gui:collection('entries')

-- Each page builds in a job that shares the frame budget, so a fast fling never stalls the frame.
entries:setPages{count = 100000, pageSize = 100, load = function(first, count)
    return jobs.spawn(function()
        local page = {}
        for index = first, first + count - 1 do
            page[#page + 1] = {id = 'entry-' .. index, type = 'entry', title = 'Entry ' .. index}
            jobs.checkpoint()
        end
        return page
    end).promise
end}

entries:scrollTo(50000, {align = 'center', animated = false})
```

### GUIs

A GUI is a mounted tree of nodes. This section lists the functions that build and mount trees, the format of a tree, the values that properties take and how handlers receive events. The [UI guide](../ui/ui.md#mount-a-gui) explains how a GUI lives with its scene.

#### ui.mount(tree, options)

Builds a GUI from the node table `tree`, shows it and returns its [`Gui`](#gui). Several GUIs can be mounted at once. The table `options` is optional.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `placement` | string | `'safe'` | The value `'safe'` lays out the root inside the safe area of the screen, away from notches and system bars. The value `'screen'` lays it out over the whole visible screen. A screen of the [navigation](#navigation) lays out in the area of its stack instead. |
| `layer` | integer | `0` | GUIs draw in ascending layer order. GUIs on the same layer draw in the order they were mounted, so a later GUI covers an earlier one with everything it holds, the content of its scrolls included. It also takes the pointer over its controls, its surfaces, such as cards and panels, and its scroll areas, so a press there never reaches the GUIs under it, while a press elsewhere still does. |
| `owner` | table or userdata | none | Closes the GUI when the owner is released, such as a scene when it unloads, or collected, like the other [owners of `haylen.events`](events.md#owners). |
| `sharedFocus` | boolean | `false` | Joins the navigation space of the other GUIs that share the focus, as [`gui.sharedFocus`](#guisharedfocus) describes. |
| `model` | [`UiModel`](#uimodel) | none | Binds the nodes of the GUI to the fields of the model, as [`ui.newModel`](#uinewmodelfields) describes. |
| `surface` | [`Surface`](#surface) | none | Mounts the GUI on a surface instead of the screen, where it lays out in the area of the surface, the safe area of the surface for the `'safe'` placement, and takes the input of the surface, as [`ui.newSurface`](#uinewsurfaceoptions) describes. A scene as `owner` then only closes the GUI with the scene. |

A mounted GUI takes no focus by itself, so a HUD never takes the keys of the game. Give `autofocus = true` to the control that a menu starts on. Without it, a gamepad or a TV remote finds no control to move from, and its presses go to the game. A screen of the [navigation](#navigation) needs no `autofocus`, since it gives its first control to a player who navigates.

A scene of the stack as `owner` also makes the GUI part of the scene. The GUI draws only while the scene shows, so a scene pushed over it hides it, and it keeps its state until its scene shows again. During a transition, it goes into the image of its scene, so it never flashes over the other scene. A scene that owns its GUIs needs no `exit` to unmount them, and no `covered` and `uncovered` to hide them. A GUI without a scene as owner stays on screen above the scenes until `gui:close()`, even when scenes change, which suits the HUD of an autoload. Without an `owner`, a GUI that a module mounts at its top level in development belongs to that module, so a reload of the module unmounts it.

The root fills the whole area when its `align` is `'stretch'`, which is the default of containers. With `'start'`, `'center'` or `'end'`, the root keeps its measured size and sits at the top left, the center or the bottom right of the area. Mounting publishes the `guiMounted` event of [`haylen.events`](events.md) with the table `{gui}`.

An unknown option raises `Unknown option "<key>".`. A placement other than `safe` or `screen` raises `The "placement" option must be "safe" or "screen". A screen of a navigation stack lays out in the area of its stack.`. An owner that is not a table or a userdata raises `An owner must be a table or a userdata, not <type>.`. A tree that breaks the [screen format](#screen-format), or has an invalid property, raises an error that names the problem, and nothing is mounted. Examples are `There is no UI component kind named "spaceship".` and `The property "width" of a "label" must be a non-negative number or "auto".`.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.row{
    align = 'start',
    padding = 16,
    gap = 12,
    ui.icon{image = 'ui/wood.png'},
    ui.label{id = 'wood', text = 0},
}, {placement = 'screen', layer = 1})
```

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

scene.push({
    enter = function(self)
        ui.mount(ui.label{text = 'Level 1'}, {owner = self})
    end,
})
```

#### ui.newSurface(options)

Returns a [`Surface`](#surface), a place besides the screen where GUIs draw, with its own size, pixel density, safe area, focus and input. A surface of a render target has the size in pixels that `width` and `height` give, from 1 to 4096 each, and the app shows its [`target`](#surfacetarget) anywhere, such as on a sprite or on a mesh of a 3D world, and hands it the pointer with [`surface:pointer`](#surfacepointerkind-x-y-options). A surface of an [`Output`](display.md#output) shows its GUIs on another display, takes the size, the scale and the work area of the output, and takes the pointer over the window of the output by itself. The GUIs that the `surface` option of `ui.mount` puts on a surface draw into its target in every frame, before any view draws, so a view that shows the target shows what they drew in the same frame. Every surface keeps a focus of its own, and the surface that [`surface.focused`](#surfacefocused) names takes the keys, the text and the navigation of the player in place of the screen.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | integer | none | The width of the target in pixels, for a surface of a render target. |
| `height` | integer | none | The height of the target in pixels, for a surface of a render target. |
| `pixelDensity` | number | `1` | The pixels of one UI unit, so a surface of 400 by 200 pixels at the density 2 lays its GUIs out in 200 by 100 units. |
| `safeInsets` | number or table | `0` | The insets of the safe area in UI units, one number for every side or a table with `left`, `top`, `right` and `bottom`, where the GUIs of the `'safe'` placement lay out. |
| `mipmaps` | boolean | `false` | Whether the target keeps [mipmaps](../graphics/rendering.md#render-targets), which follow each draw, so a mesh that shows it small or from the side samples it cleanly. |
| `name` | string | `''` | The name that the development tools show the surface by, as [`surface.name`](#surfacename) describes. |
| `clearColor` | color | transparent, or the clear color of the output | The color that the target clears to before the GUIs draw. |
| `decorative` | boolean | `false` | Whether screen readers leave the GUIs of the surface out, as [`surface.decorative`](#surfacedecorative) describes. |
| `output` | [`Output`](display.md#output) | none | The output that the surface shows, which takes no `width`, `height`, `pixelDensity`, `safeInsets` or `mipmaps`. |
| `owner` | table or userdata | the default owner | Closes the surface when the owner is released, like the other [owners of `haylen.events`](events.md#owners). |

A surface ends when its owner ends, when `surface:close()` closes it or when its output closes, and its GUIs then unmount in the next update. Screen readers find the GUIs of a surface of a render target where [`surface.screenCorners`](#surfacescreencorners) or [`surface:setScreenMap`](#surfacesetscreenmapmap-options) says the target shows on the screen. A flat or curved panel of a 3D world makes a surface of its own and keeps its size, its pointer and its place on the screen, as the [guide of GUIs in the world](../3d/world-guis.md) explains. A surface of an output shows the native views of its GUIs in the window of the output, a surface of a render target shows a native view only as the picture of the `texture` or the `stream` mode, as [views on surfaces](../ui/native-views.md#views-on-surfaces) describes, and a field that edits on a surface takes the keys of the surface that holds them, with the handles and the edit menu of the UI. An output shows one surface at a time.

```lua
local ui = require('haylen.ui')

local panel = ui.newSurface({width = 512, height = 256, pixelDensity = 2, clearColor = '#FF1B2430'})
ui.mount(ui.column{
    padding = 12,
    ui.label{text = 'Gate'},
    ui.button{id = 'open', text = 'Open', onClick = function() print('The gate opens.') end},
}, {surface = panel})
```

#### ui.newModel(fields)

Returns a [`UiModel`](#uimodel) that holds the fields of the table `fields`, such as the settings of a form, for the GUIs that bind it. A node names the fields it shows in its common property `bind`, which maps a property of the node to a field, such as `bind = {checked = 'music'}`, and a GUI takes the model through the `model` option of `ui.mount` or its property [`gui.model`](#guimodel). The binding works both ways. Before the GUI draws, every bound node takes the value of each field it names, all of them when the GUI takes the model and then each field that changed, so a script changes the screen by writing the fields of the model, `model.fields`, alone. A value that the person changes, such as the `checked` of a checkbox, the `value` of a slider or of a text field, goes into its field as the node reports its event, so the model always holds what the screen shows. Every node that binds the same field follows it, and the handlers of the node still hear the event. A field holds a boolean, a number, a string or a table of them, like JSON, so a model saves and loads as it is.

A table that is not a table of fields, such as a list, raises `A model of the UI takes a table of fields, such as "{volume = 0.7, name = 'Ada'}".`. A value that a bound node refuses, such as a text for the `value` of a slider, stops the app with `The field "<field>" of the model holds a value that the node that binds it refuses.` and the reason of the node. A `bind` that is not a table of properties of the node and names of fields raises `The property "bind" of a "<kind>" must map properties of the node to fields of the model of its GUI, such as "{value = 'volume'}".`.

```lua
local preferences = require('haylen.preferences')
local ui = require('haylen.ui')

local settings = ui.newModel({music = true, volume = 0.7, name = 'Ada'})
local form = ui.mount(ui.column{gap = 16,
    ui.checkbox{text = 'Music', bind = {checked = 'music'}},
    ui.slider{min = 0, max = 1, bind = {value = 'volume'}},
    ui.textField{placeholder = 'Name', bind = {value = 'name'}},
    ui.label{bind = {text = 'name'}},
    ui.button{text = 'Reset', onClick = function()
        settings.fields.volume = 0.7
        settings.fields.name = 'Ada'
    end},
}, {model = settings})

settings:on('change', function(change)
    preferences.set('settings.' .. change.field, change.value)
end, {owner = form})
```

#### ui.node(kind, properties)

Returns a node table of the kind `kind`. It sets `kind` on the `properties` table and returns that same table, or a new table when `properties` is left out. It is the long form of `ui.<kind>{...}`, for when the kind comes from a variable. An unknown kind raises `There is no UI component kind named "<kind>".`.

```lua
local ui = require('haylen.ui')

local kind = 'button'
local tree = ui.node('column', {
    id = 'list',
    children = {ui.node(kind, {text = 'First'}), ui.node(kind, {text = 'Second'})},
})
local gui = ui.mount(tree)
```

#### ui.&lt;kind&gt;(properties)

Every component kind is also a function of the module, so `ui.button{text = 'Play'}` is the same as `ui.node('button', {text = 'Play'})`. Reading any other missing name from the module raises `The module "haylen.ui" has no member "<name>".`.

```lua
local ui = require('haylen.ui')

local card = ui.card{
    ui.sectionTitle{text = 'Inventory'},
    ui.label{text = 'Empty'},
}
ui.mount(card)
```

#### ui.kinds()

Returns a sorted list of the names of every component kind: the 82 kinds of this page, the kinds that C++ plugins register and the kinds that [`ui.addComponent`](#uiaddcomponentkind-definition-options) adds. A kind of the engine whose name a kind of the app or a plugin answers stands under its full name, such as `haylen.label`.

```lua
local ui = require('haylen.ui')

for _, kind in ipairs(ui.kinds()) do
    print(kind)
end
```

#### ui.addComponent(kind, definition, options)

Adds a component kind of the app, whose nodes take the properties that it declares, hold the tree that its function `build` returns for them and draw what its function `paint` records under that tree, and returns a [`Connection`](signal.md#connection) that removes it. A kind joins the module like the kinds of the engine, so `ui.profileCard{title = 'Ada'}` builds its node, and a GUI builds the tree of a node again whenever a property of the node changes, through [`gui:set`](#guisetid-properties) or the [handle of the node](#guinodeid). The node takes the size of its tree, or the size that its `width` and `height` give it when the kind has no `build`, and its properties reach tweens and the inspector like the properties of any other kind. The kind lasts until the connection disconnects or its owner ends, after which trees no longer build it while the nodes it made keep the tree that they made last. A name whose kind left takes a kind again, with the same properties as before. A module that [reloads](hot-reload.md#how-a-module-reloads) adds its kind again while the nodes stay on the screen: they keep the values of their properties and build and paint with the new functions and styles.

The name of a kind is letters and digits that start with a lowercase letter, such as `'profileCard'`. A kind that takes the name of a kind of the engine answers that name in the trees, the calls and the themes of the app until its connection ends, so a kind that a later version of the engine adds breaks no app. The full name, such as `haylen.label`, always means the kind of the engine, and the GUIs that the engine builds itself, such as an alert, keep to it:

```lua
local ui = require('haylen.ui')

-- The label of the app writes its text in the text of the engine, which the full name reaches.
ui.addComponent('label', {
    properties = {text = ''},
    build = function(label)
        return ui.node('haylen.label', {text = '> ' .. label.text})
    end,
})

ui.mount(ui.label{text = 'Ready'})
```

The definition takes these keys:

| Key | Type | Meaning |
| --- | --- | --- |
| `properties` | table | Optional. Maps the name of each property to its default value, a boolean, a number, a string, a vector, a quaternion or a color, or to a table that describes the property, as the [properties of a component type](nodes.md#properties-of-a-type) do, with at most 64 properties. |
| `build` | function | Optional when the kind has `paint`. Called as `build(properties)` with the table of the values of the properties of a node, and returns the node table of its tree, one node with its children. The tree takes no handlers, so the app hears the events of its nodes with [`ui.on`](#uionname-listener-options). |
| `paint` | function | Optional when the kind has `build`. Called as `paint(properties, bounds, list, style)` with the table of the values of the properties of a node, its content as `{x = 0, y = 0, width, height}`, an empty list, which it fills with the [drawings of a kind](#drawings-of-a-kind), and the values of the style properties of the kind as the node resolves them in its states: each value of the node by its name, and a table of the values of each part under the name of the part. The node draws the list under its tree, in the place, the order and the clips of the node. |
| `parts` | list of strings | Optional. The parts that the [styles](#styles) of the kind name. |
| `states` | list of strings | Optional. The states that the styles of the kind name. |
| `events` | list of strings | Optional. The names of the events that the nodes of the kind report with [`node:emit`](#nodeemitevent-fields), such as `'change'`, which the app hears with the handler `onChange` or with `ui.on`. A name is letters and digits that start with a lowercase letter, and an event of every node, such as `press`, is no event of a kind. |
| `playerProperties` | list of strings | Optional. The properties that the person changes by using a node, such as the `value` of a knob, which the fields that the node [binds](#uimodel) and the item of its [cell](#uicell) take as the node reports an event. |
| `styleProperties` | table | Optional. Maps the name of each [style property](../ui/styles.md#style-properties) of the kind to its initial value, a color or a number, such as `{needle = 'accent', needleWidth = 3}`. Its styles set them under `properties`. A name is letters and digits that start with a lowercase letter, and no part takes it. |
| `style` | table | Optional. The [style](#styles) of every node of the kind, such as its padding, its background and the looks of its parts and states. |
| `variants` | table | Optional. Maps the name of each variant to its style, which applies over `style` for a node whose `variant` names it, such as `variant = 'primary'`. |

The table `options` is optional and takes `owner`, the owner that the kind ends with, the [default owner](events.md#owners) without it. The function `build` runs on the frame thread while the GUI builds a node and before a GUI draws a node whose properties changed, so it returns its tree and keeps away from slow work, and it can neither replace nodes nor unmount a GUI.

The style of a kind and the styles of its variants are the look of the kind, as the defaults of a kind of the engine are. A node resolves them first, under the component style of the kind and of its variant in the theme, its classes and its own `style`, so a theme restyles a kind of the app through `components` like any other kind. The style of the node itself gives the box under the drawings and the tree of the node, its padding and its text, and a style names only the parts of `parts` and of every node, such as `focusRing`, which the drawings of `paint` draw. The drawings play again whenever the box of the node or of a part changes, without calling `paint`.

The function `paint` runs on the frame thread only in a frame whose paint of the node changed: a property of the node, its size, the theme, the scale of the UI or the value of a style property of the kind. A frame that draws what the frame before drew calls no Lua, and the drawings cross into C++ once for each paint, as one list, so a chart, a meter or a waveform of hundreds of points costs one call. A kind whose owner ended keeps the drawings that each node recorded last.

##### Drawings of a kind

Each entry of the list of `paint` is a table whose key `draw` names its drawing. Positions are in UI units from the top-left corner of the content of the node, and colors take the forms of the [value types](#value-types).

| `draw` | Keys | Meaning |
| --- | --- | --- |
| `'shape'` | `bounds` and the options of [`graphics2d.drawShape`](graphics2d.md#graphics2ddrawshaperect-options) | A rectangle, an ellipse, a ring or an arc with rounded corners, a border and a soft edge. |
| `'text'` | `bounds`, `text`, `font`, `color`, `part`, `align` | A paragraph that wraps inside `bounds` in a font of the theme, `'body'` by default, aligned `'start'`, `'center'` or `'end'`, without a `color` in the text color of the part that `part` names, or else in the text color of the theme. |
| `'image'` | `bounds`, `image`, `tint`, `radius` | A picture of the package or a name of [`ui.addImage`](#uiaddimagename-source-options), fitted into `bounds` with rounded corners. |
| `'line'` | `points`, `width`, `color`, `closed` | A line through the points, one list of numbers with x then y for each point, 1 unit wide by default and closed when `closed` is `true`. |
| `'polygon'` | `points`, `color` | A filled polygon through the points, one list of numbers with x then y for each point. |
| `'box'` | `bounds`, `part` | The box of a part of the kind in its style, its variant and its theme: its background, border, corners and shadows. |
| `'clip'` | `bounds`, `radius` | Clips the drawings after it to `bounds` with rounded corners until the `'unclip'` that ends it. |
| `'unclip'` | none | Ends the last clip that is open. |

These errors can happen:

- A name that is not letters and digits starting with a lowercase letter raises `A component kind of Lua needs a name of letters and digits that starts with a lowercase letter, such as "profileCard".`.
- A name that another kind of the app or of a plugin holds raises `The component kind "<kind>" is already registered.`.
- A definition without `build` and `paint`, or with another value than a function in either, raises `The component kind "<kind>" needs the function "build", which returns the node table of the tree of a node from its properties, the function "paint", which records the drawings of a node into a list, or both.`.
- A default value of another type raises `The property "<name>" of the component kind "<kind>" takes a boolean, a number, a string, a vector, a quaternion or a color as its default value.`, and a property that every node takes, such as `width`, raises `The property "<name>" of the component kind "<kind>" is a property of every node. Give it another name.`.
- A kind added again with other properties, or with another `range`, `options`, `unit`, `group`, `hint` or `asset` of one, raises `The component kind "<kind>" holds other properties than the type of the name that the app added before. Restart the app to change the properties of a component kind.`.
- An event in `events` that is not letters and digits starting with a lowercase letter raises `The event "<event>" of the component kind "<kind>" needs a name of letters and digits that starts with a lowercase letter, such as "change".`, one given twice raises `The component kind "<kind>" names the event "<event>" twice.`, and one that every node reports raises `The event "<event>" of the component kind "<kind>" is an event of every node. Give it another name.`.
- A name in `playerProperties` that the kind has no property of raises `The component kind "<kind>" has no property "<name>" that the person changes.`, and a read-only property raises `The property "<name>" of the component kind "<kind>" is read-only, so nothing takes a value of the person into it.`.
- A kind that a hot reload adds again with other `parts`, `states` or `styleProperties` restarts the app with the reason `The component kind "<kind>" holds other parts, states or style properties than the nodes that show were made with. Restart the app to change them.`.
- A `variants` that is no table raises `The "variants" of the component kind "<kind>" must map the name of each variant to its style, such as "{primary = {background = 'accent'}}".`, and a style that names a part the kind does not have raises `The property "style.<part>" of a "<kind>" names no part of a "<kind>", whose parts are <parts>.`, with `variants.<variant>.<part>` for the style of a variant.
- A `styleProperties` that is no table raises `The style properties of the component kind "<kind>" must map the name of each to its initial value, a color or a number, such as {needle = 'accent', needleWidth = 2}.`, an initial value of another type raises `The style property "<name>" of the component kind "<kind>" takes a color or a finite number as its initial value.`, a name that is not letters and digits starting with a lowercase letter raises `The style property "<name>" of the component kind "<kind>" needs a name of letters and digits that starts with a lowercase letter, such as "needleColor".`, and the name of a part raises `The style property "<name>" of the component kind "<kind>" has the name of a part of the kind. Give it another name.`.
- A style that sets a style property that the kind does not declare raises `The property "style.properties.<name>" of a "<kind>" names no style property of a "<kind>", whose style properties are <names>.`, or `which declares none.` for a kind without them, and a value of the other type raises `The property "style.properties.<name>" of a "<kind>" takes a color, as the style property "<name>" of a "<kind>" does.`, or `takes a number`. A transition that names a style property that the kind does not declare raises `The property "style.transitions.<name>" of a "<kind>" names no style property of a "<kind>", ...` in the same way, and a kind whose style property takes the name of a value that every style moves raises `The style property "<name>" of the component kind "<kind>" has the name of a value that every style moves, which its transitions name. Give it another name.`
- A node of the kind with `children` raises `The component kind "<kind>" makes the children of its nodes from their properties, so its node takes no "children".`, as `gui:replaceChildren` on it does.
- A `build` that returns no table raises `The function "build" of the component kind "<kind>" returns the node table of the tree of a node, not a <type>.`, and a tree with a handler raises `The tree that the component kind "<kind>" builds takes no handlers, since its nodes are built again whenever a property changes. Listen to the events of its nodes with "ui.on".`.
- An entry of the list of `paint` that is no table raises `The function "paint" of the component kind "<kind>" fills its list with drawing tables, not a <type>.`, an unknown `draw` or key raises `Unknown option "<key>".` or the error of an unknown name, a `'box'` without its part raises `A "box" drawing of the component kind "<kind>" needs its "part", the part of the style of the kind whose box it draws.`, a part that `parts` lacks raises `A drawing of the component kind "<kind>" names the part "<part>", which the "parts" of the kind do not hold.`, a drawing without the `bounds` it needs raises `A "<draw>" drawing of the component kind "<kind>" needs its "bounds", a rectangle from the top-left corner of the node.`, points that are not pairs of numbers raise `The "points" of a drawing of the component kind "<kind>" are one list of numbers, x then y for each point.`, and an `'unclip'` without a `'clip'` raises `A paint list ends a clip with "unclip" only after a "clip" that it ends.`.

```lua
local ui = require('haylen.ui')

local profileCard = ui.addComponent('profileCard', {
    properties = {name = '', level = 1, online = false},
    build = function(card)
        return ui.card{
            ui.label{text = card.name, font = 'title'},
            ui.label{text = 'Level ' .. math.floor(card.level)},
            ui.statusIndicator{text = card.online and 'Online' or 'Away'},
        }
    end,
})

local gui = ui.mount(ui.column{gap = 12, ui.profileCard{id = 'ada', name = 'Ada', level = 12, online = true}})
gui:node('ada').level = 13
```

A kind gives its nodes a look with `style`, and its variants change that look. Its function `paint` draws its parts with `'box'` drawings and its texts in the text colors of its parts:

```lua
local ui = require('haylen.ui')

ui.addComponent('statTile', {
    properties = {title = '', value = '', share = 0},
    parts = {'bar', 'value'},
    style = {padding = 12, radius = 8, background = 'panel', bar = {background = 'accent', radius = 3}, value = {color = 'text'}},
    variants = {
        good = {bar = {background = 'success'}, value = {color = 'successText'}},
        bad = {bar = {background = 'danger'}, value = {color = 'dangerText'}},
    },
    paint = function(tile, bounds, list)
        list[#list + 1] = {draw = 'text', bounds = {x = 0, y = 0, width = bounds.width, height = 20}, text = tile.title, font = 'caption'}
        list[#list + 1] = {draw = 'text', bounds = {x = 0, y = 22, width = bounds.width, height = 30}, text = tile.value, font = 'title', part = 'value'}
        list[#list + 1] = {draw = 'box', part = 'bar', bounds = {x = 0, y = bounds.height - 6, width = bounds.width * tile.share, height = 6}}
    end,
})

ui.mount(ui.row{gap = 12,
    ui.statTile{title = 'Visitors', value = '1 204', share = 0.6, width = 180, height = 90},
    ui.statTile{title = 'Sales', value = '+12%', share = 0.8, variant = 'good', width = 180, height = 90},
    ui.statTile{title = 'Returns', value = '+4%', share = 0.3, variant = 'bad', width = 180, height = 90},
})
```

A kind names the events that it tells the app in `events`, and the handle of a node reports them with [`node:emit`](#nodeemitevent-fields). The app listens to them like the events of the engine:

```lua
local ui = require('haylen.ui')

ui.addComponent('rating', {
    properties = {stars = 0},
    events = {'rate'},
    playerProperties = {'stars'},
    paint = function(rating, bounds, list)
        list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = bounds.width * rating.stars / 5, height = bounds.height}, color = 'accent'}
    end,
})

local gui = ui.mount(ui.rating{id = 'score', width = 200, height = 24, onRate = function(event)
    print('The person gave ' .. event.value .. ' stars.')
end})

local score = gui:node('score')
score.stars = 4
score:emit('rate', {value = 4})
```

A kind that draws itself gives `paint` instead of `build`:

```lua
local ui = require('haylen.ui')

ui.addComponent('levelMeter', {
    properties = {level = 0},
    paint = function(meter, bounds, list)
        list[#list + 1] = {draw = 'shape', bounds = bounds, radius = 6, color = '#1E2A33'}
        list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = bounds.width * meter.level, height = bounds.height}, radius = 6, color = '#3FB37F'}
        list[#list + 1] = {draw = 'text', bounds = bounds, text = math.floor(meter.level * 100) .. '%', align = 'center'}
    end,
})

local gui = ui.mount(ui.column{ui.levelMeter{id = 'water', level = 0.4, width = 240, height = 28}})
gui:node('water').level = 0.7
```

#### ui.on(name, listener, options)

With `name` set to `'event'`, calls `listener(event)` for every event of every mounted GUI, with the same table that [handlers](#events-and-handlers) receive. It returns a `haylen.Connection`, whose `disconnect()` method stops the listener and whose `connected` property is `true` until then. Listeners run before the handlers of the node. Use it for screens loaded from JSON, for a sound on every click, or for analytics. The field `event.gui` is `nil` for GUIs that C++ code mounted.

The table `options` is optional and takes `owner`, a table or userdata. The listener ends when the owner is released, such as a scene when it unloads, or collected, like the other [owners of `haylen.events`](events.md#owners). Without an `owner`, the listener takes the default owner. Any other `name` raises `The module "haylen.ui" has no event "<name>". Its only event is "event".`. An unknown key raises `Unknown option "<key>".`. An owner that is not a table or a userdata raises `An owner must be a table or a userdata, not <type>.`. An error inside a listener stops the app and shows the error screen with the message and its stack trace.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local ui = require('haylen.ui')

local click = assets.load('sfx/click.wav')
local sounds = ui.on('event', function(event)
    if event.name == 'click' then
        audio.play(click, {bus = 'ui'})
    end
end)
```

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local shop = {}

function shop:enter()
    ui.on('event', function(event)
        if event.name == 'click' then
            print('Clicked ' .. event.id .. '.')
        end
    end, {owner = self})
end

scene.push(shop)
```

#### Screen format

A node is a table with these keys, and the same shape works as JSON.

| Key | Type | Meaning |
| --- | --- | --- |
| `kind` | string | The component kind, one of the kinds of this page. It is required. |
| `id` | string | The optional name of the node, unique within the GUI and not empty. The methods `set`, `replaceChildren`, `get`, `bounds` and `command` find nodes by it. Ids that start with `#` are reserved for the engine. |
| `children` | list of nodes | The child nodes, for kinds that hold children. |
| any other key | depends on the kind | A property of the kind: a [common property](#common-properties) or a property of its own. |
| `onX` | function | In Lua only, a [handler](#events-and-handlers) for the event `x`. |

In Lua, the children can also go in the array part of the node, so trees read like `ui.column{ui.label{...}, ui.button{...}}`. A node takes its children from `children` or from its array part, never from both. A child that is `nil` or `false` is left out wherever it stands, so a condition decides whether a node shows:

```lua
ui.column{
    signedIn and ui.label{text = 'Welcome back'},
    ui.button{id = 'play', text = 'Play'},
}
```

A GUI has at most 64 levels, the root included, and 20000 nodes. The count covers the whole GUI when `replaceChildren` adds children. A node table that holds itself, such as `c[1] = c`, raises the same error instead of nesting without end. Every property is checked when the tree is built, so a misspelled key or a wrong value raises an error instead of being ignored.

These errors come from invalid trees:

- `A UI node needs a kind.` and `There is no UI component kind named "<kind>".`
- `The id of a "<kind>" must be a non-empty string.`, which reads `of an "<kind>"` for a kind that starts with a vowel, and `The UI id "<id>" is used more than once.`
- `UI ids starting with "#" are reserved for nodes the engine names.`
- `The children of a "<kind>" must be a list.` and `The component kind "<kind>" takes at most <count> children.`
- `A UI node takes children either in its "children" list or in its array part, not both.`
- `UI node keys must be strings.` and `A UI node with handlers needs a string id.`
- `A GUI is limited to 64 levels and 20000 nodes.`
- `The property "<key>" of a "<kind>" does not exist.` for an unknown property, and the value errors that [value types](#value-types) lists.

Screens can live in JSON files in the package assets. Handlers cannot be written in JSON, so the app attaches them with `set` after mounting.

```json
{
    "kind": "column",
    "align": "center",
    "gap": 24,
    "children": [
        {"kind": "label", "text": {"key": "menu.title"}, "font": "title"},
        {"kind": "button", "id": "play", "text": {"key": "menu.play"}, "variant": "primary"},
        {"kind": "button", "id": "quit", "text": {"key": "menu.quit"}}
    ]
}
```

```lua
local assets = require('haylen.assets')
local ui = require('haylen.ui')

local menu = ui.mount(assets.json('ui/main-menu.json'))
menu:set('play', {onClick = function() print('Play.') end})
menu:set('quit', {onClick = function() print('Quit.') end})
```

Lua has no separate empty list, so an empty table converts to an empty JSON object. List properties accept an empty object as an empty list: `items`, `rows`, `columns`, `buttons`, `expanded`, the `children` of tree items and the `cells` of table rows. So `{}` works in Lua, and a JSON file with an empty list keeps working after it passes through Lua. Both `children = {}` and `replaceChildren(id, {})` work too.

#### Value types

The tables of properties name these types.

| Type | Accepted values |
| --- | --- |
| text | A string, a number, or a translation such as `{key = 'menu.play', arguments = {n = 2}}`. [`haylen.localization`](localization.md) translates it every time the text draws, so a language change shows at once. Whole numbers show without decimals. The few texts that the interface writes by itself, such as the commands of the edit menu, have [keys of their own](../core/localization.md#texts-of-the-interface). |
| color | A string `'#RRGGBB'` or `'#AARRGGBB'`, such as `'#FF2E7D32'`. |
| theme color | The name of a [theme color role](#theme-colors), such as `'accent'` or `'textMuted'`. |
| length | A non-negative number, or `'auto'` to let the content decide. |
| insets | One number for every side, `{vertical, horizontal}`, `{top, right, bottom, left}`, or a table of the [sides](#sides) it sets, such as `{top = 8, start = 16}`. Every value is non-negative. |
| sides | The forms of insets, where a side may be negative and a side that is not set stays free. |
| image | A path relative to the package `content/` folder, the path of a file of a plugin, such as `@ocean-kit/icons/buoy.png`, or the name of an image made at run time, which [`ui.addImage`](#uiaddimagename-source-options) gives. An empty path names no picture, so nothing shows in its place. |
| tone | `'neutral'`, `'accent'`, `'success'`, `'warning'`, `'danger'` or `'information'`. |
| variant | `'default'`, `'primary'`, `'destructive'`, `'toolbar'`, `'icon'` or `'link'`, as [button](#uibuttonproperties) describes. |
| items | A list of [items](#items). |

An image path names an image file, such as a `.png` or a `.jpg`, or a vector image, an SVG document that ends in `.svg` or a file of a [format of a plugin](../2d/graphics.md#vector-formats-of-plugins). Images load in the background, and a component draws nothing in their place until they arrive. An image file measures its size in pixels. An SVG document measures the size that its view box, or its width and height, give it. The UI rasterizes an SVG document for the pixels it covers on the screen, so it stays sharp at every size, scale and density. The color `currentColor` paints white in an SVG document. So `ui.icon` tints the parts that use it with its `color`, and toolbar and icon buttons and the pictures of [items](#items) tint them like their text. The `iconColor` of a button or an item tints them with a theme color. An image that fails to load leaves its place empty, and the log names it once with the reason. While a GUI shows it, the UI tries again after 2 seconds and then after twice the time of the try before, up to 64 seconds, and at once when the device is back on the network, so a picture that comes from an address shows once the network answers.

A value of the wrong type raises an error that names the key and the kind, such as `The property "<key>" of a "<kind>" must be "true" or "false".`. A kind that starts with a vowel reads as `of an "<kind>"`. The endings are these:

- `must be "true" or "false".`, `must be a string.`, `must be a number.` and `must be a whole number.`
- `must be at least <minimum>.` and `must be from <minimum> to <maximum>.`
- `must be a color such as "#FF2E7D32".` and `must name a theme color such as "accent" or "textMuted".`
- `must be <names>.` for a name outside its list, such as `must be "start", "center", "end", "stretch" or "baseline".`
- `must be a non-negative number or "auto".` and `must be one, two or four non-negative numbers, or an object of sides such as "top" and "start".`
- `must be text, a number or a translation such as "{key = 'menu.play'}".`

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    padding = {top = 24, start = 32},
    ui.label{text = {key = 'menu.coins', arguments = {n = 3}}, color = 'textMuted'},
    ui.panel{width = 'auto', height = 120, style = {background = '#FF2E7D32'}},
    ui.icon{image = 'ui/wood.png'},
})
```

#### Items

Kinds that offer choices take an `items` list: `tabs`, `accordion`, `menuButton`, `radioGroup`, `combo`, `segmentedControl`, `stepper`, `list`, `tree` and `contextMenu`. Every item is a table with a unique `id`. The section of each kind says which keys it uses.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | string | required | The name of the item, not empty. It is unique within the list, and within the whole tree for `tree`. Selection properties such as `selected` refer to it. |
| `text` | text | none | The text of the item. |
| `caption` | text | none | A second line under the text, which `list` and `tree` show. |
| `image` | image | none | A picture before the text, which `list`, `tree` and the menus of `menuButton`, `combo` and `contextMenu` show. |
| `iconColor` | theme color or `false` | the color of the text | The tint of the picture. Without it, the picture takes the color of the text of its item in every theme and state, so an SVG icon drawn with `currentColor` follows the theme. The value `false` keeps the colors of the picture, such as a painted icon or an image made at run time. |
| `enabled` | boolean | `true` | A disabled item cannot be picked. |
| `children` | list of items | none | Nested items, which only `tree` takes. |

Item errors name the property and the kind:

- A repeated id raises `The property "items" of a "<kind>" uses the item id "<id>" more than once.`.
- An item without an id raises `The property "items" of a "<kind>" needs a non-empty id for every item.`.
- An item that is not a table raises `The property "items" of a "<kind>" must hold objects with an id.`.
- Nested items outside a tree raise `The property "items" of a "<kind>" cannot nest items, which only a tree does.`.
- Tree children that are not a list raise `The property "items.children" of a "tree" must be a list of items.`.
- An `iconColor` that is neither a theme color nor `false` raises `The property "items.iconColor" of a "<kind>" must name a theme color such as "accent" or "textMuted", or be "false".`.

```lua
local ui = require('haylen.ui')

ui.mount(ui.list{
    items = {
        {id = 'wood', text = 'Wood', caption = 'Used for walls', image = 'ui/wood.png', iconColor = false},
        {id = 'stone', text = 'Stone', image = 'icons/stone.svg'},
        {id = 'gold', text = 'Gold', image = 'icons/coin.svg', iconColor = 'warning', enabled = false},
    },
})
```

#### ui.addImage(name, source, options)

Gives an image made at run time a name, which every image value of the UI takes, and returns the [`Connection`](signal.md#connection) that takes the name away. An image, an icon, an avatar, an image button, the icon of a button or the picture of a list item then shows it like a file of the package. The `source` is one of these:

- A `Texture`.
- A `RenderTarget`, whose texture shows what the target renders every frame, such as a minimap or a portrait of the player. Its transparent parts, soft edges and glows blend with the GUI behind them as the canvases drew them, so a view of 3D with a transparent clear color shows like a picture without a background.
- A `VectorImage`, which rasterizes for the pixels it covers, like an SVG file.
- An `Image`, which becomes a texture with the image filter of the theme.

The option `owner`, a table or a userdata, ends the image with its owner, such as a scene that draws a minimap, or with the [default owner](../core/lifecycle.md#subscription-scopes) when the options name none. An owner holds one image of a name, so another call with the same name and owner, or with no owner at all, puts its image in the place of the one before it. The image that another owner added last answers the name, and the one before it answers again once that one ends.

Names start with `@` and hold no `/`, so they never clash with a file of the content of a plugin, such as `@ocean-kit/icons/buoy.png`. Another name raises `A UI image made at run time has a name that starts with "@" and holds no "/", such as "@minimap", not "<name>".`. A component that shows a name that no image has stops the app with `The UI image "@name" could not be loaded. No image of that name was added with "ui.addImage".`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local minimap = graphics.newRenderTarget(240, 160)
local camera = graphics2d.newCamera()

scene.push({
    enter = function(self)
        ui.addImage('@minimap', minimap, {owner = self})
        ui.mount(ui.image{image = '@minimap', width = 240, height = 160, radius = 12}, {owner = self})
    end,
    render = function(self)
        graphics2d.beginTarget(minimap, camera, {clear = '#FF1B5E20'})
        graphics2d.drawCircle(0, 0, 8, '#FFFFEB3B')
    end,
})
```

#### Events and handlers

Components report what the player does as events. A key of a node table is a handler when it starts with `on` followed by an upper-case letter and holds a function. It answers the event named by the rest of the key, with a lower-case first letter: `onClick` answers `click` and `onChange` answers `change`. A handler key that holds anything other than a function is read as a property, and raises `The property "<key>" of a "<kind>" does not exist.`. A function under any other key raises `The property "<key>" of a "<kind>" takes no function. A handler of an event starts with "on" and an upper-case letter, such as "onClick".`, and an object, such as a `Color` in place of its text, raises `The property "<key>" of a "<kind>" takes a boolean, a number, a string or a table of them, not a <type>.`. A handler for an event that the kind never reports raises `The handler "<key>" of a "<kind>" answers no event of the kind.`, with the closest handler that exists when one is close, such as `Did you mean "onClick"?`. A kind reports the events of its section and [the events of every kind](#the-events-of-every-kind), a `collection` also those of the nodes in the templates of its `types`, and a kind of the app those of every kind alone. The method `gui:removeHandler` raises the same for such an event.

A node with handlers and no `id` gets an id from the engine, such as `#1`, which handlers see as `event.id`. The method `gui:set` adds or replaces handlers, `gui:removeHandler` removes one, and the handlers of a node leave with it. A handler receives one table with the values of the event plus these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | string | The id of the node that reported the event. |
| `name` | string | The name of the event, such as `'click'`. |
| `gui` | Gui | The GUI that holds the node, so a handler can change it through `event.gui:set`. |

Event values never use the names `id`, `name` and `gui`. So the item of a `select` arrives as `event.item`, and the button of an `answer` as `event.button`, next to the node id in `event.id`. The section of each kind lists the events it reports. Every node also reports `focus` and `blur` as the focus comes and goes. A node with `focusScope` and the root of a GUI hear `cancel`.

The GUIs collect events while they draw. The handlers receive them once per frame, in the engine update of the next frame, before the scenes update. An error inside a handler stops the app and shows the error screen with the message and its stack trace.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.checkbox{id = 'music', text = 'Music', checked = true, onChange = function(event)
        print(event.id .. ' ' .. event.name .. ' ' .. tostring(event.checked))
    end},
    ui.slider{id = 'volume', value = 0.8, onChange = function(event)
        event.gui:set('music', {text = 'Music ' .. math.floor(event.value * 100 + 0.5) .. '%'})
    end},
})
```

#### The events of every kind

Every node reports these events. The events `focus`, `blur` and `accessibilityAction` always report, and the others report only while the node has a handler for them, since watching them costs a check every frame. They reach the listeners of [`ui.on`](#uionname-listener-options) for those nodes too. A GUI mounted from C++ turns them on with `Gui::listen`.

| Event | Values | When |
| --- | --- | --- |
| `focus`, `blur` | none | The node took the focus or lost it. |
| `accessibilityAction` | `element`, `action` (strings) | A screen reader asked the action `action`, such as `'activate'`, of the element `element` that [`gui:describeElements`](#guidescribeelementsid-elements) describes for the node. |
| `mount` | none | The node joined a mounted GUI, because its GUI mounted or `replaceChildren` added it. It reports in the update after the GUI next draws. |
| `unmount` | none | The node left its GUI, because the GUI unmounted or `replaceChildren` removed the node. It runs at once, before `unmount` or `replaceChildren` returns, since the handlers of a node end with it. A node reports it only after it reported `mount`. An error in the handler shows the error screen without stopping the change. |
| `show` | none | The node draws again after a frame in which it did not. That happens when it first draws, when it or a node around it becomes visible, when its tab or page shows, or when its GUI or scene shows again. |
| `hide` | none | The node stopped drawing, the opposite of `show`. A node that stops drawing while hovered or pressed first reports `hover` with `hovered = false`, and `release` with `inside = false` and `cancelled = true`. |
| `enterView` | none | A part of the node came into the view of the areas around it, such as a picture that a `scroll` brings up. It also reports when the node first draws inside the view. |
| `leaveView` | none | The last part of the node left that view, or the node stopped drawing. The events `show` and `hide` tell another thing: a node that scrolls out of the view still draws. A cell of a collection has no events of its own, and [`visibleChange`](#uicollectionproperties) tells which items show. |
| `hover` | `hovered` (boolean), `device` (`'mouse'`, `'touch'` or `'pen'`) | The pointer moved over the node or away from it. A pen that hovers above the screen hovers the node with `device = 'pen'`. |
| `move` | `x`, `y` (numbers), `hovering` (boolean), `device`, `pressure`, `tiltX`, `tiltY`, `rotation` | The pointer moved over the node while it pressed no button of the node, such as the mouse or a pen that hovers above the screen, which sets `hovering`. A press of the node reports `drag` instead. |
| `press` | `x`, `y` (numbers), `button` (`'left'`, `'right'`, `'middle'`, `'back'` or `'forward'`), `clicks` (integer), `item` (string), `device`, `pressure`, `tiltX`, `tiltY`, `rotation` | A mouse button, a finger or a pen pressed the node. The value `clicks` counts the quick presses in one place, `2` for the second press of a double click, and `item` is the entry of the node under the point, or `''`. |
| `longPress` | `x`, `y` (numbers), `button`, `item` (string), `device`, `pressure`, `tiltX`, `tiltY`, `rotation` | A press rested on the node for the theme `longPressDuration`, or the keyboard, a gamepad, a remote or a screen reader gave it a long press, as [long presses and double clicks](#long-presses-and-double-clicks) describe. |
| `drag` | `x`, `y`, `deltaX`, `deltaY` (numbers), `button`, `device`, `pressure`, `tiltX`, `tiltY`, `rotation` | The pointer moved while the press that started on the node holds, wherever the pointer is. |
| `release` | `x`, `y` (numbers), `button`, `inside`, `cancelled` (booleans), `device`, `pressure`, `tiltX`, `tiltY`, `rotation` | The press that started on the node let go. The value `inside` tells whether the pointer was still over the node. The value `cancelled` is `true` when the press ended as something else: an area around the node scrolled with the finger, a surface moved with it, two fingers pinched, the system took the pointer, such as for a call, or the node stopped drawing. A node that acts on `release` acts when `inside` is `true` and `cancelled` is `false`. |
| `swipe` | `x`, `y` (numbers), `direction` (`'left'`, `'right'`, `'up'` or `'down'`), `deltaX`, `deltaY`, `speed` (numbers), `device` | A pointer flicked over the node and let go. The direction is the one that it went along the most, `deltaX` and `deltaY` are how far it went, and `speed` is how fast, in units per second. |
| `pinchStart` | `x`, `y` (numbers) | A second finger landed on the node, or on a node inside it, while the first one still pressed. The point is the middle between the two. |
| `pinch` | `x`, `y`, `deltaX`, `deltaY`, `scale`, `rotation` (numbers) | A finger of the pinch moved, at most once per frame. The value `scale` is how far the fingers are apart as a share of where they started, always above `0`, `rotation` is how far they turned since then, in radians from -π to π and positive clockwise on the screen, and `deltaX` and `deltaY` are how far their middle moved since the last event of the pinch. |
| `pinchEnd` | `x`, `y`, `scale`, `rotation` (numbers), `cancelled` (boolean) | A finger lifted. The value `cancelled` is `true` when the system or a node that went away took the fingers instead. |
| `scroll` | `deltaX`, `deltaY` (numbers) | The mouse wheel or a trackpad scrolled over the node, in UI units: the theme `scrollLine` for each step of a wheel, and the points a trackpad moved. A positive `deltaY` scrolls up. |
| `key` | `key` (string), `down`, `repeat`, `shift`, `control`, `alt`, `super` (booleans) | A key that the node names in its `keys` went down, repeated or went up. |
| `action` | `action` (string), `down` (boolean) | A navigation action that the node names in its `actions` went down or up. |
| `dragStart` | `type`, `item` (strings) | The person started to drag the node, which has `draggable`, or picked it up with accept. The value `item` is the id of the node. A `list`, a `slotGrid` and a reorderable `collection` report one of their own for the entry that leaves them. |
| `dragEnter` | `type`, `source`, `sourceItem` (strings) | A payload of a type that the node `accepts` came over it, under the pointer or under the focus that carries it. |
| `dragOver` | `x`, `y` (numbers) | The pointer moved a payload that the node accepts over it. |
| `dragLeave` | none | The payload left the node without dropping on it. |
| `drop` | `type`, `source`, `sourceItem` (strings), `x`, `y` (numbers) | A payload that the node accepts dropped on it. The value `source` is the id of the node it left and `sourceItem` the entry there, which is the id of that node for a node that drags itself. A payload that the focus carries drops at `x` and `y` of `0`. |
| `dragEnd` | `type`, `item` (strings), `dropped` (boolean) | What left the node by drag and drop ended its way, or the item that a reorderable collection moves. The value `item` is the entry that left, which is the id of a node that drags itself, and `dropped` tells whether a target took it, or whether the collection reported a `reorder`. It comes once for each drag, after the `drop` of the target, for the pointer, the keyboard, gamepads, remotes and screen readers alike, also when the player puts the payload back and when the node or its GUI leaves. |
| `layout` | `x`, `y`, `width`, `height` (numbers) | The layout gave the node its first place, or another place or size, as [places, transitions and selections](#places-transitions-and-selections) describe. |
| `transitionEnd` | `property`, `part` (strings), `cancelled` (boolean) | A transition of the node ended, or something broke it off. |
| `selectionChange` | `from`, `to`, `anchor`, `head`, `carets` (integers) | The caret or the selection of a text that the node edits moved. |
| `copy`, `cut` | none | The person pressed the keys that copy or cut on the system while the focus was on the node or on a node inside it, as [copying and pasting](#copying-and-pasting) describe. |
| `paste` | `text` (string) | The person pressed the keys that paste, and `text` is the text on the clipboard. |
| `filesEnter` | `x`, `y` (numbers) | Files that the person drags from the system came over the node, as [files from the system](#files-from-the-system) describe. |
| `filesOver` | `x`, `y` (numbers) | The files moved over the node. |
| `filesLeave` | none | The files left the node without dropping on it. |
| `filesDrop` | `files` (list of `{path, name}`), `x`, `y` (numbers) | The person dropped the files on the node. |
| `load` | `path` (string), `width`, `height` (numbers) | A picture or the video that the node shows arrived, as [pictures that load](#pictures-that-load) describe. |
| `fail` | `path`, `code`, `message` (strings) | A picture or the video that the node shows could not load. |

Positions are in the design coordinates of screen canvases, like `gui:bounds`. The value `device` names what drives the pointer. A pen reports how hard it presses in `pressure`, from `0` to `1`, how far it leans from upright toward the right and toward the bottom of the screen in `tiltX` and `tiltY`, and how far its barrel turns in `rotation`, all in radians, as far as the platform and the pen report them, as [pens](../input/input.md#pens) describe. They stay at `0` for the mouse and a finger. A pen that touches the screen acts as a finger, as [pens in the UI](#pens-in-the-ui) describe. Every node under the pointer that listens reports the pointer events. So a press on a button inside a card reaches both when both listen. A disabled node reports none of them. The pointer events follow the visible part of the node, and stop while a window, a dialog or a popup above it takes the pointer.

```lua
local math2d = require('haylen.math')
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.label{id = 'readout', text = 'Drag the card.'},
    ui.card{id = 'card', width = 240, height = 160, anchor = 'center',
        onPress = function(event) event.gui:set('readout', {text = 'Pressed with ' .. event.button .. '.'}) end,
        onDrag = function(event)
            local shape = event.gui:transform('card')
            shape.offset = shape.offset + math2d.vec2(event.deltaX, event.deltaY)
        end,
        onRelease = function(event) event.gui:set('readout', {text = event.inside and 'Dropped on the card.' or 'Dropped outside.'}) end,
        onHover = function(event) event.gui:set('card', {style = event.hovered and {colors = {raised = '#FF343B52'}} or {}}) end,
        onScroll = function(event) print('Scrolled ' .. event.deltaY .. '.') end,
        onMove = function(event)
            if event.hovering then print(string.format('A pen hovers at %.0f, %.0f.', event.x, event.y)) end
        end,
        onShow = function() print('The card shows.') end,
        onMount = function() print('The card joined the GUI.') end,
        onUnmount = function() print('The card left the GUI.') end,
    },
})
```

#### Places, transitions and selections

The event `layout` tells where the layout put the node, as [`gui:bounds`](#guiboundsid) returns it. It comes once when the node first draws, and then once for each frame that gave the node another place or size, after every change of that frame. So a handler never sees a place in between. A handler that changes the node itself hears the place that its change led to, and nothing more once the place stays. Scrolling, the offset of [`gui:transform`](#guitransformid) and a motion move only how the node draws, so they report nothing. A screen that slides in reports the places of its nodes once it rests.

The event `transitionEnd` comes once for each property that a [transition](../ui/styles.md#motion) of the node moved. The value `property` is its name in the `transition` of the style, such as `'opacity'` or `'transform'`, and `part` names the part of the node that moved, or is `''` for the node itself. The slide to a new place under `animateLayout` of the parent ends with the property `'layout'`. A node hears its `appear` and its `disappear` the same way. A node that disappears keeps this one handler until its motion ended, after its `unmount`.

- `cancelled` is `false` for a property that reached its value. It is `true` when another value, a change of the theme or a style without the transition broke the motion off. The motion to the new value then ends with an event of its own.
- A change that leaves the target of a property as it is breaks nothing off.
- The reduced motion of the system leaves many motions out. Such a property takes its value at once, and `transitionEnd` still comes, so an app may wait for it.

The change of screens is no transition of a node. The hooks `appeared` and `disappeared` of a [screen](#uiscreen) tell its end.

The event `selectionChange` comes from `textField`, `secretField`, `textArea`, `filterField`, `textEditor`, `codeEditor` and `richTextEditor`. It tells each new place once, whether the person, the text input of the platform, a screen reader or the app moved it. The offsets count the bytes of the text from `0`, as the [selections](text.md#selections) of `haylen.text` do. The selection runs from `from` up to `to`. It started at `anchor`, and the caret stands at `head`, so `head < anchor` for a selection toward the start of the text. All four are equal for a caret alone. A field reports from the moment its editing starts, and an editor from the moment it first shows. An editor with several carets reports its main range, with the number of its carets in `carets`. The event of a `secretField` holds the offsets and never the text.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 12,
    ui.label{id = 'readout', text = 'Write a note.'},
    ui.textArea{id = 'note', value = 'Meet at the harbor.', width = 400,
        onSelectionChange = function(event)
            local text = event.from == event.to and 'Caret at ' .. event.head or 'Selected ' .. (event.to - event.from) .. ' bytes'
            event.gui:set('readout', {text = text .. '.'})
        end,
        onLayout = function(event) print(string.format('The note is %.0f wide and %.0f tall.', event.width, event.height)) end,
    },
    ui.button{id = 'send', text = 'Send', style = {transition = {duration = 0.2}, pressed = {opacity = 0.5}},
        onTransitionEnd = function(event)
            if not event.cancelled then print('The ' .. event.property .. ' rests.') end
        end,
    },
})
```

#### Copying and pasting

A node with a handler of `copy`, `cut` or `paste` hears the keys that do it on the system, Command with C, X and V on Apple platforms and Control with them elsewhere, also Shift with Insert and Delete there. The keys go to the node with the focus and out from it to the first node that listens, so a handler on a board hears them from every card inside it. A node that is no control, such as a card, takes the focus itself when nothing inside it does: by Tab, by `autofocus` and by a press on it. A finger that scrolls from it moves no focus. The property `focusable = false` turns that off. A screen reader reads such a card by its `accessibilityLabel`, and without one by the texts inside it. A text field that edits keeps these keys for its own text, and keys that the node names in its `keys` stay a `key`.

The events `copy` and `cut` put nothing on the clipboard by themselves. The handler writes what the app copies as text with [`system.writeClipboardAsync`](system.md#systemwriteclipboardasynctext-options). The event `paste` brings the text, so the system asks the person nothing more on a desktop or in a browser. It does not come when the clipboard holds no text. A key that is held reports once. On a device without a keyboard, offer a button that reads the clipboard with [`system.readClipboardAsync`](system.md#systemreadclipboardasyncoptions).

```lua
local system = require('haylen.system')
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 12,
    ui.card{id = 'note', focusable = true, autofocus = true, padding = 20,
        onCopy = function(event) system.writeClipboardAsync(event.gui:get('text').text) end,
        onPaste = function(event) event.gui:set('text', {text = event.text}) end,
        ui.label{id = 'text', text = 'Meet at the harbor.'},
    },
    ui.textField{placeholder = 'Invite code', maxLength = 6, allowedCharacters = 'A-Z0-9', autocapitalize = 'characters',
        onRefuse = function(event) print('A code has no "' .. event.text .. '".') end},
})
```

#### Files from the system

A node with a handler of `filesDrop` takes the files that the person drags from the Finder, the Explorer or another app and drops on it. Of nodes inside each other, the innermost with the handler under the pointer takes them, also when the point lies on a control inside it that has none. A column or a label takes files too, although it lets the pointer through. What lies over the node, such as a dialog, keeps the files from it, and a disabled node takes none.

Files that a node takes never reach [`filesDropped`](events.md#app-and-plugins). Files that fall beside every such node reach it as ever, so an app with both has one place for each file.

The events `filesEnter`, `filesOver` and `filesLeave` let the node show that it takes the files, and they come only to a node with a handler of `filesDrop`. The event `filesDrop` ends the drag, so no `filesLeave` follows it. The files are known only as they fall. On iPhone, iPad, Vision Pro, Mac Catalyst, Android and the web, the app also hears of the drag only as the files fall, so `filesEnter` comes right before `filesDrop` there. Each entry of `files` holds the `path` that the app reads and the `name` that the person knows, as `filesDropped` describes.

```lua
local ui = require('haylen.ui')

local function highlight(event, color)
    event.gui:setStyle(event.id, {background = color})
end

ui.mount(ui.panel{id = 'photos', width = 400, height = 240, anchor = 'center',
    ui.label{id = 'readout', text = 'Drop photos here.'},
    onFilesEnter = function(event) highlight(event, 'selection') end,
    onFilesLeave = function(event) highlight(event, 'panel') end,
    onFilesDrop = function(event)
        highlight(event, 'panel')
        event.gui:set('readout', {text = 'Got ' .. #event.files .. ', first ' .. event.files[1].name .. '.'})
    end,
})
```

#### Pictures that load

Every node that paints a picture tells when it arrived: an `image`, an `avatar`, an `icon`, the icon of a `button`, the pictures of the rows of a `list` or of the slots of a `slotGrid`, an `imageView` and a `videoView` for its video. The event `load` holds the `path` as the node names it, such as `'photos/harbor.png'` or `'@minimap'`, and its natural size. The event `fail` holds the `code` and the `message` of the reason, such as `'notFound'` for a file that the app does not have and `'download'` for one that did not come down.

- A node tells each picture once for as long as it shows it. A new picture, such as another `image`, tells itself, also when it was in memory already.
- A picture that failed loads again by itself after a while, as long as something shows it. So a `load` may follow a `fail` of the same path.
- The pictures of a theme and the masks of a style belong to the look of the node and tell nothing.

```lua
local ui = require('haylen.ui')

ui.mount(ui.stack{width = 320, height = 200,
    ui.image{id = 'photo', image = 'photos/harbor.png', fit = 'cover',
        onLoad = function(event) event.gui:set('state', {visible = false}) end,
        onFail = function(event) event.gui:set('state', {text = event.message}) end,
    },
    ui.label{id = 'state', text = 'The photo loads.'},
})
```

#### Long presses and double clicks

A press that rests on a node for the theme `longPressDuration` is a long press, with the left button of the mouse, a finger or a pen. The node reports `press`, then `longPress`, then `release`, and a button reports no `click` for it. A pointer that travels away before that time scrolls or drags as ever. A node without a handler takes no long press, so its button still clicks however long the player holds it.

The innermost node that wants the long press takes it. A handler on a card also hears a press that rests on a button inside the card, and that button then does not click. A handler on the button itself comes first.

A double click is no event of its own. The values `clicks` of `click`, `press` and `select` count the clicks that follow each other quickly in one place, and every click reports at once, so nothing waits for a second one. The times are those of the [gestures](input.md#gestures): `doubleTapInterval` for a finger, and `doubleClickInterval` for the mouse, which is the one of the system unless the app sets it.

The value `item` of `press` and `longPress` names the entry of the node under the point: the row of a `list`, a `table` or a `tree`, the slot of a `slotGrid`, the item of a collection, the tab of `tabs`, the segment of a `segmentedControl` or the option of a `radioGroup`. It is `''` elsewhere.

The other devices reach the long press too:

| Device | How |
| --- | --- |
| Keyboard, gamepad and TV remote | Holding accept on the focused control. The control looks pressed at once, and a shorter press clicks as it lets go. |
| Menu key, `uiMenu` | A press of it, unless a `contextMenu` lies around the focus, which then opens. |
| TalkBack on Android | The long press of the element, by a double tap whose second tap rests. |
| VoiceOver on iPhone, iPad, Apple TV and Vision Pro | The action `Long press` of the element, whose name the text `haylen.ui.longPress` translates. |
| VoiceOver on a Mac | The command that shows the menu of the element. |
| Orca on Linux | The action `longPress` of the element. |
| Screen readers on Windows and in a browser | The menu key, since neither UI Automation nor ARIA has an action for it. |

- A long press of the focus reports the middle of the control as `x` and `y`, and neither `device` nor `button`.
- Only a control whose own long press, or that of a node around it, has a handler waits for accept to let go. Every other control clicks as accept goes down. A text field, a slider and the other controls that use accept for themselves keep it, unless the handler is on the control itself.
- A node with a handler that is no control, such as a card, takes the focus when nothing inside it does, so these devices reach it. The property `focusable = false` turns that off.
- A `contextMenu` inside or around the node follows the same rule: the innermost takes the finger. On the same node both happen, so a `contextMenu` with an `onLongPress` reports it and opens. The mouse opens a menu with a right click alone.
- A `draggable` node with a handler lifts as the press rests, with the mouse as with a finger, and reports `longPress` as it lifts. The app decides which of the two it needs.
- A control that takes the pointer at once, such as a slider or a touch button, reports the long press beside what it does with the pointer, once for each press that rested where it went down.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.label{id = 'readout', text = 'Hold a file or click it twice.'},
    ui.list{id = 'files', width = 320, items = {{id = 'map', text = 'Map'}, {id = 'letter', text = 'Letter'}},
        onSelect = function(event)
            if event.clicks == 2 then
                event.gui:set('readout', {text = 'Opened ' .. event.item .. '.'})
            end
        end,
        onLongPress = function(event)
            event.gui:set('readout', {text = 'Options of ' .. event.item .. ', from ' .. (event.device or 'the focus') .. '.'})
        end,
    },
})
```

#### Popups that open and close

A `combo`, a `menuButton`, a `contextMenu`, a `datePicker`, a `timePicker` and a `colorField` report `open` as their popup opens and `close` as it closes, whether the player, a choice in it or a [command](#guicommandid-name-arguments) did it, to a node that has a handler for them. Neither has values of its own. A node that hides while its popup is open reports `close` too.

```lua
local ui = require('haylen.ui')

ui.mount(ui.combo{items = {{id = 'easy', text = 'Easy'}, {id = 'hard', text = 'Hard'}}, selected = 'easy',
    onOpen = function() print('The list is open.') end,
    onClose = function() print('The list is closed.') end,
})
```

#### Swipes

A swipe is a pointer that goes at least `swipeMinDistance` within `swipeMaxDuration`, the settings of the [gestures](input.md#gestures) of the app, with a finger, a pen or the left button of the mouse. The innermost node under the place where it went down that listens to `swipe` hears it once the pointer lets go.

An area that scrolls along the way of the pointer, or a surface that it moves, such as a sheet, always comes first. So a row of a list that scrolls up and down hears the swipes to its sides, and the list keeps scrolling. A control that the swipe started on lets go without a click, and a second finger ends the swipe.

A keyboard, a gamepad or a screen reader makes no swipe, so offer what it does in another way too, such as a button or a [context menu](#uicontextmenuproperties).

```lua
local ui = require('haylen.ui')

ui.mount(ui.scroll{height = 400, ui.column{id = 'mail', gap = 8,
    ui.card{id = 'letter', onSwipe = function(event)
        if event.direction == 'left' then
            event.gui:replaceChildren('mail', {ui.label{text = 'The letter is gone.'}})
        end
    end, ui.label{text = 'Swipe this letter to the left.'}},
}})
```

#### Pinches

Two fingers pinch the innermost node under both of them that listens to `pinchStart`, `pinch` or `pinchEnd`. Both fingers then belong to that node until one lifts: a button that the first finger pressed lets go without a click, and no area around the node scrolls. A finger that already scrolls, drags or holds a touch control starts no pinch. The gestures of the game in [`haylen.input`](input.md#gestures) report the same `scale` and `rotation` for a pinch outside the GUIs.

A pinch needs a touch screen. Offer the wheel, a slider or buttons for the same change on the other devices.

```lua
local math2d = require('haylen.math')
local ui = require('haylen.ui')

local size = 1
ui.mount(ui.card{id = 'map', width = 400, height = 300, anchor = 'center',
    onPinch = function(event)
        event.gui:transform('map').scale = math2d.vec2(size * event.scale, size * event.scale)
    end,
    onPinchEnd = function(event) size = size * event.scale end,
})
```

#### Keys of a node

Keys and navigation actions go first to the node with the focus, then to its parent and on out to the root of its GUI. The first node that takes one keeps it. So a node that lists `'enter'` in its `keys` hears enter while the focus is on it or on any node inside it, and the focused control does not press. A node that takes a key or an action as it goes down hears it repeat and go up, also when the focus moves away meanwhile. A node that hides while it holds a key hears it go up at once, and the key stays with the UI until the player lets it go. What no node takes moves the focus, presses the focused control or goes back, and the game hears the rest. While the focus is on a node that names a key, the game does not hear that key. A disabled node takes no new key, and while a control edits, such as a text field that the player types in, the keys, the text and the actions go to that control alone, never to the nodes around it, and what it leaves, such as Tab, moves the focus.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{id = 'editor', keys = {'f2', 'delete'}, actions = {'uiMenu'},
    onKey = function(event)
        if event.down and not event['repeat'] then
            print('The editor took ' .. event.key .. '.')
        end
    end,
    onAction = function(event)
        if event.down then
            print('The editor opens its menu.')
        end
    end,
    ui.textField{id = 'title', value = 'Untitled'},
    ui.button{id = 'save', text = 'Save'},
})
```

### Navigation

The navigation shows the screens of an app: stacks that push and pop screens in the area of a node of a frame, tabs that each keep a stack, a split of a list and its detail, presentations over everything, such as sheets, popovers, drawers, dialogs and the alerts and action sheets that the engine builds, the toasts, snackbars and banners above them all, and the routes that turn links into the state of the navigation. The [navigation guide](../ui/navigation.md) explains the model, when to use each part and how they fit together.

#### ui.Screen

The base class of screens, for [`haylen.class`](haylen.md). A screen is a table with a `build` method, which returns the node table of its GUI, and optional hooks. A plain table with a `build` method is a screen too.

| Hook | When it runs |
| --- | --- |
| `build(self)` | Once, the first time the screen shows. It returns the node table of its GUI. |
| `appear(self)` | The screen starts to show, as it comes on top of its stack, the screens above it leave, its tab shows again or its presentation opens. |
| `appeared(self)` | Its transition ended, and input reaches it. |
| `disappear(self)` | The screen starts to leave the screen. |
| `disappeared(self)` | The screen no longer shows. |
| `update(self, dt)` | Every frame while the screen draws, with the real time of the frame in seconds. |
| `render(self)` | Every frame while the screen draws, before the UI draws. |
| `back(self)` | The person is about to take the screen away: the system back, or for a presented screen a tap on the backdrop or a drag that dismisses it, or a [link](../ui/navigation.md#unsaved-work) that opens elsewhere. Returning `true` keeps it, such as to ask first whether to drop unsaved work. |
| `remove(self)` | The screen left its stack or its presentation for good. Everything it owns ends right after, and its GUI unmounts. |

A screen names itself with the field `name`, a text such as `'checkout'` that its table holds before the screen joins a stack or a presentation, which the events [`screenAppeared` and `screenDisappeared`](events.md) tell.

The engine sets these fields on the table:

| Field | Value |
| --- | --- |
| `gui` | The [`Gui`](#gui) of the screen, once it is built. It shares the focus with the GUIs around it. |
| `stack` | The [`NavigationStack`](#navigationstack) that holds the screen, or `nil`. |
| `presentation` | The [`Presentation`](#presentation) that shows the screen, or `nil`. |

A failing hook goes to the error screen as a failure of the lifecycle. A `build` method that is missing raises `A screen needs a "build" method that returns the node table of its GUI.`, and one that returns something else raises `The "build" method of a screen must return a node table, not <type>.`, both on the error screen.

```lua
local haylen = require('haylen')
local ui = require('haylen.ui')

local Settings = haylen.class('Settings', ui.Screen)

function Settings:build()
    return ui.column{ui.label{text = 'Settings', font = 'title'}, ui.toggle{id = 'sound', text = 'Sound', checked = true}}
end

function Settings:appeared()
    print('Settings shows.')
end
```

#### Transitions

Every function that changes a stack or a presentation takes a transition table as its last argument.

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `effect` | string | `'slide'` | `'slide'` moves the screens along the reading direction, `'fade'` cross fades them, `'rise'` brings the screen up from the bottom of the screen and takes it back down, `'none'` changes at once, and the name of an effect that [`ui.addNavigationEffect`](#uiaddnavigationeffectname-pose-options) added moves them its own way. |
| `duration` | number | `0.3` | Seconds. Zero changes at once. |
| `ease` | easing | `'cubicOut'` | The [easing](tween.md#easing) of the motion. |

While the system asks for reduced motion, a slide and a rise cross fade instead. A change with an effect that no one added raises `No navigation effect is named "<name>". Use "slide", "fade", "rise", "none" or an effect that the app or a plugin added.` and changes nothing. The screen that comes moves only once its GUI laid out with every picture it shows, waiting at most half a second, as the [navigation guide](../ui/navigation.md#what-a-stack-does) explains. A transition with another key raises `Unknown option "<key>".`, and a duration that is negative or not finite raises `The "duration" of a navigation transition is a finite number of seconds, 0 or more.`.

```lua
local ui = require('haylen.ui')

local frame = ui.mount(ui.column{id = 'middle', grow = 1})
local stack = ui.newNavigationStack{gui = frame, id = 'middle', root = Home()}
stack:push(Detail(), {effect = 'fade', duration = 0.2})
stack:pop({effect = 'slide', duration = 0.4, ease = 'quadOut'})
```

#### ui.addNavigationEffect(name, pose, options)

Adds an effect of the transitions of the navigation under `name`, which the `effect` of a [transition](#transitions) then names, and returns the `Connection` that removes it. The effect added last for a name answers, so an effect named `'slide'` covers the built-in slide, and the one before it answers again once it leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends. The function `pose(frame)` runs in every frame of a transition for each screen that comes or goes and returns how the screen draws.

| Field of `frame` | Type | Meaning |
| --- | --- | --- |
| `distance` | number | How far the screen is from its place, 0 where it rests and 1 out of sight. |
| `across` | vector | The offset that takes the screen out of its area across the reading direction, toward the side it comes from or goes to, mirrored in a right to left interface. |
| `below` | number | The distance down that takes the screen below the screen of the device. |
| `above` | boolean | Whether the screen is the one above the other, the one that comes or the one that goes back, which a presentation always is. |
| `reducedMotion` | boolean | Whether the system asks for reduced motion. |

| Field of the result | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | vector | `vec2(0, 0)` | How far the screen moves from its place. |
| `scale` | vector | `vec2(1, 1)` | The scale of the screen around its center. |
| `opacity` | number | `1` | The opacity of the screen. |
| `tint` | color | white | The color that multiplies the colors of the screen. |

The surface of a presented screen moves, scales and fades with it. The option `owner` ends the effect with its owner. A result that is not a table raises `The function of a navigation effect returns a table of "offset", "scale", "opacity" and "tint".`, and a result with another key raises `Unknown option "<key>".`.

```lua
local ui = require('haylen.ui')
local m = require('haylen.math')

-- The screen that comes grows from a smaller size as it fades in, and the screen that goes shrinks as it fades out.
ui.addNavigationEffect('zoom', function(frame)
    local size = 1 - 0.1 * frame.distance
    return {scale = m.vec2(size, size), opacity = 1 - frame.distance}
end, {owner = self})

stack:push(Detail(), {effect = 'zoom'})
```

#### ui.newNavigationStack(options)

Creates a stack of screens in the area of the node `id` of the mounted GUI `gui` and returns its [`NavigationStack`](#navigationstack). Only its top screen shows. The stack lives until it closes, its owner ends or its GUI unmounts.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gui` | `Gui` | required | The GUI whose node holds the area, such as the frame of the app or the GUI of a screen. |
| `id` | string | required | The id of the node. |
| `root` | screen | none | The first screen, which shows at once. |
| `edgeBack` | boolean | as the system does | Goes back as a finger drags from the edge where the interface starts, as [the navigation guide](../ui/navigation.md#back-from-the-edge) explains. Without it the stack follows [`ui.setEdgeBack`](#uisetedgebackvalue). |
| `owner` | table or userdata | the default owner | Closes the stack when it ends, like the [owners of `haylen.events`](events.md#owners). |

A table with another key raises `Unknown option "<key>".`. A missing GUI raises `A navigation stack names the GUI that holds its area with "gui".`, a missing id raises `A navigation stack names the node of its area with "id".`, a GUI that is not mounted raises `The GUI of a region must be mounted.` and an id that the GUI lacks raises `The GUI of the region has no node with the id "<id>".`.

```lua
local ui = require('haylen.ui')

local frame = ui.mount(ui.column{gap = 0, ui.row{height = 96, ui.label{id = 'title', text = 'Home'}}, ui.column{id = 'middle', grow = 1}}, {sharedFocus = true})
local stack = ui.newNavigationStack{gui = frame, id = 'middle', root = Home()}
stack:on('change', function(event)
    frame:set('title', {text = event.top.title})
end)
```

#### ui.newNavigationTabs(options)

Creates tabs that each keep a stack in the area of the node `id` of the mounted GUI `gui`, and returns their [`NavigationTabs`](#navigationtabs). The stack of a tab builds its root screen the first time the tab shows.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gui` | `Gui` | required | The GUI whose node holds the area. |
| `id` | string | required | The id of the node. |
| `tabs` | list | required | The tabs, each a table `{id = 'home', root = function() return Home() end}`, whose function makes the root screen. |
| `selected` | string | the first tab | The tab that shows first. |
| `owner` | table or userdata | the default owner | Closes the tabs when it ends. |

A list that is missing raises `Navigation tabs list their tabs in "tabs", each a table with an "id" and a "root" function.`, and a tab that is not a table raises `The item <n> of "tabs" of "navigationTabs" is invalid: table expected, got <type>.`. An empty list raises `Navigation tabs need at least one tab.`, a repeated id raises `The navigation tab "<id>" is given more than once.`, a selected id that no tab has raises `There is no navigation tab with the id "<id>".` a tab without an id raises `Every navigation tab needs an id.`, a root that is not a function raises `The "root" option is a function that returns a screen.` and a root that returns no screen raises `A screen is a table with a "build" method, not <type>.`.

```lua
local ui = require('haylen.ui')

local tabs = ui.newNavigationTabs{gui = frame, id = 'middle', tabs = {
    {id = 'home', root = function() return Home() end},
    {id = 'library', root = function() return Library() end},
}}
```

#### ui.newNavigationSplit(options)

Creates a list and its detail and returns their [`NavigationSplit`](#navigationsplit). Expanded, the list shows in the `primary` area and the detail in the `detail` area. Collapsed, the detail screens move on top of the list in the `primary` area.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `primary` | table | required | The area of the list, `{gui = frame, id = 'list'}`. |
| `detail` | table | required | The area of the detail, `{gui = frame, id = 'detail'}`. |
| `root` | screen | required | The screen of the list. |
| `placeholder` | function | none | Makes the screen that shows in the detail area while nothing is picked. |
| `collapsed` | boolean | `false` | Whether the split starts collapsed. |
| `owner` | table or userdata | the default owner | Closes the split when it ends. |

A missing area raises `A navigation split names the area of its list with "primary", such as {gui = frame, id = "list"}.` or the same sentence for `detail`, a missing root raises `A screen is a table with a "build" method, not nil.` and a placeholder that is not a function raises `The "placeholder" option is a function that returns a screen.`.

```lua
local ui = require('haylen.ui')

local split = ui.newNavigationSplit{primary = {gui = frame, id = 'list'}, detail = {gui = frame, id = 'detail'}, root = Inbox(), placeholder = function() return Pick() end}
split:showDetail(Chat(person))
```

#### ui.present(screen, options)

Presents a screen over everything the app shows and returns its [`Presentation`](#presentation). A modal presentation takes the input and the focus of the GUIs under it until it leaves, and the focus goes back where it was. Screen readers reach only it and what lies above it meanwhile. The table `options` is optional. The [navigation guide](../ui/navigation.md#presentations-open-a-new-flow) explains when to use each style.

| Style | What it is |
| --- | --- |
| `'sheet'` | A surface of the theme `panel` color that rises from the bottom. On a compact screen it fills the width and rests at one of its `detents`. On a wide screen a `'form'` sheet floats as a rounded card in the middle without a grabber, as tall as its screen measures when every detent is `'fit'` or a number and otherwise as tall as `maxHeight`, and a `'page'` sheet rests at its detents along the bottom with a bounded width. |
| `'fullScreen'` | A surface of the theme `background` color over the whole screen, which lays out the screen in the safe area. |
| `'dialog'` | The screen fades in over the dimmed screen and lays out in the safe area, where it draws its own card, usually a [`dialog`](#uidialogproperties). |
| `'drawer'` | A panel the height of the screen that slides in from the start edge, the right edge of a right-to-left interface. |
| `'popover'` | A floating card with an arrow under or over the node of `anchor`, as tall as its screen measures. On a compact screen it is a sheet. |
| A name of [`ui.addPresentationStyle`](#uiaddpresentationstylename-style-options) | A style that the app or a plugin added, which lays the screen out its own way. |

A screen is compact while its safe area is narrower than 824 UI units, or than the 618 points that those units span in the `'physical'` [scale mode](#uisetscalemodemode), such as a phone in portrait whatever the scale of its UI.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `style` | string | `'sheet'` | One of the styles above. |
| `transition` | table | the transition of the style: a rise, a slide for a drawer, or a fade of 0.2 seconds for a dialog and a popover | The [transition](#transitions) of the presentation and of its dismissal. |
| `dismissible` | boolean | `true` | Whether the person dismisses it with a tap on the backdrop, a drag, Escape or the system back. |
| `modal` | boolean | `true` | The value `false` leaves the input and the focus of the app to the GUIs under a sheet, which draws no backdrop, such as the queue of a player that stays open while the person browses. Only a sheet, or a style that allows it, can be not modal. |
| `blur` | number | the theme metric `overlayBlur` | The radius in UI units that blurs what lies behind the surface, which shows only through a surface that does not cover it. |
| `opacity` | number | the theme metric `overlayOpacity` | How much of the color of the surface covers what lies behind it, from 0 to 1. While the system asks for reduced transparency, the surface covers it whole. |
| `detents` | list | `{'large'}` | The heights a sheet rests at, from the lowest to the highest: `'medium'` for half the screen, `'large'` for nearly all of it, `'fit'` for the height its screen measures, or a number, the height of its screen in UI units. |
| `detent` | integer | `1` | The place in `detents` of the detent the sheet opens at. |
| `contentDrags` | boolean | `true` | Passes the finger that drags content of the screen that scrolls down on to a sheet: up, the sheet rises to its highest detent before the content scrolls, and down, the sheet goes down once the content shows its start. |
| `grabber` | boolean | `true` with more than one detent | Shows the grabber along the top of a sheet that rests at its detents, which a drag moves and a tap moves to the next detent. A card on a wide screen has none. |
| `size` | string | `'form'` | How a sheet shows on a wide screen: `'form'` or `'page'`. |
| `maxWidth` | number | `760` | The widest that a form sheet grows on a wide screen, in UI units. |
| `maxHeight` | number | `1000` | The tallest that a form sheet grows on a wide screen, in UI units. |
| `width` | number | `480` for a popover, `560` for a drawer | The width of a popover and of a drawer, in UI units. A drawer takes at most 85 percent of the screen. |
| `anchor` | table | none | The node a popover points at, `{gui = gui, id = 'share'}`. |
| `color` | color | the theme color | The color of the surface, such as a dark stage behind pictures. |
| `owner` | table or userdata | the default owner | Dismisses the presentation at once when it ends. |
| `onDismiss` | function | none | Hears the table `{presentation, result, reason}` once the presentation left and its screen was removed. The reason is `'dismissed'` when the app dismissed it, `'person'` when the person did, and `'replaced'` when a link of the router replaced what the person was doing. |

A drag on the grabber, on a part of the surface that no control takes, or on content that scrolls while `contentDrags` is on, moves a sheet between its detents and glides it to the detent nearest to where it was heading. A sheet dragged well below its lowest detent, a card dragged down, a drawer dragged toward its edge, and each of them flicked that way at 700 points a second or more are dismissed, after the screen agreed through its `back` hook, and otherwise they glide back. On a compact screen, the GUIs behind a modal sheet shrink a little as it nears the top, so the sheet reads as a card over them. While the system asks for reduced motion, a slide and a rise cross fade instead.

The backdrop takes the theme `overlay` color. A screen that a stack or another presentation holds raises `The screen already shows in a navigation stack or in a presentation.`, a width or height that is not finite and positive raises `The widths and heights of a presentation must be finite and positive.`, a negative blur raises `The blur behind a presentation must be zero or more.`, an opacity outside 0 to 1 raises `The opacity of the surface of a presentation must be from 0 to 1.`, a detent that is not one of the names or a number raises `A detent is "medium", "large", "fit" or a height in UI units, not <value>.`, an empty list of detents raises `A sheet needs at least one detent.`, a detent height that is not finite and positive raises `The height of a detent must be finite and positive.`, a `detent` out of the list raises `The "detent" a sheet opens at is the place of one of its detents, from 1 to <count>.`, a style that no one added raises `No presentation style is named "<name>". Use "sheet", "fullScreen", "dialog", "drawer", "popover" or a style that the app or a plugin added.`, a presentation that is not modal in a style that takes the input of the app raises `A presentation of the style "<style>" takes the input and the focus of everything under it, so only a style that leaves them, such as a sheet, can be not modal.`, and a popover without an anchor raises `A presentation of the style "popover" needs the node it points at as its anchor.`.

```lua
local ui = require('haylen.ui')

-- The queue of a player rests at half the screen and opens to nearly all of it.
local queue = ui.present(Queue(), {detents = {'medium', 'large'}})
queue:on('detentChange', function(event)
    print('The queue rests at detent ' .. event.detent .. '.')
end)

-- A picker returns what the person picked to whoever presented it.
local color = ui.present(ColorPicker(), {style = 'popover', anchor = {gui = frame, id = 'color'}}).result:await()

-- A menu of the app slides in from the start edge.
ui.present(Menu(), {style = 'drawer'})
```

#### ui.addPresentationStyle(name, style, options)

Adds a style of presentations under `name`, which the `style` of [`ui.present`](#uipresentscreen-options) then names, and returns the `Connection` that removes it. The style added last for a name answers, so a style named `'sheet'` covers the built-in sheet, and the one before it answers again once it leaves. A presentation keeps the style it was presented with and leaves at once, with the reason `'owner'`, if that style leaves before it. The option `owner` ends the style with its owner.

| Field of `style` | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layout` | function | required | Runs in every frame that a presentation of the style draws, with the table `frame`, and returns where the presentation lays out and how it looks. |
| `adapt` | function | none | Runs before `layout` with the same `frame` and returns the name of the style that the presentation takes on that frame instead, such as `'sheet'` on a compact screen, or `nil` to keep this style. The navigation follows one change of style. |
| `transition` | table | a rise | The [transition](#transitions) of a presentation that names none. |
| `modeless` | boolean | `false` | Whether a presentation of the style may set `modal` to `false` and leave the input and the focus of the app to the GUIs under it. |
| `anchored` | boolean | `false` | Whether a presentation of the style needs an `anchor`. |

| Field of `frame` | Type | Meaning |
| --- | --- | --- |
| `display` | rect | The visible area of the screen in UI coordinates. |
| `safe` | rect | The safe area of the screen in UI coordinates. |
| `pointsPerUnit` | number | The points of the screen that one UI unit spans. |
| `radius` | number | The corner radius of the panels of the theme. |
| `contentHeight` | number | The height that the screen measures at the width of its area. |
| `anchor` | rect or `nil` | Where the node of the `anchor` of the presentation drew, while it draws. |
| `rightToLeft` | boolean | Whether the UI reads from right to left. |
| `compact` | boolean | Whether the screen is compact, as the styles above explain. |
| `offset` | number | How far a drag or a glide moved the surface from where it rests toward where it closes. |
| `top` | number | The top of the surface at the detent the presentation rests at, moved by `offset` and stretched past the highest detent. |
| `highest` | number | The top of the surface at the highest detent. |
| `lowest` | number | The top of the surface at the lowest detent. |
| `modal` | boolean | The option `modal` of the presentation. |
| `width` | number or `nil` | The option `width` of the presentation. |
| `maxWidth` | number | The option `maxWidth` of the presentation. |
| `maxHeight` | number | The option `maxHeight` of the presentation. |
| `grabber` | boolean | Whether the presentation shows the grabber of a sheet. |

| Field of the result | Type | Default | Meaning |
| --- | --- | --- | --- |
| `area` | rect | empty | Where the screen lays out. |
| `surface` | rect | empty | Where the surface draws, in the color of the presentation or the theme `panel` color. An empty surface draws none, as a dialog that draws its own card. |
| `radii` | vector | `vec4(0, 0, 0, 0)` | The radius of each corner of the surface, from the top left clockwise. |
| `grabber` | rect | empty | Where the grabber of a sheet draws, which a tap moves to the next detent. |
| `arrow` | vector | `nil` | The tip of an arrow from the surface to the anchor. |
| `arrowUp` | boolean | `false` | Whether the arrow points up, from a surface under its anchor. |
| `behindScale` | number | `1` | How much the GUIs behind a modal presentation shrink. |
| `backdrop` | boolean | `true` | Whether a modal presentation dims what lies under it. |
| `shadow` | boolean | `false` | Whether the surface casts the shadow of the theme. |
| `background` | boolean | `false` | Whether the surface takes the theme `background` color instead of the `panel` color. |
| `drag` | string | `'none'` | How the person drags the surface toward where it closes: `'none'`, `'down'` and `'start'`, which close it once dragged a third of its length or flung, or `'detents'`, which moves it between the detents of the presentation and closes it below the lowest one, with the surface at `top`. |

A style without `layout` raises `The presentation style "<name>" needs the function "layout", which returns where a presentation lays out and how it looks.`. A `layout` that returns no table raises `The function "layout" of a presentation style returns a table of "area", "surface" and how the presentation looks.`, a result with another key raises `Unknown option "<key>".`, an `adapt` that returns something other than a name or `nil` raises `The function "adapt" of a presentation style returns the name of another style or nil.`, and an `adapt` that names a style that no one added raises `The presentation style "<name>" becomes the style "<other>" on this screen, which no one added.`.

```lua
local ui = require('haylen.ui')
local m = require('haylen.math')

-- An inspector slides in along the end edge on a wide screen and is a sheet on a compact one.
ui.addPresentationStyle('inspector', {
    modeless = true,
    transition = {effect = 'fade'},
    adapt = function(frame)
        if frame.compact then
            return 'sheet'
        end
    end,
    layout = function(frame)
        local width = frame.width or 420
        local panel = m.rect2d(frame.safe.x + frame.safe.width - width, frame.safe.y, width, frame.safe.height)
        return {area = panel, surface = panel, shadow = true, backdrop = frame.modal}
    end,
}, {owner = self})

ui.present(Inspector(), {style = 'inspector', modal = false})
```

#### ui.presentAlert(options)

Presents an alert or an action sheet that the engine builds and returns its [`Presentation`](#presentation), whose `result` is the id of the action the person chose. An alert interrupts with a decision, such as a confirmation before something is deleted, as a [`dialog`](#uidialogproperties) over the dimmed screen. An action sheet offers the choices of one control, such as the ways to share a picture: next to its anchor as a popover on a wide screen, and from the bottom of a compact one or without an anchor.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `style` | string | `'alert'` | `'alert'` or `'actionSheet'`. |
| `title` | text | none | The title. |
| `message` | text | none | The message under the title. |
| `actions` | list | required | The actions, each a table `{id = 'delete', text = 'Delete', role = 'destructive'}`. |
| `anchor` | table | none | The node an action sheet points at on a wide screen, `{gui = gui, id = 'share'}`. |
| `owner` | table or userdata | the default owner | Dismisses the alert at once when it ends. |
| `onDismiss` | function | none | Hears the table `{presentation, result, reason}` once the alert left, with the reasons of `onDismiss` of [`ui.present`](#uipresentscreen-options). |

The role of an action is `'default'`, `'cancel'` or `'destructive'`. The cancel action leads, so it sits at the start of a row of answers and under the other actions of an action sheet. The person also chooses it by dismissing the alert with Escape, the system back or a tap outside an action sheet, and an alert without a cancel action stays until one of its actions closes it. A destructive action shows in the danger color, and the last default action of an alert is the preferred one, in the primary color, with the focus. An alert without a default action gives the focus to its cancel action, never to a destructive one.

A missing list raises `An alert lists its actions in "actions", each a table with an "id", a "text" and a "role".`, an action that is not a table raises `The item <n> of "actions" of "<function>" is invalid: table expected, got <type>.`, an `anchor` that is not a table raises `The option "anchor" of "<function>" is invalid: table expected, got <type>.`, an empty list raises `An alert needs at least one action.`, a missing id raises `Every action of an alert needs an id.`, a missing text raises `The action "<id>" of an alert needs a text.`, a repeated id raises `The alert uses the action id "<id>" more than once.` and a second cancel action raises `An alert has one cancel action at most.`.

```lua
local ui = require('haylen.ui')

local answer = ui.presentAlert{
    title = 'Delete the playlist?',
    message = 'Its songs stay in your library.',
    actions = {{id = 'keep', text = 'Keep', role = 'cancel'}, {id = 'delete', text = 'Delete', role = 'destructive'}},
}.result:await()

if answer == 'delete' then
    deletePlaylist()
end

ui.presentAlert{style = 'actionSheet', anchor = {gui = frame, id = 'share'}, actions = {
    {id = 'copy', text = 'Copy link'},
    {id = 'message', text = 'Send in a message'},
    {id = 'cancel', text = 'Cancel', role = 'cancel'},
}}
```

#### ui.showMessage(options)

Shows a toast, a snackbar or a banner over everything the app shows, above every GUI and every presentation, and returns its [`Message`](#message). A message tells of something that happened and goes away on its own, so it never takes the focus and the person goes on with what they were doing. The [navigation guide](../ui/navigation.md#messages) explains when to use each style.

| Style | What it is |
| --- | --- |
| `'toast'` | A pill at the bottom middle of the safe area, or of the area of [`ui.setMessageArea`](#uisetmessageareaarea), that fits its text, for a short confirmation, such as a saved file. A stack shows the theme `toastLimit` toasts at once, and a toast lasts 3 seconds. |
| `'snackbar'` | A bar across the bottom, as wide as the theme `toastWidth` within the safe area, with the corner radius of controls, for an action that the person may take back, such as an undo after a deletion. A stack shows one snackbar at a time, and a snackbar lasts 4 seconds, or 6 with an action. |
| `'banner'` | A card that drops in under the status bar at the top of the safe area, as wide as the theme `toastWidth`, with the corner radius of panels and a picture at its start, for news that the person may open, such as a chat message. A stack shows one banner at a time, and a banner lasts 5 seconds. |
| A name of [`ui.addMessageStyle`](#uiaddmessagestylename-style-options) | A style that the app or a plugin added, which places, times and rounds its messages its own way. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `style` | string | `'toast'` | One of the styles above. |
| `title` | text | none | A bold line over the text. |
| `text` | text | none | The message. A message needs a `title` or a `text`. |
| `icon` | string | none | The path of a round picture at the start of the message, such as the avatar of whoever wrote, in place of the indicator. |
| `action` | text | none | The text of a button at the end of the message, such as `'Undo'`. |
| `tone` | tone | `'neutral'` | The color of the message, and the symbol of the indicator `'icon'`: a check for `'success'`, a cross for `'danger'`, an exclamation mark for `'warning'` and an "i" for the other tones. |
| `variant` | string | `'solid'` | How the message paints its tone. The value `'solid'` fills it with the color of the tone. The value `'soft'` fills it with the pale color of the tone over the raised color, which keeps it opaque, with a border of the tone. The value `'outline'` fills it with the raised color of the theme, with a border of the tone. A neutral message takes the colors of tooltips. A theme that paints the `toast` surface with an image keeps the image and gives the tone to the indicator. |
| `indicator` | string | `'none'` | What shows before the text: `'none'`, `'icon'` for the symbol of the tone, `'busy'` for a spinner, or `'progress'` for a ring that fills with `progress`. |
| `progress` | number from 0 to 1 | `0` | How full the ring of the indicator `'progress'` is. |
| `closable` | boolean | `false` | Shows a close button at the end of the message. |
| `duration` | number from 0 to 3600 | the duration of the style | The seconds on screen, from when the message comes on screen. The value `0` keeps the message until something lets it go. |
| `priority` | string | `'normal'` | `'low'`, `'normal'` or `'high'`. Among the messages that wait, a higher priority goes first, and a high priority interrupts what a screen reader says. |
| `position` | string | the position of the style, `'bottom'`, or `'top'` for a banner | Where the stack sits. The values `'top'` and `'bottom'` are the middle of the edge. The values `'topStart'`, `'topEnd'`, `'bottomStart'` and `'bottomEnd'` are its sides, where start is the left of a left-to-right UI. |
| `arrangement` | string | `'list'` | How the messages of the stack line up: `'list'` or `'deck'`. |
| `expandable` | boolean | `true` | Opens a deck into a list while the pointer or a finger is on it. Without it, the deck keeps its depth. |
| `owner` | table or userdata | the default owner | Lets the message go at once when it ends. |
| `onShow` | function | none | Hears the table `{message}` when the message comes on screen. For a message that waited, that is when its turn comes. |
| `onTap` | function | none | Hears the table `{message, reason}` when the person taps the message, which then leaves. |
| `onAction` | function | none | Hears the table `{message, reason}` when the person presses the action, which lets the message go. |
| `onDismiss` | function | none | Hears the table `{message, reason}` once the message left the screen. |

The messages of every position form one stack, so they never cover each other:

- In a `'list'`, the messages line up in the order they came on screen. A stack shows the theme `toastLimit` toasts and one snackbar and one banner at once, or the `limit` of a style that the app added, and the next ones of a style wait their turn without taking room. Among those that wait, a higher priority goes first, and the same priority keeps the order they asked to show in. Their time starts once they show.
- A snackbar, a banner or a message of a style that `replaces` that waits with a higher priority than the one of its style and position that shows replaces it. The one that shows leaves with the reason `'replaced'`, and the new one comes on screen once it left.
- In a `'deck'`, the newest message is in front at the edge. The older ones peek out behind it, smaller, each the theme `toastPeek` past the message in front of it.
- An `expandable` deck opens into a list while the pointer or a finger is on it. It stays open while the pointer is anywhere in the area its messages take.
- A deck that is not expandable keeps its depth. Its messages behind the front leave every press to the front one. Each tap or swipe takes the front message away, and the next one comes forward.
- The time of the messages of a stack stops while the pointer or a finger is on it.
- When an edge of the safe area is too narrow for its start, middle and end stacks side by side, they form one stack. Every message keeps its side in it.

A toast of a list is as wide as what it shows. It grows up to the theme `toastWidth` times the [text scale](#uisettextscalescale), within the safe area. A snackbar, a banner, a message of a style that fills and the messages of a deck all take that width, so they line up.

A message slides in from the edge of its stack and fades in, a snackbar, a banner and a message of a style whose `travel` is `'height'` by their whole height, so a banner drops in under the status bar. It settles into its place as the messages around it come and go, and fades out while its place shrinks. While the system asks for reduced motion, it only fades. Its action and its close button never take the focus, so a new message never pulls the focus from the game or the screen.

The person lets a message go in several ways. A tap on the message lets it go with the reason `'tapped'`. The action lets it go with `'action'`, and the close button with `'closed'`. A press that drags the message sideways past a third of its width swipes it away with `'swiped'`, while a shorter drag springs back. A message whose time ends leaves with `'timeout'`.

Screen readers hear every message that comes on screen, its title, its text and its action, and the tree they read holds it as an alert, followed by its action and its close button as buttons that they press, though neither takes the focus.

An unknown option raises `Unknown option "<key>".`. A wrong value raises the error of its option, such as `The property "priority" of a "message" must be "low", "normal" or "high".`, a style that no one added raises `No message style is named "<name>". Use "toast", "snackbar", "banner" or a style that the app or a plugin added.`, and a message without a title or a text raises `A message needs a "title" or a "text".`.

```lua
local ui = require('haylen.ui')

-- A short confirmation.
ui.showMessage{text = 'Progress saved', tone = 'success', indicator = 'icon', owner = self}

-- A deletion that the person may take back.
ui.showMessage{style = 'snackbar', text = 'The map was deleted.', action = 'Undo', owner = self, onAction = function()
    restoreMap()
end}

-- A chat message that opens its conversation.
ui.showMessage{style = 'banner', title = 'Ana', text = 'See you at six?', icon = 'images/ana.png', onTap = function()
    openChat('ana')
end}
```

#### ui.addMessageStyle(name, style, options)

Adds a style of messages under `name`, which the `style` of [`ui.showMessage`](#uishowmessageoptions) then names, and returns the `Connection` that removes it. The theme paints every style with its `toast` surface and the tone of each message, and the style says where its messages stack, how long they stay, how many show at once and how they round and come in. The style added last for a name answers, so a style named `'toast'` covers the built-in toast, and the one before it answers again once it leaves. A message keeps what its style said as it was shown, so a style that leaves changes no message that shows, while a new message can no longer name it. The option `owner` ends the style with its owner. A field that `style` leaves out takes the value of a toast.

| Field of `style` | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | string | `'bottom'` | Where its messages stack when they name no `position`, one of the positions of `ui.showMessage`. |
| `duration` | number | `3` | The seconds that a message without an action stays. The value `0` keeps it until something lets it go. |
| `actionDuration` | number | `3` | The seconds that a message with an action stays, which the person needs time to reach. The value `0` keeps it until something lets it go. |
| `limit` | integer | theme `toastLimit` | How many messages of the style a list shows at once. |
| `replaces` | boolean | `false` | Whether a message that waits with a higher priority replaces the one of the style and position that shows. |
| `fill` | boolean | `false` | Whether its messages take the width of a snackbar instead of fitting their text. |
| `corners` | string | `'pill'` | The corners that round its messages: `'pill'` for the theme `toastRadius`, `'control'` for the corners of controls or `'panel'` for those of panels. |
| `travel` | string | `'margin'` | How far its messages travel as they come in: `'margin'`, the margin of the stack, or `'height'`, their whole height past the edge. |

A duration below `0` raises `The message style "<name>" needs durations of zero seconds or more.`, and a table with another key raises `Unknown option "<key>".`.

```lua
local ui = require('haylen.ui')

-- The replies of a chat drop in at the top end, one at a time, and stay until the person lets them go.
ui.addMessageStyle('chat.reply', {position = 'topEnd', duration = 0, actionDuration = 0, limit = 1, replaces = true, fill = true, corners = 'panel', travel = 'height'}, {owner = self})

ui.showMessage{style = 'chat.reply', title = 'Ana', text = 'See you at six?', action = 'Reply', icon = 'images/ana.png'}
```

#### ui.messages()

Returns a list of the [`Message`](#message) objects that wait, show or leave, in the order they asked to show, so an app finds the messages it showed or counts those still on screen. A message leaves the list once it is gone.

```lua
local ui = require('haylen.ui')

for _, message in ipairs(ui.messages()) do
    if message.shown then
        message:dismiss()
    end
end
```

#### ui.setEdgeBack(value)

Chooses whether a finger that drags [from the edge](../ui/navigation.md#back-from-the-edge) goes back in every stack that does not choose for itself with its own `edgeBack`, such as the stacks of tabs and splits. The value `nil` follows the system again, which goes back this way on iPhones and iPads.

```lua
local ui = require('haylen.ui')

ui.setEdgeBack(false)
```

#### ui.setMessageArea(area)

Keeps the messages of [`ui.showMessage`](#uishowmessageoptions) inside the area of the node `id` of the mounted GUI `gui`, such as the middle that the tab bar and the player of an app leave, so a snackbar never covers them. The stacks of the messages line up with the edges of that area while its node draws and no modal presentation shows, and with the edges of the safe area otherwise. The value `nil` puts them in the safe area again, and the area ends when its GUI unmounts.

A table with another key raises `Unknown option "<key>".`, a missing GUI raises `The area of the messages names the GUI that holds its area with "gui".`, a missing id raises `The area of the messages names the node of its area with "id".`, a GUI that is not mounted raises `The GUI of a region must be mounted.` and an id that the GUI lacks raises `The GUI of the region has no node with the id "<id>".`.

```lua
local ui = require('haylen.ui')

local frame = ui.mount(ui.column{gap = 0, ui.column{id = 'middle', grow = 1}, ui.row{id = 'tabs', height = 120}}, {sharedFocus = true})
ui.setMessageArea{gui = frame, id = 'middle'}
```

#### ui.newRouter(options)

Creates the routes of the app and returns its [`Router`](#router). A route turns a link or a location, such as `music://artist/42` or `artist/42`, into the state of the navigation: the tab, the screens of its stack, the detail of a split and the presentations. The [navigation guide](../ui/navigation.md#routes-for-links) explains how routes build the state and how the router keeps it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `routes` | list | required | The routes, as the table below describes. The first route that matches a link takes it. |
| `tabs` | `NavigationTabs` | none | The tabs whose stacks the routes show in. |
| `stack` | `NavigationStack` | none | The one stack the routes show in, for an app without tabs. |
| `schemes` | list of strings | empty | The schemes of the links of the app, such as `'music'`. The host of such a link is the first segment of its path, so `music://artist/42` reads as `artist/42`. |
| `hosts` | list of strings | empty | The hosts of the web links of the app, such as `'music.example.com'`, whose path is the location, so `https://music.example.com/artist/42` reads as `artist/42`. The scheme and the host of a link match in any case. |
| `links` | boolean | `true` | Opens every link that [`linkOpened`](../core/lifecycle.md#the-whole-lifecycle) reports, the one that opened the app and those that arrive while it runs. The first router with links opens the last link that arrived before the app created it, in its first frame. |
| `restore` | boolean | `false` | Keeps the state of the navigation and builds it again when the app starts after a restart or after the system ended it in the background. |
| `owner` | table or userdata | the default owner | Closes the router when it ends. |

| Route key | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the route, unique in the router. |
| `path` | string | The segments of the location, such as `'artist/{id}'`. A segment in braces is a parameter: `{id}` reads text, and `{id:integer}`, `{price:number}` and `{on:boolean}` read their type. A segment that does not read as its type makes the route not match. |
| `query` | table | The query parameters the route reads and their types, such as `{sort = 'string', page = 'integer'}`. A link may leave them out, and the route ignores the others. Another value raises `The option "query" of "<function>" is invalid: table expected, got <type>.`. |
| `tab` | string | The tab the route shows in. Without it, the route shows in the selected tab. |
| `parent` | string | The route whose screens lie under the screen of this one, made from the parameters of this one that its own `path` and `query` declare, so the stack holds what the person would have reached by hand. |
| `detail` | boolean | Shows the screen as the detail of the [split](#uinewnavigationsplitoptions) that the screen under it holds. |
| `present` | table | Presents the screen with these [options of `ui.present`](#uipresentscreen-options) instead of showing it in a stack. |
| `screen` | function | Makes the screen from the table of the parameters. A route without it selects its tab and shows the root of the tab. |

A table with another key raises `Unknown option "<key>".`. A missing list raises `A router lists its routes in "routes", each a table with a "name" and a "path".`, a router with both tabs and a stack or neither raises `A router shows its routes in the stacks of "tabs" or in one "stack".`, a route without a name raises `Every route needs a name.`, a repeated name raises `The route "<name>" is given more than once.`, a tab the tabs lack raises `The route "<name>" shows in the tab "<tab>", which the router has no tabs with.`, a parent no route has raises `The route "<name>" names the parent "<parent>", which no route has.`, a parent that is a detail or a presentation raises `The parent of a route is a route of a stack, which "<parent>" is not.`, a circle of parents raises `The parents of the route "<name>" lead back to a route they passed.`, a parent whose path has a parameter that the path of the route lacks raises `The path of the route "<name>" lacks the parameter "<parameter>" of its parent "<parent>".`, a route with both `detail` and `present` raises `The route "<name>" shows its screen as a detail or as a presentation, not as both.`, a parameter without a name raises `The path of the route "<name>" has a parameter without a name.`, an unknown type raises `The path of the route "<name>" has a parameter of the type "<type>", which is not "string", "integer", "number" or "boolean".` and a screen that is not a function raises `The "screen" of a route is a function that returns a screen for the parameters of the route.`.

```lua
local ui = require('haylen.ui')

local router = ui.newRouter{tabs = tabs, schemes = {'music'}, hosts = {'music.example.com'}, restore = true, routes = {
    {name = 'home', path = 'home', tab = 'home'},
    {name = 'search', path = 'search', tab = 'search', query = {q = 'string'}, screen = function(parameters) return Search(parameters.q) end},
    {name = 'artist', path = 'artist/{artist:integer}', tab = 'search', screen = function(parameters) return Artist(parameters.artist) end},
    {name = 'album', path = 'artist/{artist:integer}/album/{id:integer}', parent = 'artist', screen = function(parameters) return Album(parameters.id) end},
    {name = 'player', path = 'player', present = {detents = {'large'}}, screen = function() return Player() end},
}}
router:on('unmatched', function(event)
    print('The link ' .. event.url .. ' leads nowhere.')
end)
```

#### ui.goBack()

Goes back the way the system back does, as the [navigation guide](../ui/navigation.md#the-system-back) describes, and returns whether it went back somewhere. It suits the back button of a bar.

```lua
ui.button{icon = 'icons/back.svg', accessibilityLabel = 'Back', onClick = ui.goBack}
```

#### ui.canGoBack()

Returns whether the system back goes back somewhere in the app: a stack that pops, tabs that go to the first tab, a modal presentation or a sheet above its lowest detent. While it returns `false`, the back button of Android leaves the app.

```lua
frame:set('back', {visible = ui.canGoBack()})
```

#### ui.presentations()

Returns a list of the [`Presentation`](#presentation) objects that show or leave, from the bottom up, so the last one is the presentation on top. A presentation leaves the list once it is gone.

```lua
local ui = require('haylen.ui')

local shown = ui.presentations()
local top = shown[#shown]
if top and top.dismissible then
    top:dismiss()
end
```

#### ui.screenState(screen)

Returns the state of a screen: `'created'` before it first shows, `'appearing'`, `'shown'`, `'disappearing'`, `'hidden'` while another screen covers it or its tab does not show, or `'removed'` once it left for good.

```lua
if ui.screenState(chat) == 'shown' then
    chat:markRead()
end
```

## UiCollection

A `UiCollection`, named `haylen.UiCollection` in messages, gives a [`collection`](#uicollectionproperties) its items, and scrolls, focuses and reads it. The method [`gui:collection(id)`](#guicollectionid) returns it. Indices count from 1, as Lua lists do. A target is the id of an item or its index.

Every member raises `The GUI is not mounted.` after `unmount`. Every member raises `This "haylen.UiCollection" was already released.` once `replaceChildren` removed the node. Reading a member it does not have raises `The type "haylen.UiCollection" has no member "<name>".`. Writing a read-only property raises `The type "haylen.UiCollection" has no writable property "<name>".`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'log', height = 400, types = {line = {template = ui.label{part = 'text', bind = {text = 'text'}}}}})
local log = gui:collection('log')
log:setItems({{id = 'a', text = 'The boat left the harbor.'}})
log:insert(2, {{id = 'b', text = 'The wind turned.'}})
log:scrollTo('b')
```

### collection:setItems(items)

Shows the items of the Lua list `items`. The GUI keeps the list, and the collection reads it. Every item is a table with a non-empty string `id`, unique in the list. It has a `type`, unless the collection declares only one type, and the fields that its templates bind. The collection caches the ids and the types. It reads only the fields that a cell binds, with raw table access that runs no Lua code.

A second call, with the same list changed in place or with another list, compares the items by id. So the items that stay keep their measured sizes, their selection, the focus and their cells. A call after `setPages` drops the pages and shows the list.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}, {id = 'slot2', name = 'Slot 2'}})
print(saves.count)
```

### collection:setPages(options)

Shows a list too long to build at once, which a loader gives a page at a time. The loader runs before the GUIs draw, for the pages that the view and its `cacheAhead` need. The items of a page on its way show the `placeholder` type. At most `maxPages` pages stay, so the pages farthest from the view go. A second call with the same `load` keeps the pages it loaded, and another loader starts over.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `count` | integer from 0 to 16777216 | required | The number of items. |
| `load` | function | required | The function `load(first, count)`, which returns a list of `count` items from the index `first`, or a promise of one, such as the `promise` of the task of `jobs.spawn`. |
| `pageSize` | integer, at least 1 | `50` | The items of a page. |
| `maxPages` | integer, at least 1 | `16` | The pages that stay loaded. |

An unknown option raises `Unknown option "<key>".`. A missing count raises `The option "count" is required.`, and a count out of range `The option "count" must be from 0 to 16777216.`. A page size or a page limit below 1 raises `The option "pageSize" must be at least 1.`, or the same for `maxPages`. A `load` that is not a function raises `The option "load" must be a function.`.

A page whose promise rejects, such as one whose server did not answer, leaves its items on the `placeholder` type, sends the event `fail` and loads again while the view needs it: after `1` second, and after a pause twice as long for each failure in a row, up to `30` seconds. A loader that raises an error or answers with something else stops the app, like an error inside a binder:

- `The page loader of the collection "<id>" must return a list of items or a promise of one.`
- `The page loader of the collection "<id>" returned <count> items for a page of <length>.`

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'log', grow = 1, types = {line = {template = ui.label{part = 'text', bind = {text = 'text'}}}}})
gui:collection('log'):setPages{count = 5000, pageSize = 200, maxPages = 8, load = function(first, count)
    local page = {}
    for index = first, first + count - 1 do
        page[#page + 1] = {id = 'line-' .. index, text = 'Line ' .. index}
    end
    return page
end}
```

### collection:insert(index, items)

Inserts the items of the list `items` into the list of the collection at `index`, from 1 to the count plus 1, and shows them. The collection arranges its lines again only from the first item that changes, so appending a page to a long list costs the items of the page.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}})
saves:insert(1, {{id = 'auto', name = 'Autosave'}})
saves:insert(saves.count + 1, {{id = 'slot2', name = 'Slot 2'}, {id = 'slot3', name = 'Slot 3'}})
```

### collection:remove(index, count)

Removes `count` items from `index`. The `count` is `1` by default. A count below 1 raises `bad argument #2 to 'remove' (the count must be at least 1)`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}, {id = 'slot2', name = 'Slot 2'}, {id = 'slot3', name = 'Slot 3'}})
saves:remove(2)
saves:remove(1, saves.count)
```

### collection:move(from, to)

Moves one item from the index `from` to the index `to`. A move to the same index does nothing.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}, {id = 'slot2', name = 'Slot 2'}})
saves:move(2, 1)
```

### collection:replace(index, item)

Puts another item table at `index`. The cell stays when the id stays. An item with another id takes the place of the one before, such as a sent message that gets its id from the server: the row stays where it is and keeps the focus, while a press or a drag on it ends and its selection goes.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}})
saves:replace(1, {id = 'slot1', name = 'Slot 1, day 12'})
```

### collection:reload(target)

Binds again the items whose fields the app changed in place. The `target` is a target or a list of targets. It rebinds only those items and keeps their lines while their type stays.

```lua
local ui = require('haylen.ui')

local items = {{id = 'wood', name = 'Wood', count = 3}, {id = 'stone', name = 'Stone', count = 1}}
local gui = ui.mount(ui.collection{id = 'bag', height = 600, types = {entry = {template = ui.row{
    ui.label{part = 'name', bind = {text = 'name'}, grow = 1},
    ui.badge{part = 'count', bind = {text = 'count'}},
}}}})
local bag = gui:collection('bag')
bag:setItems(items)

items[1].count = 4
bag:reload('wood')
items[2].count = 2
bag:reload({2})
```

### collection:setBinder(type, binder)

Registers `binder(cell, item, index)` for the type `type`. It runs for every cell of the type that receives an item, after its bindings, with a [`UiCell`](#uicell), the item table and its index. It fills in what a binding cannot express with `cell:set`. The value `nil` removes it. An unknown type raises `The collection "<id>" has no type named "<type>".`.

An item that a jump brings into view without a cell, such as a drag of the scroll bar, gets one while the GUI draws, with its bindings and its binder, so it shows whole in the same frame.

```lua
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'scores', height = 600, types = {score = {template = ui.row{
    ui.label{part = 'name', bind = {text = 'name'}, grow = 1},
    ui.label{part = 'points', text = '', font = 'heading'},
}}}})
local scores = gui:collection('scores')

-- The binder writes what a binding cannot, and the best score of the list pulses while it shows.
scores:setBinder('score', function(cell, item, index)
    cell:set('points', {text = item.points .. ' points', color = index == 1 and 'warningText' or 'text'})
    if index == 1 then
        tween.to(cell:transform('points'), 0.4, {opacity = 0.5}, {repeatCount = -1, loopMode = 'pingPong'})
    end
end)
scores:setItems({{id = 'ana', name = 'Ana', points = 1200}, {id = 'leo', name = 'Leo', points = 950}})
```

### collection:scrollTo(target, options)

Scrolls to an item. It keeps aiming every frame while the items on the way are measured, so it lands on the item even when the sizes change.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `align` | string | `'nearest'` | The value `'nearest'` scrolls the least that shows the whole item, and nothing when it already shows. The values `'start'`, `'center'` and `'end'` align that part of the item with that part of the view, where the start of the view lies after the sticky item that covers it. |
| `offset` | number | `0` | How far inside the aligned edge the item stays. |
| `animated` | boolean | `true` | Follows the item with a spring, and jumps close to a far item first. |

An unknown option raises `Unknown option "<key>".`, and another alignment raises `The option "align" must be "nearest", "start", "center" or "end".`.

```lua
local ui = require('haylen.ui')

local items = {}
for index = 1, 500 do
    items[index] = {id = 'item-' .. index, name = 'Item ' .. index}
end
local gui = ui.mount(ui.collection{id = 'items', height = 600, types = {item = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local list = gui:collection('items')
list:setItems(items)
list:scrollTo(250, {align = 'center'})
list:scrollTo('item-400', {align = 'start', offset = 16, animated = false})
```

### collection:scrollBy(distance, options)

Scrolls by a distance in design units, forward with a positive one. The option `animated` is `true` by default. An unknown option raises `Unknown option "<key>".`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'news', height = 600, types = {post = {template = ui.label{part = 'title', bind = {text = 'title'}}}}})
local news = gui:collection('news')
news:setItems({{id = 'a', title = 'The tide is high'}, {id = 'b', title = 'A ship was seen'}})
news:scrollBy(300)
news:scrollBy(-300, {animated = false})
```

### collection:focus(target)

Gives the focus to an item, and scrolls it into view with the `focusAlign` of the collection.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'levels', height = 600, types = {level = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local levels = gui:collection('levels')
levels:setItems({{id = 'beach', name = 'Beach'}, {id = 'cave', name = 'Cave'}})
levels:focus('cave')
```

### collection:indexOf(id)

Returns the index of the item with the id, or `nil`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'levels', height = 600, types = {level = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local levels = gui:collection('levels')
levels:setItems({{id = 'beach', name = 'Beach'}, {id = 'cave', name = 'Cave'}})
print(levels:indexOf('cave'))
```

### collection:cellOf(target)

Returns the [`UiCell`](#uicell) that shows the item, or `nil` while the item has no cell.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'levels', height = 600, types = {level = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local levels = gui:collection('levels')
levels:setItems({{id = 'beach', name = 'Beach'}, {id = 'cave', name = 'Cave'}})

scene.push({
    update = function(self, dt)
        local cell = levels:cellOf('cave')
        if cell then
            cell:set('name', {color = 'warningText'})
        end
    end,
})
```

### collection:visibleRange()

Returns the indices of the first and the last item in view, or `nil` before the collection drew items.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local items = {}
for index = 1, 100 do
    items[index] = {id = 'item-' .. index, name = 'Item ' .. index}
end
local gui = ui.mount(ui.collection{id = 'items', height = 600, types = {item = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local list = gui:collection('items')
list:setItems(items)

scene.push({
    update = function(self, dt)
        local first, last = list:visibleRange()
        if first then
            print('Showing ' .. first .. ' to ' .. last .. '.')
        end
    end,
})
```

### collection:save()

Returns where the collection is, so that `restore` brings it back later. The table holds up to three fields. The field `item` is the id of the first item in view, and `distance` is how far its start lies from the start of the view. The field `focused` is the item that has the focus. Before the first draw, or once every item in view left, the table has no `item`, and without a focused item it has no `focused`. It keeps a place by item rather than by offset.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'items', height = 600, types = {item = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local list = gui:collection('items')
list:setItems({{id = 'a', name = 'First'}, {id = 'b', name = 'Second'}})
local saved = list:save()
print(saved.item, saved.distance, saved.focused)
```

### collection:restore(state)

Brings the saved item back to its saved distance, and gives the focus back to the saved item. It does so for the items that still exist, whatever happened to the other items meanwhile. An unknown key raises `Unknown option "<key>".`.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Inventory = {}
Inventory.__index = Inventory

function Inventory:enter()
    self.items = {}
    for index = 1, 500 do
        self.items[index] = {id = 'item-' .. index, name = 'Item ' .. index, count = index % 9 + 1}
    end
    self.gui = ui.mount(ui.column{padding = 24, gap = 16,
        ui.row{gap = 12,
            ui.button{text = 'Add', onClick = function() self.list:insert(1, {{id = 'new-' .. #self.items, name = 'New item', count = 1}}) end},
            ui.button{text = 'Go to 250', onClick = function() self.list:scrollTo(250, {align = 'center'}) end},
        },
        ui.collection{id = 'items', grow = 1, selection = 'single', types = {item = {template = ui.row{gap = 16,
            ui.label{part = 'name', bind = {text = 'name'}, grow = 1},
            ui.badge{part = 'count', bind = {text = 'count'}},
        }}}, onSelect = function(event) print('Picked ' .. event.item .. '.') end},
    }, {owner = self})
    self.list = self.gui:collection('items')
    self.list:setItems(self.items)
    if self.saved then
        self.list:restore(self.saved)
    end
end

function Inventory:exit()
    self.saved = self.list:save()
end

scene.push(setmetatable({}, Inventory))
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `count` | integer | read | The number of items. |
| `scrollOffset` | number | read and write | The offset of the view from the start of the content, in design units. Writing it jumps there. |
| `contentLength` | number | read | The length of the content along the axis. It counts the estimated length of the items not measured yet. |
| `viewportLength` | number | read | The length of the view along the axis. |
| `focusedItem` | string | read | The id of the item that has the focus, or `nil`. |
| `selected` | list of strings | read | The ids of the selected items, in item order. |

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'items', height = 600, selection = 'multiple', selected = {'b'}, types = {item = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local list = gui:collection('items')
list:setItems({{id = 'a', name = 'First'}, {id = 'b', name = 'Second'}})
list.scrollOffset = 0
print(list.count, list.contentLength, list.viewportLength, list.focusedItem, #list.selected)
```

### Errors

The methods raise these errors besides the ones each method lists:

- `The item at index <index> of the collection "<id>" needs a non-empty string id.` and `The item at index <index> of the collection "<id>" must be a table.`
- `The items of the collection "<id>" use the id "<item>" more than once.`
- `The item "<item>" of the collection "<id>" has the type "<type>", which the collection does not declare.`, `The item "<item>" of the collection "<id>" needs a type, because the collection declares several.` and `The type of the item "<item>" of the collection "<id>" must be a string.`
- `The collection "<id>" has no item with the id "<item>".` and `The index <index> is outside the items of the collection "<id>", which holds <count>.`
- `The collection "<id>" pages its items, so it changes them with "setPages".`, for `insert`, `remove`, `move`, `replace` and `reload` of a paged collection.
- `The collection "<id>" has no list of items. Give it one with "setItems".`, for the same methods before `setItems`.
- `The collection "<id>" cannot change its items while it binds cells or loads them.`, for a change of the items from a binder or a page loader.
- `The GUI cannot replace nodes or unmount while it draws, its collections bind cells or its composite nodes make their children.`, for `replaceChildren` and `unmount` inside a binder or the functions `build` and `paint` of a component kind, which stops the app.
- `The scroll offset of the collection "<id>" must be a finite number.`, `The distance to scroll of the collection "<id>" must be a finite number.`, `The offset of a scroll to an item of the collection "<id>" must be a finite number.` and `The distance of a saved state of the collection "<id>" must be a finite number.`, for a NaN or an infinite number given to `scrollOffset`, `scrollBy`, the option `offset` of `scrollTo` and the field `distance` of `restoreState`.
- `The types of a collection are named by strings, not by a <type>.` and `The fields of the collection type "<type>" are named by strings, not by a <type>.`, for a table of `types` with a key that is not a string.

## UiCell

A `UiCell`, named `haylen.UiCell` in messages, is a cell of a collection while it shows one item. A binder receives it, and [`collection:cellOf`](#collectioncelloftarget) returns it. Once the cell shows another item, `bound` is `false`, and every other member raises `This cell no longer shows the item "<item>".`.

### cell:set(part, properties)

Changes properties of the part `part` of this cell, checked like [`gui:set`](#guisetid-properties). The part takes its template values again before the cell shows another item. An unknown part raises `The template of the type "<type>" has no part named "<part>".`. A `set` with `kind`, `id`, `children`, `part` or `bind` raises `The "set" method of a cell changes properties only, so it takes an object without "kind", "id", "children", "part" or "bind".`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'scores', height = 600, types = {score = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local scores = gui:collection('scores')
scores:setBinder('score', function(cell, item)
    cell:set('name', {color = item.best and 'warningText' or 'text'})
end)
scores:setItems({{id = 'ana', name = 'Ana', best = true}, {id = 'leo', name = 'Leo'}})
```

### cell:transform(part)

Returns the [`UiTransform`](#uitransform) of the part `part`. A new transform replaces it before the cell shows another item, so a tween on it stops with the item.

```lua
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'news', height = 600, types = {post = {template = ui.label{part = 'title', bind = {text = 'title'}}}}})
local news = gui:collection('news')
news:setBinder('post', function(cell, item)
    if item.fresh then
        tween.to(cell:transform('title'), 0.5, {opacity = 0.4}, {repeatCount = -1, loopMode = 'pingPong'})
    end
end)
news:setItems({{id = 'a', title = 'A ship was seen', fresh = true}})
```

### cell:command(part, name, arguments)

Sends a [command](#guicommandid-name-arguments) to the part `part`, the way `gui:command` sends one to a node. For example, `'open'` opens a `contextMenu` of the cell, whose `select` then arrives on the collection with `part` and `cell`. A command that the part does not answer raises the error of `gui:command`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.contextMenu{part = 'menu',
    items = {{id = 'delete', text = 'Delete'}},
    ui.label{part = 'name', bind = {text = 'name'}},
}}}, onSelect = function(event)
    print(event.item .. ' on ' .. event.cell.item .. '.')
end})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}})
saves:setBinder('save', function(cell, item)
    if item.ask then
        cell:command('menu', 'open')
    end
end)
```

### cell:bounds(part)

Returns where the cell drew in the last frame, or where its part `part` drew when given. The result is a table with `x`, `y`, `width` and `height`, in the design coordinates of screen canvases, like `gui:bounds`. It is `nil` when the cell did not draw then, such as a cell bound ahead of the view. An app draws into a cell with it, such as a route under a row on a screen canvas.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'routes', height = 600, types = {route = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local routes = gui:collection('routes')
routes:setItems({{id = 'north', name = 'North shore'}})

scene.push({
    render = function(self)
        local cell = routes:cellOf('north')
        local area = cell and cell:bounds('name')
        if area then
            graphics2d.beginScreen()
            graphics2d.drawRect({area.x, area.y + area.height - 4, area.width, 4}, '#FF3DBE7A')
        end
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `item` | string | read | The id of the item the cell shows. |
| `index` | integer | read | The index of that item. |
| `type` | string | read | The type of that item. |
| `bound` | boolean | read | `true` while the cell shows the item it was handed out for. |

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'levels', height = 600, types = {level = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local levels = gui:collection('levels')
levels:setBinder('level', function(cell, item, index)
    print(cell.item, cell.index, cell.type, cell.bound)
end)
levels:setItems({{id = 'beach', name = 'Beach'}})
```

## NavigationStack

A `NavigationStack`, named `haylen.NavigationStack` in messages, holds the screens of one area. Every change plays its transition inside the area, and a change that starts while another one plays finishes the other one at once. A screen that the stack holds sets its field `stack`.

### stack:push(screen, transition)

Puts a screen on top. A screen that another stack or a presentation holds raises `The screen already shows in another navigation stack or in a presentation.`, and a screen that the stack holds already raises `A navigation stack holds each screen once.`.

```lua
stack:push(Profile(person))
stack:push(Player(), {effect = 'rise', duration = 0.34})
```

### stack:pop(transition)

Takes the top screen away for good and shows the screen under it. A stack with one screen or none stays as it is.

```lua
stack:pop()
```

### stack:popTo(screen, transition)

Takes away every screen above a screen of the stack. A screen that the stack does not hold raises `The navigation stack does not hold the screen to pop to.`.

```lua
stack:popTo(album)
```

### stack:popToRoot(transition)

Keeps only the first screen.

```lua
stack:popToRoot()
```

### stack:replace(screen, transition)

Puts a screen in the place of the top screen, such as the next step of a form.

```lua
stack:replace(Caption(picture))
```

### stack:replaceAll(screens, transition)

Replaces the whole list of screens, from the root to the top, as a deep link does. The change goes back when the new top screen was in the stack, and forward otherwise. Only the top screen builds its GUI.

```lua
stack:replaceAll({Inbox(), Chat(person)}, {effect = 'none'})
```

### stack:close()

Removes every screen at once, from the top down, and the stack takes no changes anymore. A change of a closed stack raises `The navigation stack is closed.`.

```lua
stack:close()
```

### stack:on(event, listener, options)

Listens to the event `'change'`, which tells of every change of the list of screens with the table `{stack, top, size}`, and returns a [`Connection`](signal.md#connection). The option `owner` ends the listener with its owner, like every listener of [`haylen.events`](events.md#owners). The listeners end when the stack closes. The root that `ui.newNavigationStack` shows is there before anyone listens, so it tells of no change. Any other event raises `A navigation stack has no event "<event>". Its only event is "change".`.

```lua
stack:on('change', function(event)
    frame:set('back', {visible = event.size > 1})
end, {owner = self})
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `screens` | list | The screens from the root to the top. Read only. |
| `top` | screen | The top screen, or `nil`. Read only. |
| `size` | integer | The count of screens. Read only. |
| `canGoBack` | boolean | Whether a screen lies under the top one. Read only. |
| `transitioning` | boolean | Whether a change plays. Read only. |
| `shown` | boolean | Whether the stack shows. A hidden stack keeps its screens and draws nothing. |
| `edgeBack` | boolean or `nil` | Whether a finger from the edge goes back in this stack, or `nil` for the choice of [`ui.setEdgeBack`](#uisetedgebackvalue). |
| `closed` | boolean | Whether the stack closed. Read only. |

```lua
if stack.canGoBack then
    stack:pop()
end
```

## NavigationTabs

A `NavigationTabs`, named `haylen.NavigationTabs` in messages, holds a stack for every tab.

### tabs:select(id)

Shows the stack of a tab and hides the stack that showed, or pops the stack of the tab that shows to its root. An id that no tab has raises `There is no navigation tab with the id "<id>".`.

```lua
tabs:select('library')
```

### tabs:stack(id)

Returns the [`NavigationStack`](#navigationstack) of a tab, which makes its root screen the first time it is asked for.

```lua
tabs:stack('home'):push(Artist(artist))
```

### tabs:close()

Closes the stack of every tab, and the tabs take no changes anymore. A change of closed tabs raises `The navigation tabs are closed.`.

```lua
tabs:close()
```

### tabs:on(event, listener, options)

Listens to the event `'change'`, which tells of another tab that shows with the table `{selected, previous}`, and returns a [`Connection`](signal.md#connection). The option `owner` ends the listener with its owner, like every listener of [`haylen.events`](events.md#owners). The listeners end when the tabs close. Any other event raises `A set of navigation tabs has no event "<event>". Its only event is "change".`.

```lua
tabs:on('change', function(event)
    frame:set('tab-' .. event.previous, {iconColor = 'textMuted'})
    frame:set('tab-' .. event.selected, {iconColor = 'accent'})
end, {owner = self})
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `selected` | string | The id of the selected tab. Read only. |
| `current` | `NavigationStack` | The stack of the selected tab, or `nil` once the tabs closed. Read only. |
| `closed` | boolean | Whether the tabs closed. Read only. |

```lua
tabs.current:push(Search(query))
```

## NavigationSplit

A `NavigationSplit`, named `haylen.NavigationSplit` in messages, holds a list and its detail.

### split:showDetail(screen, transition)

Shows a screen as the detail in place of the detail screens: at once in the detail area unless a transition is given, or collapsed on top of the list with a slide.

```lua
split:showDetail(Chat(person))
```

### split:clearDetail(transition)

Takes every detail screen away and shows the list, or the placeholder in the detail area.

```lua
split:clearDetail()
```

### split:close()

Closes both stacks, and the split takes no changes anymore. A change of a closed split raises `The navigation split is closed.`.

```lua
split:close()
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `collapsed` | boolean | Whether the detail screens work on top of the list. Setting it moves the detail screens with their GUIs and their state. |
| `hasDetail` | boolean | Whether a detail screen shows, other than the placeholder. Read only. |
| `primary` | `NavigationStack` | The stack of the list, which also holds the detail screens while the split is collapsed. Read only. |
| `detail` | `NavigationStack` | The stack of the detail area. Read only. |
| `closed` | boolean | Whether the split closed. Read only. |

```lua
split.collapsed = viewport.safeRect().width < 900
```

## Presentation

A `Presentation`, named `haylen.Presentation` in messages, shows a screen over everything. Its screen sets its field `presentation`.

### presentation:dismiss(options)

Plays the transition back and removes the screen once the presentation left. The table `options` is optional: `result` is the value that whoever presented it receives, which JSON holds, and `transition` is the [transition](#transitions) of the dismissal. A presentation that is still arriving goes back from where it shows, and one that has not shown yet leaves unseen. A presentation that leaves already stays as it is. A result that JSON cannot hold raises the errors of the [JSON values of `haylen.storage`](storage.md#json-values), and a table with another key raises `Unknown option "<key>".`.

```lua
-- A picker hands what the person picked to whoever presented it.
function Picker:pick(color)
    self.presentation:dismiss({result = {color = color}})
end
```

### presentation:on(event, listener, options)

Listens to the event `'detentChange'`, which tells that a sheet rests at another detent with the table `{presentation, detent}`, and returns a [`Connection`](signal.md#connection). The option `owner` ends the listener with its owner, like every listener of [`haylen.events`](events.md#owners). The listeners end once the presentation left, which `result` and `onDismiss` tell. Any other event raises `A presentation has no event "<event>". Its only event is "detentChange".`.

```lua
queue:on('detentChange', function(event)
    queue.screen:showMore(event.detent == 2)
end, {owner = queue.screen})
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `screen` | screen | The presented screen. Read only. |
| `style` | string | The name of the style it was presented with, such as `'sheet'`, `'fullScreen'`, `'dialog'`, `'drawer'`, `'popover'` or a style of [`ui.addPresentationStyle`](#uiaddpresentationstylename-style-options). Read only. |
| `dismissible` | boolean | Whether the person dismisses it. Read only. |
| `modal` | boolean | Whether it takes the input of the GUIs under it. Read only. |
| `dismissed` | boolean | Whether the presentation leaves or left. Read only. |
| `detent` | integer | The place in `detents` of the detent a sheet rests at. Setting it glides the sheet there, and a card on a wide screen stays where it is and rests there once the screen is compact. A place out of the list raises `A sheet rests at the place of one of its detents, from 1 to <count>.`. |
| `result` | promise | A promise that resolves with the result once the presentation left, or with `nil` when the person dismissed it, for `await` in a coroutine. It rejects with the code `cancelled` when the presentation left because its `owner` ended. The same promise every time. Read only. |

```lua
local async = require('async')
local ui = require('haylen.ui')

async.spawn(function()
    local picked = ui.present(Picker(), {detents = {'fit'}}).result:await()
    if picked then
        applyColor(picked.color)
    end
end)

queue.detent = 2
```

## Message

A `Message`, named `haylen.Message` in messages, is a toast, a snackbar or a banner that [`ui.showMessage`](#uishowmessageoptions) showed.

### message:update(options)

Changes what the message says and how it looks with the options `title`, `text`, `icon`, `action`, `tone`, `variant`, `indicator`, `progress`, `closable` and `duration` of [`ui.showMessage`](#uishowmessageoptions), such as the progress of an upload. A `duration` starts its time again. The other options of `ui.showMessage` raise `Unknown option "<key>".`, and wrong values raise the errors of `ui.showMessage`.

```lua
local ui = require('haylen.ui')

local upload = ui.showMessage{text = 'Uploading the save', indicator = 'progress', duration = 0}
upload:update{progress = 0.5}
upload:update{text = 'Save uploaded', tone = 'success', indicator = 'icon', duration = 2}
```

### message:dismiss()

Lets the message go with the reason `'dismissed'`. A message that shows leaves the screen, and a message that waits leaves the queue at once. A message that leaves already stays as it is.

```lua
local ui = require('haylen.ui')

local syncing = ui.showMessage{text = 'Syncing your library', indicator = 'busy', duration = 0}
library.sync():await()
syncing:dismiss()
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `style` | string | The name of its style, such as `'toast'`, `'snackbar'`, `'banner'` or a style of [`ui.addMessageStyle`](#uiaddmessagestylename-style-options). Read only. |
| `shown` | boolean | Whether the message came on screen, which stays `true` once it left. Read only. |
| `dismissed` | boolean | Whether the message leaves or left. Read only. |
| `result` | promise | A promise that resolves with the reason once the message left, for `await` in a coroutine. It rejects with the code `cancelled` when the message left because its `owner` ended. The same promise every time. Read only. |

| Reason | Why the message left |
| --- | --- |
| `'timeout'` | Its time ended. |
| `'tapped'` | The person tapped it. |
| `'closed'` | The person pressed its close button. |
| `'swiped'` | The person swiped it away. |
| `'action'` | The person pressed its action. |
| `'dismissed'` | The app dismissed it. |
| `'replaced'` | A message of its style and position with a higher priority took its place. |
| `'owner'` | Its owner ended, which rejects `result` with the code `cancelled` and tells no handler of that owner. |

```lua
local async = require('async')
local ui = require('haylen.ui')

async.spawn(function()
    local reason = ui.showMessage{style = 'snackbar', text = 'Photo deleted.', action = 'Undo'}.result:await()
    if reason ~= 'action' then
        deleteForGood()
    end
end)
```

## Router

A `Router`, named `haylen.Router` in messages, turns links and locations into the state of the navigation.

### router:open(link, transition)

Builds the state that a link or a location opens, the way a link that opens the app does: the modal presentations leave, the tab of the route shows, its stack holds the root of the tab, the screens of the parents of the route and the screen of the route, and a route with `detail` or `present` shows its screen there over the screens of its parents. A link that no route matches raises `No route matches the link "<link>".`, and a query parameter whose text is not of its type raises `The query parameter "<name>" of the link "<link>" must be of the type "<type>".`.

```lua
router:open('music://artist/42/album/7')
```

### router:push(location, transition)

Shows the screen of a location in the flow that shows: pushed on the stack of the selected tab, as a detail or presented, without the screens of its parents. It suits a button that goes deeper. A route without a screen shows the root of its tab. A location that no route matches raises `No route matches the link "<location>".`.

```lua
ui.button{text = 'Open the album', onClick = function() router:push('album/' .. album.id) end}
```

### router:match(link)

Returns the name of the route that a link or a location matches and the table of its parameters, or `nil` when none matches.

```lua
local name, parameters = router:match('artist/42')
```

### router:location(screen)

Returns the location the router showed a screen for, or `nil` for a screen it did not show, such as the location to share.

```lua
local link = 'https://music.example.com/' .. router:location(screen)
```

### router:save()

Returns the state of the navigation as a table: the selected tab, the locations of the screens of every stack, of the details and of the presentations that the router showed. Screens that the app showed without the router stay out of it.

```lua
local state = router:save()
```

### router:restore(state)

Builds again the state that `save` returned. A location that no route matches or reads anymore, such as after an update of the app that changed the type of a query parameter, is left out with a warning in the log. A state that is not a table raises `The state of a router is an object that "save" returned.`.

```lua
router:restore(state)
```

### router:on(event, listener, options)

Listens to the event `'unmatched'`, which tells of a link that no route matches with the table `{url}`, while the router also logs it as an error, and returns a [`Connection`](signal.md#connection). The option `owner` ends the listener with its owner, like every listener of [`haylen.events`](events.md#owners). The listeners end when the router closes. A link that opened the app opens in the first frame of the router, so a listener added right after `ui.newRouter` hears it. Any other event raises `A router has no event "<event>". Its only event is "unmatched".`.

```lua
router:on('unmatched', function(event)
    ui.showMessage{text = 'This link leads nowhere: ' .. event.url}
end, {owner = self})
```

### router:dropWaitingLink()

Drops the link that [waits for a screen with unsaved work](../ui/navigation.md#unsaved-work), so the navigation stays as it is. Without a waiting link it does nothing.

```lua
router:dropWaitingLink()
```

### router:close()

Stops opening links and keeping the state, and removes the screens that its routes presented at once, so none stays over the next scene once the `owner` of the router ended. The screens in its tabs, its stack and its splits stay until those close. A change of a closed router raises `The router is closed.`. A router whose tabs or stack closed opens no more links either, and leaves them to the routers that still show.

```lua
router:close()
```

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `closed` | boolean | Whether the router closed. Read only. |
| `waitingLink` | string or `nil` | The link that waits for a screen that kept its place in its `back` hook, which opens once that screen left. Read only. |

```lua
if not router.closed then
    router:open(link)
end
```

## Gui

A `Gui`, named `haylen.Gui` in messages, is the mounted tree that [`ui.mount`](#uimounttree-options) returns. Its methods find nodes by id. Reading a member it does not have raises `The type "haylen.Gui" has no member "<name>".`. Writing a read-only property raises `The type "haylen.Gui" has no writable property "<name>".`.

### gui:set(id, properties)

Changes the given properties of the node `id` and leaves the others as they are. The engine checks the merged properties before it changes anything, so an invalid value leaves the node and its handlers untouched. The `onX` keys add or replace [handlers](#events-and-handlers) of the node once the properties are accepted. Values that the player changed, such as typed text, a checked box or a selected item, stay as they are, unless `properties` sets that same property.

These errors can happen:

- `The GUI is not mounted.` after `unmount`.
- `The GUI has no node with the id "<id>".` for an unknown id.
- `The "set" method of a GUI changes properties only, so it takes an object without "kind", "id" or "children".` when `properties` holds `kind`, `id` or `children`.
- The property errors of the kind, such as `The property "min" of a "slider" must be smaller than "max".` or `The property "colour" of a "slider" does not exist.`.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.column{
    ui.label{id = 'day', text = 'Day 1'},
    ui.button{id = 'sleep', text = 'Sleep'},
})

local day = 1
hud:set('sleep', {onClick = function()
    day = day + 1
    hud:set('day', {text = 'Day ' .. day})
end})
```

### gui:setStyle(id, style)

Replaces the [style](#styles) of the node `id`, as setting its property `style` does, and `nil` gives the node back the look of its theme, its variant and its classes. A color repaints the node, while a value that takes room lays it out again. It raises `The GUI has no node with the id "<id>".` for an unknown id and the errors of [styles](#styles), such as `The property "style.track" of a "button" names no part of a "button", whose parts are "focusRing", "icon" and "label".`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.card{id = 'note', ui.label{text = 'Saved'}})
gui:setStyle('note', {elevation = 2, padding = {16, 24}, hovered = {elevation = 3}})
```

### gui:replaceChildren(id, children)

Replaces every child of the node `id` with the nodes of the list `children`. An empty list removes them all. The ids of the new nodes are checked before anything changes, so a failed replace leaves the GUI and its handlers as they were. Once the new children are in place, the handlers of the removed nodes go. A new node that reuses the id of a removed one gets only the handlers of its own table. A new node keeps the state of the node it replaces, such as the focus, the text being edited with its keyboard, a press in progress and the place of a scroll, when it has the same `id`, or, without an id of the app, the same kind in the same place among the children. The new children draw in the frame they arrive in. The [UI guide](../ui/ui.md#screens-that-change) explains how to build screens that change.

These errors can happen:

- `The GUI is not mounted.` after `unmount`.
- `The GUI has no node with the id "<id>".` for an unknown id.
- `The component kind "<kind>" takes at most <count> children.` when the node cannot hold that many children.
- `The UI id "<id>" is used more than once.` when a new id is already in use outside the replaced children.
- `A GUI is limited to 64 levels and 20000 nodes.` when the GUI would grow past its limits.

```lua
local ui = require('haylen.ui')

local shop = ui.mount(ui.column{id = 'items'})

local function showItems(names)
    local rows = {}
    for _, name in ipairs(names) do
        rows[#rows + 1] = ui.button{id = 'buy-' .. name:lower(), text = name, onClick = function()
            print('Bought ' .. name .. '.')
        end}
    end
    shop:replaceChildren('items', rows)
end

showItems({'Axe', 'Rope', 'Lantern'})
```

### gui:get(id)

Returns a copy of the current properties of the node `id`, with what every `set` and the player changed, such as typed text or a checked box, without `kind`, `id`, `children` and handlers. It returns `nil` for an unknown id.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.label{id = 'gold', text = 10})
print(hud:get('gold').text)
```

### gui:has(id)

Returns `true` when the GUI holds a node with that id.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.column{ui.label{id = 'hint', text = 'Tap to start'}})
if hud:has('hint') then
    hud:set('hint', {visible = false})
end
```

### gui:bounds(id)

Returns the rectangle where the node was last drawn, as a `haylen.Rect2D` with `x`, `y`, `width` and `height`, in the design coordinates of screen canvases. A `window` or `dialog` reports the frame it drew, which follows a window that the player drags. It returns `nil` for an unknown id, and for a node that has not drawn yet. That is the case until the GUI has drawn once, and for a window or dialog that is closed.

The rectangle agrees with `viewport.visibleRect` and `viewport.safeRect` in every update of a scene. When the window, its safe area, its density, the scale of the UI, the text scale, the theme or the language changes, the GUIs that show lay out again before the scenes update. So in that same frame the node already reports where it draws next, and a node that gets no place in the new layout returns `nil`. The GUIs of a [surface](#surface) do the same when the surface changes its size.

Some places follow only once the frame draws:

- A listener of the change itself, such as one of `windowResized`, runs before the GUIs lay out, so it reads the rectangle of the last frame. What it sets on a GUI is already in the new layout.
- What the app changes on a GUI while its scenes update shows in the bounds of the next frame.
- The cells of a collection find their places as they draw, so [`cell:bounds`](#cellboundspart) answers for the last frame. The bounds of the collection itself agree, so an app that draws into cells clips to them.
- An area that scrolls corrects its offset as it draws, such as a list that the new size shows to its end.
- A GUI that rises above the on-screen keyboard trails it by one frame while the keyboard glides, and an anchored GUI follows its anchor as it draws.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local hud = ui.mount(ui.button{id = 'map', text = 'Map'}, {placement = 'screen'})

scene.push({
    update = function(self, dt)
        local area = hud:bounds('map')
        if area then
            self.pointerTarget = {x = area.x + area.width / 2, y = area.y + area.height / 2}
        end
    end,
})
```

### gui:measure(width)

Returns the size that the root of the GUI measures at a width, as a `haylen.Vec2` in design units, such as the height that a card of text needs in a column of that width. A width that is not a positive number raises `A GUI measures at a width that is a positive number.`.

```lua
local ui = require('haylen.ui')

local note = ui.mount(ui.label{text = 'A long note that wraps at the width of its column.'}, {placement = 'screen'})
local size = note:measure(320)
print(size.y)
```

### gui:hitTest(x, y)

Returns the topmost node at a point in the design coordinates of screen canvases, like `gui:bounds`, as the GUI drew it in its last frame, or `nil` where every node lets the point through. The node is a table with its `id` and its `kind`. Controls take the point, cards, panels, scroll areas, lists, dialogs and windows block it over their whole box, and the empty space of columns, rows and stacks lets it through, as [hit testing](../ui/pointer.md#hit-testing) explains. A node inside a cell of a collection answers as the collection.

```lua
local input = require('haylen.input')
local ui = require('haylen.ui')

local hud = ui.mount(ui.row{ui.button{id = 'map', text = 'Map'}}, {placement = 'screen'})

local x, y = input.mousePosition()
local node = hud:hitTest(x, y)
if node then
    print('The pointer is over ' .. node.id .. ', a ' .. node.kind .. '.')
end
```

### gui:states(id)

Returns the states of the node as it last drew, as a table whose keys are the names of the states that hold, each `true`. The states are `hovered`, `pressed`, `focused`, `focusVisible`, `focusWithin`, `selected`, `checked`, `indeterminate`, `expanded`, `disabled`, `readOnly`, `invalid`, `editing`, `empty`, `dragging`, `dropTarget` and `loading`. The pointer, the focus and the kind of the node set them while the node draws, so a node that has not drawn yet has none. An unknown id raises `The GUI has no node with the id "<id>".`.

```lua
local ui = require('haylen.ui')

local form = ui.mount(ui.column{ui.checkbox{id = 'remember', text = 'Remember me', checked = true}})

local states = form:states('remember')
if states.checked and states.focused then
    print('The person is on the checked box.')
end
```

### gui:inspect()

Returns the nodes of the GUI in the order of its tree, each a table with these fields:

| Field | Description |
| --- | --- |
| `depth` | How deep the node lies, `0` for the root. |
| `kind` and `id` | The kind and the id of the node, `nil` for a node without an id. |
| `bounds` | Where the node last drew, as a `haylen.Rect2D`. |
| `clip` | The part of the screen where the node showed, as a `haylen.Rect2D`, only for a frame drawn while [the inspector](#uisetinspectinginspecting) was on. |
| `constraints` | The room of the last measure that the node worked out, with `width` and `height`, each with its `mode`, `exactly`, `atMost` or `unbounded`, its `min` and its `max`, which an `unbounded` axis leaves out. |
| `measured` | The size of that measure, with its `width` and `height`. |
| `margin` and `padding` | The sides of the margin and of the padding, with `left`, `top`, `right` and `bottom`, which follow the direction of the UI. |
| `states` | The states of the node, as in [`gui:states`](#guistatesid). |
| `visible` and `enabled` | Whether the node shows and takes input. |
| `details` | What the kind adds, `nil` for the kinds that add nothing. A `nativeView` adds its `plugin` and `view`, its `mode` and `interaction`, whether it is `exclusive`, the `number` of the view that the platform made, and its `state`: `'waiting'` until the view is ready, `'shown'` while the platform shows it, `'picture'` while the node draws it as a picture, or `'failed'`. A view that the platform shows adds where the last frame placed it, its `frame` and its `clip` as tables of `x`, `y`, `width` and `height` in framebuffer pixels, its `layer` among the native views and its `opacity`, the `touchRegions` where the content of the GUI over it keeps the pointer, and the `overlay`, the band of the window that the GUI drew over the view, which it leaves out while nothing draws over the view. |

The cells of a collection are not listed, since the collection draws them from its items.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.column{padding = 20, ui.button{id = 'play', text = 'Play'}})

for _, node in ipairs(hud:inspect()) do
    print(string.rep('  ', node.depth) .. node.kind .. ' ' .. node.bounds.width .. ' by ' .. node.bounds.height)
end
```

### gui:inspectStyle(id)

Returns the style of the node `id` with the origin of every value. The field `key` names the states and conditions that the node resolved for, joined by dots, such as `hovered.dark`. The list `values` holds every value that a layer of the [styles](#styles) gives the node or one of its parts, in the order they apply: the defaults of the kind, the theme, the variant, the classes and the style of the node. Each value is a table with its `part`, `nil` for the node itself, its `key` and its `value` as a style table writes them, its `layer`, `kind`, `theme`, `variant`, `class` or `node`, the `name` of the variant or the class, the `block` of states and conditions it came from, `nil` for the base of the layer, and `applied`, which is `true` for the value that shows and `false` for one that a later layer or block sets over. The list `motions` holds the transitions in progress, each with its `part`, its `property`, such as `background` or the name of a style property of the kind, the seconds it has `elapsed`, its `timing`, `curve` or `spring`, its `duration`, which a spring leaves out, its `delay` and its `motion`. It raises `The GUI has no node with the id "<id>".` for an unknown id.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.button{id = 'play', text = 'Play', class = 'quiet', style = {hovered = {background = '#FF2E7D32'}}})

for _, value in ipairs(hud:inspectStyle('play').values) do
    if value.key == 'background' and value.applied then
        print('The background comes from the ' .. value.layer .. ' layer.')
    end
end
```

### gui:command(id, name, arguments)

Sends the command `name` to the node `id`. The table `arguments` is optional, and only `scrollTo`, `goToLine`, `replace` and `replaceAll` take one.

- The command `'focus'` moves the keyboard, gamepad and remote focus to the node. The focus ring stays visible when the player was already navigating. It shows at once when the player last used a gamepad or has no pointer device. A mouse or touch player sees it only once they start navigating. The first accept also counts as navigating: it shows the ring and presses the focused node. A node that does not show yet takes the focus once it draws, unless the person presses something first or the node, or a node around it, turns its `visible` to `false` meanwhile. On a collection without items yet, the focus goes to the first item that comes.
- The command `'open'` opens a `contextMenu` below its child, as a right click would.
- The command `'scrollTo'` scrolls a `scroll` to a place, as described below.
- The commands `'undo'` and `'redo'` step an `inspector` back and forth through its edits, and a `textEditor` through the history of its document.
- The commands `'selectAll'`, `'addCaretAbove'`, `'addCaretBelow'`, `'goToLine'`, `'markSaved'`, `'findNext'`, `'findPrevious'`, `'selectMatches'`, `'replace'` and `'replaceAll'` edit a `textEditor`, as [its section](#uitexteditorproperties) lists.

These kinds take the focus: `button`, `imageButton`, `menuButton`, `xrButton`, `chip`, `checkbox`, `toggle`, `radioGroup`, `combo`, `segmentedControl`, `textField`, `secretField`, `textArea`, `textEditor`, `codeEditor`, `richTextEditor`, `filterField`, `numberField`, `slider`, `rangeSlider`, `stepper`, `keyCapture`, `colorField`, `list`, `tree`, `slotGrid`, `accordion`, `carousel`, `playArea`, `collection`, `dataGrid`, `treeTable`, `inspector`, `imageView`, `soundView`, `videoView`, `modelView3d`, `runtimeView`, `splitter` and a `richText` with links. Some of them choose an entry:

- A radio group, a list, a tree and a slot grid focus their selected entry. They focus their first entry that can be picked when none is selected, or when the selected one cannot take the focus, such as an item of a closed branch.
- An accordion focuses its first header, and a splitter its first handle.
- A collection, a data grid and a tree table keep the focus on their focused item, or focus their first item in view.
- Rich text focuses its first link. Rich text written as plain markup takes the focus as soon as it is mounted or set, and translated rich text once it has drawn.

The command `'scrollTo'` takes either `offset`, the distance from the start of the content in design units, or `node`, the id of a node inside the scroll, which the scroll follows while it moves. Every scroll around this one that holds the node brings it into view too, in the same frame and with the same `align` and `animated`, so the node shows on the screen and not only inside this scroll. The argument `align` places the node. The default `'nearest'` scrolls the least that shows the whole node, and nothing when it already shows. The values `'start'`, `'center'` and `'end'` align that part of the node with that part of the view. The argument `animated`, `true` by default, moves there smoothly, and the wheel, a press or a drag of the player end the move.

These errors can happen:

- A kind without that command raises `The component kind "<kind>" does not answer the command "<name>".`.
- Arguments for `'focus'` or `'open'` raise `The "focus" command takes no arguments.` or `The "open" command takes no arguments.`.
- An unknown id raises `The GUI has no node with the id "<id>".`.
- The commands `'findNext'`, `'findPrevious'`, `'selectMatches'`, `'replace'` and `'replaceAll'` of a `textEditor` without a query raise `The "<name>" command of a "textEditor" needs a query in its property "search".`, and a `'replace'` or a `'replaceAll'` without a string in `text` raises `The "<name>" command of a "textEditor" takes a table with "text", the text that replaces a match.`.
- Arguments for a command of a `textEditor` that takes none raise `The "<name>" command of a "textEditor" takes no arguments.`, and a `'goToLine'` without a whole number from 1 in `line` raises `The "goToLine" command of a "textEditor" takes a table with "line", the number of a line from 1.`.
- A `'scrollTo'` without exactly one of `offset` and `node` raises `The "scrollTo" command of a "scroll" takes a table with either "node" or "offset".`. An unknown argument raises `Unknown key "<key>" in the "scrollTo" command of a "scroll".`. A node outside the scroll raises `The scroll "<id>" holds no node with the id "<node>".`. Wrong values raise the errors of the properties of the same names.

```lua
local ui = require('haylen.ui')

local form = ui.mount(ui.column{
    ui.textField{id = 'name', placeholder = 'Your name'},
})
form:command('name', 'focus')
```

### gui:removeHandler(id, event)

Removes the handler of the event named `event`, such as `'click'`, from the node `id`. It returns `true` when the node had one. It raises `The GUI is not mounted.` after `unmount`, and `The GUI has no node with the id "<id>".` for an unknown id.

```lua
local ui = require('haylen.ui')

local intro = ui.mount(ui.button{id = 'skip', text = 'Skip', onClick = function(event)
    print('Skipped once.')
    event.gui:removeHandler('skip', 'click')
end})
```

### gui:close()

Closes the GUI: it unmounts from the screen and forgets its handlers. It returns `true` when the GUI was mounted, and `false` when it was already closed. An unmounted GUI still answers `get`, `has` and `bounds`, while `set` and `replaceChildren` raise `The GUI is not mounted.`. Closing publishes the `guiUnmounted` event of [`haylen.events`](events.md) with the table `{gui}`. Then it ends every listener, timer and tween that has the GUI as its `owner`.

```lua
local events = require('haylen.events')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local banner = ui.mount(ui.label{id = 'score', text = 'Score 0', font = 'title', align = 'center'})

-- The listener belongs to the banner, so it ends when the banner closes.
events.on('scoreChanged', function(score)
    banner:set('score', {text = 'Score ' .. score})
end, {owner = banner})

events.emit('scoreChanged', 120)
timer.after(2, function()
    banner:close()
    events.emit('scoreChanged', 200)
end)
```

### gui:describeElements(id, elements)

Describes to screen readers the elements of what the node `id` draws itself, such as the pieces on the board of a game in a [`playArea`](#uiplayareaproperties) or the bars of a chart that a [kind of the app](#uiaddcomponentkind-definition-options) paints. The elements join the [screen reader tree](accessibility.md#screen-readers) under the element of the node, before its children, in the order of the list. The app may describe them every frame, since a list that holds the same elements as the one before changes nothing, and an empty list removes them. An action that a screen reader asks of an element reaches the node as its event [`accessibilityAction`](#the-events-of-every-kind), with the id of the element and the name of the action.

Each element is a table with these keys:

| Key | Type | Meaning |
| --- | --- | --- |
| `id` | string | The id of the element, which no other element of the node has. It names the element in `accessibilityAction`, and the element keeps its place under the cursor of a screen reader while the app describes it again with the same id. |
| `parent` | string | Optional. The id of an element earlier in the list that holds this one. Without it, the element lies inside the element of the node. |
| `bounds` | `Rect2D` | Where the element shows, in UI units from the top-left corner of the content of the node, as the drawings of a kind are. |
| `role` | string | Optional. What screen readers say the element is, one of the roles of [`accessibility.elements`](accessibility.md#accessibilityelements), `'group'` by default. |
| `roleDescription` | string | Optional. The name of the role that screen readers say in place of the name of `role`, such as `'Chess piece'`. |
| `label`, `value`, `hint` | string | Optional. What screen readers say the element is, what it holds and what it does. |
| `disabled`, `checked`, `selected`, `expanded`, `busy` | boolean | Optional. The states of the element, `false` by default. |
| `actions` | list of strings | Optional. What a screen reader can ask of the element: `'focus'`, `'activate'`, `'increment'`, `'decrement'` and `'longPress'`. |

These errors can happen:

- An unknown id raises `The GUI has no node with the id "<id>".`, and an entry that is not a table raises `The list of "describeElements" holds element tables, not a <type>.`.
- An unknown key raises `Unknown option "<key>".`, and `actions` that are not a list raise `The "actions" of an element of "describeElements" are a list of names, such as {"activate"}.`.
- An element without `id` raises `An element that the app describes for screen readers needs an "id".`, and two elements of one id raise `The elements that the app describes for screen readers hold two elements of the id "<id>". Give every element an id of its own.`.
- A `parent` that no element before it is raises `The element "<id>" lies inside the element "<parent>", which no element before it is. Describe a parent before the elements inside it.`.
- The actions `'setSelection'` and `'replaceText'` raise `The element "<id>" takes the states "disabled", "checked", "selected", "expanded" and "busy" and the actions "focus", "activate", "increment", "decrement" and "longPress".`.

```lua
local ui = require('haylen.ui')

local board = ui.mount(ui.column{
    ui.playArea{id = 'board', accessibilityLabel = 'Board', grow = 1, onAccessibilityAction = function(event)
        if event.action == 'activate' then
            pickPiece(event.element)
        end
    end},
})

function updateBoard(pieces)
    local elements = {}
    for _, piece in ipairs(pieces) do
        elements[#elements + 1] = {id = piece.id, bounds = piece.bounds, role = 'button', label = piece.name, selected = piece.picked, actions = {'activate'}}
    end
    board:describeElements('board', elements)
end
```

### gui:transform(id)

Returns the [`UiTransform`](#uitransform) of the node `id`, which moves, scales, fades and tints the node and its children. The GUI keeps one transform per node, so every call returns the same one while the node exists. An unknown id raises `The GUI has no node with the id "<id>".`.

```lua
local math2d = require('haylen.math')
local ui = require('haylen.ui')

local menu = ui.mount(ui.column{ui.label{id = 'title', text = 'Haylen Island', font = 'title'}})
menu:transform('title').offset = math2d.vec2(0, -40)
```

### gui:node(id)

Returns the [`UiNode`](#uinode) of the node `id`, whose properties a script reads and writes by name and a tween animates. The GUI keeps one handle per node, so every call returns the same one while the node exists. An unknown id raises `The GUI has no node with the id "<id>".`.

```lua
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local mixer = ui.mount(ui.slider{id = 'volume', min = 0, max = 10, value = 0})
tween.to(mixer:node('volume'), 0.5, {value = 8}, {ease = 'quadOut'})
```

### gui:collection(id)

Returns the [`UiCollection`](#uicollection) of the `collection` node `id`, the same object every time while the node exists. An unknown id raises `The GUI has no node with the id "<id>".`. A node of another kind raises `The node "<id>" is a "<kind>", not a "collection".`. An unmounted GUI raises `The GUI is not mounted.`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.collection{id = 'saves', height = 600, types = {save = {template = ui.label{part = 'name', bind = {text = 'name'}}}}})
local saves = gui:collection('saves')
saves:setItems({{id = 'slot1', name = 'Slot 1'}, {id = 'slot2', name = 'Slot 2'}})
print(saves.count)
```

### gui:anchorTo(anchor)

Places the GUI on the screen in every frame where `anchor` says, instead of laying it out in the safe area or the screen, or lays it out in its placement again for `nil`. An anchor is an object that some module makes, such as [`graphics3d.newAnchor`](graphics3d.md#graphics3dnewanchorcamera-target-options), which places the GUI over a point or a node of a 3D world, or the anchor of a plugin. The anchor says where the pivot of the GUI goes, its scale, its opacity and its distance. An anchored GUI draws under the other GUIs of its layer, the farther ones first, so a nearer label draws over a farther one and takes the pointer from it, and it keeps the focus rules of every GUI. A GUI that the anchor keeps to the screen stays inside the view of its anchor within the safe area and slides along the edge with an arrow in the accent color of the theme once its point leaves the view. The GUI keeps the anchor alive. A value that is no anchor raises `bad argument #1 to 'anchorTo' (GUI anchor expected, got <type>)`, and a GUI of a navigation screen raises `A GUI that a navigation screen shows lays out in the area of its stack, so it cannot follow an anchor.`.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 8)})
local tag = ui.mount(ui.panel{padding = 8, ui.label{text = 'Ada'}})
tag:anchorTo(graphics3d.newAnchor(camera, m.vec3(0, 1.8, 0), {occlusion = 'fade'}))
```

### Properties

#### gui.visible

A readable and writable boolean, `true` after `mount`. A hidden GUI does not draw and reports no events, except the `release` of a touch button that was pressed when it was hidden. It keeps its state for when it shows again.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local pause = ui.mount(ui.panel{align = 'center', ui.label{text = 'Paused'}})
pause.visible = false

scene.push({
    update = function(self, dt)
        if input.keyPressed('escape') then
            pause.visible = not pause.visible
        end
    end,
})
```

#### gui.mounted

A read-only boolean, `true` from `mount` until `unmount`.

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.label{id = 'note', text = 'Saved'})
if hud.mounted then
    hud:set('note', {text = 'Saved again'})
end
```

#### gui.sharedFocus

A readable and writable boolean, `false` unless `ui.mount` received `sharedFocus = true`. Every GUI is a navigation space of its own, where directions and Tab never leave it. The GUIs that share the focus form one space together. So a remote or a gamepad moves from the pages of an app to a tab bar or a player bar mounted as a GUI of its own, and back. Modal presentations, menus and focus scopes still keep the focus inside them, and cancel still goes to the GUI that holds the focus.

```lua
local ui = require('haylen.ui')

-- The bar outlives the pages, which the scenes mount with the same option.
local bar = ui.mount(ui.row{anchor = 'stretchBottom', height = 96, ui.button{id = 'play', text = 'Play'}}, {layer = 1, sharedFocus = true})
local page = ui.mount(ui.column{ui.button{text = 'Album', autofocus = true}}, {sharedFocus = true})
```

#### gui.model

A readable and writable [`UiModel`](#uimodel) whose fields the nodes of the GUI bind, or `nil`, which `ui.mount` sets from its option `model`. Setting a model makes every bound node take its fields again before the next drawing, and `nil` lets the nodes keep what they show without following a model. Any other value raises `The model of a GUI is a model that "ui.newModel" makes, or nil to let the GUI go of its model.`.

```lua
local ui = require('haylen.ui')

local player = ui.newModel({name = 'Ada', health = 0.8})
local card = ui.mount(ui.column{ui.label{bind = {text = 'name'}}, ui.progress{tone = 'success', bind = {value = 'health'}}})
card.model = player
```

#### gui.placement

A read-only string, `'safe'` or `'screen'` as `ui.mount` received it, or `'region'` for the GUI of a screen of a [navigation stack](#navigationstack).

```lua
local ui = require('haylen.ui')

local hud = ui.mount(ui.label{text = 'HP 10'}, {placement = 'screen'})
print(hud.placement)
```

#### gui.anchor

A read-only value, the anchor that [`gui:anchorTo`](#guianchortoanchor) gave the GUI, or `nil` for a GUI that lays out in its placement.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
local marker = ui.mount(ui.label{text = 'Here'})
marker:anchorTo(graphics3d.newAnchor(camera, m.vec3(0, 0, 0)))
print(marker.anchor.visibility)
```

## Surface

A `Surface`, named `haylen.Surface` in messages, is a place besides the screen where GUIs draw, which [`ui.newSurface`](#uinewsurfaceoptions) makes. Its GUIs report their [`bounds`](#guiboundsid) and the places of their events, cells and nodes, and take [`hitTest`](#guihittestx-y) points, in the UI units of the surface, from its top left corner, which are the places that `surface:pointer` takes.

### surface:pointer(kind, x, y, options)

Hands the surface a pointer at a place in its UI units at once, such as where a ray from the camera meets a mesh that shows the surface, and returns whether its GUIs take it. They take a pointer over an item, such as a button, a list or a card, and one that they hold since its press, so the app hands a pointer that they leave to what lies behind the surface. The `kind` is `'down'`, `'move'`, `'up'`, `'cancel'`, `'wheel'`, `'enter'` or `'leave'`. The table `options` is optional, with the `id` of the pointer, `0` by default, its `device`, `'mouse'`, `'touch'` or `'pen'`, `'mouse'` by default, the `button` of a press, `'left'` by default, and the `scrollX` and `scrollY` of a wheel in steps, with positive values for scrolling up and to the left. A place that is not a finite number raises `The position of a pointer on a surface of the UI must be finite.`.

```lua
local ui = require('haylen.ui')

local panel = ui.newSurface({width = 512, height = 256, pixelDensity = 2})

-- The texture coordinates u and v run from 0 to 1 across the picture, such as the uv of a hit of mesh:raycast.
local Panel = {}

function Panel.press(u, v)
    local x, y = u * panel.width / panel.scale, v * panel.height / panel.scale
    if panel:pointer('down', x, y) then
        panel:pointer('up', x, y)
    end
end
```

### surface:reshape(options)

Gives a surface of a render target a new `width`, `height`, `pixelDensity`, `safeInsets` or `mipmaps`, where a field that the table leaves out keeps its value, and a new size or other mipmaps give the surface a new target. A surface of an output takes its shape from the output and raises `The surface of an output takes its size, scale and safe area from its output.`.

```lua
local ui = require('haylen.ui')

local panel = ui.newSurface({width = 512, height = 256})
panel:reshape({width = 1024, pixelDensity = 2})
```

### surface:setScreenMap(map, options)

Tells where the points of the surface show on the screen, for a target that shows on something other than a flat rectangle, such as a bent mesh, where four [`screenCorners`](#surfacescreencorners) are not enough. The function `map` takes a `Vec2` of the surface in UI units and returns the `Vec2` of the screen in design units where it shows, or `nil` where it does not show. [Screen readers](accessibility.md#screen-readers) place the elements of the GUIs with it. It replaces the corners while it is set, and `nil` takes it away. The table `options` is optional and takes the `owner` of the function, whose end ends it. A surface of an output raises `The surface of an output shows on its own display, so it has no place on the screen.`.

```lua
local m = require('haylen.math')
local ui = require('haylen.ui')

local banner = ui.newSurface({width = 640, height = 160})
-- The banner hangs in a wave of 12 units on the screen.
banner:setScreenMap(function(point)
    return m.vec2(200 + point.x, 100 + point.y + 12 * math.sin(point.x / 80))
end)
```

### surface:setSharedTarget(target)

Draws the GUIs into a [`RenderTarget`](graphics.md#rendertarget) of the app from the next frame on, such as the [`target`](xr.md#xrlayer) of a layer of XR, or into the target of the surface again with `nil`. A target of another size raises `The target that a surface of the UI shares must have the size of the surface.`, and a surface of an output raises `The surface of an output draws into the target of its output.`.

```lua
local graphics = require('haylen.graphics')
local ui = require('haylen.ui')

local panel = ui.newSurface({width = 512, height = 256})
panel:setSharedTarget(graphics.newRenderTarget(512, 256, {filter = 'linear'}))
```

### surface:close()

Closes the surface, whose GUIs unmount in the next update, and gives the keys back to the screen when it held them.

```lua
local ui = require('haylen.ui')

local panel = ui.newSurface({width = 256, height = 256})
panel:close()
print(panel.closed)
```

### Properties

#### surface.width

The width of the target in pixels, read-only, which is `0` while the output of a surface does not show.

#### surface.height

The height of the target in pixels, read-only, which is `0` while the output of a surface does not show.

#### surface.pixelDensity

The pixels of one UI unit, read-only.

#### surface.safeArea

The safe area in UI units from the top left corner, as a `haylen.Rect2D`, read-only, which is the work area of the output for a surface of an output.

#### surface.mipmaps

Whether the target keeps mipmaps, read-only, as the option of `ui.newSurface` and [`surface:reshape`](#surfacereshapeoptions) set it.

#### surface.visible

A readable and writable boolean, `true` at first. The app sets it to `false` while nobody sees the target, such as a screen in another room. The GUIs then keep their state and the target its last image, and neither costs a frame.

#### surface.target

The [`RenderTarget`](graphics.md#rendertarget) that the GUIs draw into, read-only, which is `nil` while the output of a surface does not show. A sprite or a material shows it like any other target.

#### surface.output

The [`Output`](display.md#output) of a surface of an output, or `nil`, read-only.

#### surface.closed

Whether the surface ended, read-only.

#### surface.focused

A readable and writable boolean, `false` at first. A surface that takes `true` takes the keys, the text and the navigation of the player from the screen or from the surface that held them, and a surface that takes `false` while it holds them gives them back to the screen.

```lua
local ui = require('haylen.ui')

local terminal = ui.newSurface({width = 640, height = 400})
ui.mount(ui.textField{id = 'command', autofocus = true}, {surface = terminal})
terminal.focused = true
```

#### surface.clearColor

A readable and writable color that the target clears to before the GUIs draw.

#### surface.name

A readable and writable string, empty at first, or the `name` option of `ui.newSurface`. The [developer console](debug.md#console) names the surface by it, such as `GUI 2 on the surface "door panel"` in the answer of `guiTree`, and by its size without one.

#### surface.decorative

A readable and writable boolean, `false` at first, or the `decorative` option of `ui.newSurface`. A decorative surface gives [screen readers](accessibility.md#screen-readers) no elements, on the screen or in the window of its output, such as a picture that only decorates a wall of a 3D world.

#### surface.screenCorners

A readable and writable list of four `Vec2`, or `nil` at first: the corners of the place where the app shows the target of a surface of a render target on the screen, in the design coordinates of the screen, from the top left corner of the target clockwise. [Screen readers](accessibility.md#screen-readers) find the elements of the GUIs of the surface there, each one in the box on the screen that holds its corners through the perspective of the four corners. A panel of a 3D world gives the corners that its camera projects in every frame that it moves, and `nil` while it shows nowhere, such as behind the camera. Corners that make no convex shape, such as those of a panel seen edge on, give no elements. A list that is not four points raises `The "screenCorners" of a surface are four points, the corners of its target on the screen from the top left one clockwise, or nil.`, a corner that is not finite raises `The corners of a surface of the UI on the screen must be finite.`, and a surface of an output, which shows on its own display, raises `The surface of an output shows on its own display, so it has no corners on the screen.`.

```lua
local m = require('haylen.math')
local ui = require('haylen.ui')

local terminal = ui.newSurface({width = 640, height = 400})
-- The panel shows the target over the design area from the point 200, 100 at a size of 640 by 400.
terminal.screenCorners = {m.vec2(200, 100), m.vec2(840, 100), m.vec2(840, 500), m.vec2(200, 500)}
```

## UiModel

A `UiModel`, named `haylen.UiModel` in messages, holds the fields that [`ui.newModel`](#uinewmodelfields) gives it for the GUIs that bind them. Its property `fields` reads and writes them by their names, such as `settings.fields.volume`, apart from the methods of the model, so a field takes any name, and a field that the model does not hold reads as `nil`. Writing a field changes every node that binds it before the next drawing of its GUI, and writing the value that the field already holds changes nothing. Writing `nil` takes the field away, and every property that binds it keeps its last value until the field holds one again, so a node whose `visible` or `enabled` was `false` stays hidden or disabled. A field holds a boolean, a number, a string or a table of them, and any other value, such as a function, raises `The field "<field>" of a model of the UI takes a boolean, a number, a string or a table of them, not a <type>.`. One model serves any number of GUIs, such as a form and the summary of its values.

```lua
local ui = require('haylen.ui')

local score = ui.newModel({points = 0, best = 120})
ui.mount(ui.row{gap = 12, ui.label{bind = {text = 'points'}}, ui.label{bind = {text = 'best'}}}, {model = score})
score.fields.points = score.fields.points + 10
```

| Property | Type | Meaning |
| --- | --- | --- |
| `fields` | `UiModelFields` | The fields of the model by their names, named `haylen.UiModelFields` in messages. The property is read-only, and the fields in it read and write. A script that writes many fields at once keeps it in a local variable. |

### model:on(event, listener, options)

Listens to the event `'change'` of the model, which tells of every change of a field, whether a script wrote it or a bound node wrote what the person changed, and returns a [`Connection`](signal.md#connection). The listener runs at the end of the frame with the table `{field, value}`, whose `value` is `nil` for a field that was taken away, so a node that a drag changes many times tells each of its changes once the frame ends. The option `owner` ends the listener with its owner, like every listener of [`haylen.events`](events.md#owners). Without one the listener belongs to the default owner, or without that to the model, so a listener that refers to the model never keeps it alive. Any other event raises `A model of the UI has no event "<event>". Its only event is "change".`.

```lua
local ui = require('haylen.ui')

local settings = ui.newModel({volume = 0.7})
settings:on('change', function(change)
    print(change.field, change.value)
end)
settings.fields.volume = 0.4
```

## UiNode

A `UiNode`, named `haylen.UiNode` in messages, is the handle of one node of a GUI that [`gui:node(id)`](#guinodeid) returns. Its fields are the properties of the kind of the node, the ones every node shares, such as `visible` and `width`, and those of its kind, such as `value` of a `slider`, with numbers, flags, texts, the names of choices and colors as their values. Writing a field changes the property as `gui:set` does, so the node lays out again and refuses what its kind refuses with the same message, keeping its earlier value. Lists and tables, such as the `items` of a `list`, change only through `gui:set`, and reading or writing one raises `The property "<name>" of a "<kind>" node holds a list or a table. Change it with "gui:set".`. A name that the kind does not have raises `A "<kind>" node has no property "<name>".`.

| Property | Type | Meaning |
| --- | --- | --- |
| `kind` | string | The kind of the node, read-only. |
| `id` | string | The id of the node, read-only. |

A tween animates the fields through their names, so `tween.to(gui:node('volume'), 0.5, {value = 8})` moves a slider. Replacing the node with `replaceChildren` leaves its handle without a node. Reading or writing it then raises `The node of this handle left its GUI. Take the handle of the node that replaced it with "gui:node(id)".`, so a tween on it needs the owner of what replaces the node, and `gui:node` returns the handle of the new node.

```lua
local ui = require('haylen.ui')

local form = ui.mount(ui.column{ui.slider{id = 'volume', min = 0, max = 10, value = 3}})
local volume = form:node('volume')
volume.max = 5
print(volume.value, volume.enabled)
```

### node:callAsync(method, params, options)

Calls the method of the plugin of the view of a `nativeView` node through the bridge, as `<plugin>.<method>`, with the parameters of the table and the number of the view in `view`, and returns the promise of the answer of the plugin. The options are `owner`, `cancel` and `timeout`, as for `bridge.callAsync`. A node of another kind raises `A "<kind>" node calls no view. Only a "nativeView" node has "callAsync".`, a node that shows no view raises `The "nativeView" node shows no view yet, or its view failed. Call the view after its "ready" event, and listen to "failed" for a view that the platform cannot show.`, and parameters that hold `view` raise `The parameters of a call of a native view hold no "view", since the call names the view itself.`.

```lua
local ui = require('haylen.ui')
local async = require('async')

local page
page = ui.mount(ui.column{
    ui.nativeView{id = 'map', plugin = 'maps', view = 'map', width = 360, height = 320, onReady = function()
        async.spawn(function()
            local answer = page:node('map'):callAsync('setZoom', {zoom = 14}):await()
            print(answer.zoom)
        end)
    end},
})
```

### node:emit(event, fields)

Reports an event of a kind that a script or a plugin added, which the kind names in its [`events`](#uiaddcomponentkind-definition-options), such as `'change'`. The table `fields` is optional and holds what the event tells, by names, which handlers and listeners read next to the `id`, the `name` and the `gui` of every event. The node writes its `playerProperties` into the fields that it binds, and it lays out and paints again. The event arrives at the next update, as the events of the engine do.

An event that the kind does not name raises `The kind of a "<kind>" node names no event "<event>". Name it in the "events" of the kind.`, a field of the name `id`, `name`, `gui`, `part` or `cell` raises `The field "<field>" of the event "<event>" is a field of every event. Give it another name.`, and a field that holds an object of the app raises `The event "<event>" holds an object of the app. Give its fields only booleans, numbers, text, vectors, colors, lists and maps.`.

```lua
local ui = require('haylen.ui')

ui.addComponent('dimmer', {properties = {level = 1}, events = {'change'}, paint = function() end})

local gui = ui.mount(ui.dimmer{id = 'lamp', width = 120, height = 40, onChange = function(event)
    print(event.value)
end})
gui:node('lamp'):emit('change', {value = 0.5})
```

## UiTransform

A `UiTransform`, named `haylen.UiTransform` in messages, moves, scales, fades and tints a node and its children, on top of the place that its layout gives it. The method [`gui:transform(id)`](#guitransformid) returns the transform of a node, and [`cell:transform(part)`](#celltransformpart) the transform of a part of a cell. Changes show from the next frame.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | Vec2 | `(0, 0)` | Moves the node, with the areas where it takes clicks and taps, in design units. |
| `scale` | Vec2 | `(1, 1)` | Scales what the node draws around its center. |
| `opacity` | number | `1` | Multiplies the alpha of what the node draws, from `0` to `1`. |
| `tint` | Color | white | Multiplies the colors of what the node draws. |
| `polygon` | [PolygonShape2D](graphics2d.md#polygonshape2d), table or nil | `nil` | The form of the box of the node in place of the one of its style: a shape or a morph, or a table with the options of [`graphics2d.newPolygon`](graphics2d.md#graphics2dnewpolygonoptions), which the transform turns into a shape. The value `nil` gives the node back the form of its style. |

Scale, opacity and tint change only how the node looks, so its input areas keep their layout size. They reach everything the node draws in its GUI, the content of the scroll areas inside it included, with its pictures, shapes and text. Popups, tooltips, dialogs and windows float in windows of their own, so they keep their look whatever the transforms around them. The first four properties are native properties, so [`haylen.tween`](tween.md#native-properties) animates them without running Lua every frame. Replacing the node with `replaceChildren` releases its transform. Reading it then raises `This "haylen.UiTransform" was already released.`, a tween on it stops, and `gui:transform` returns the transform of the new node.

Every property takes only finite numbers, whether a script sets it or a tween writes it. A value with a NaN or an infinite number raises `The offset of a UI transform needs finite coordinates.`, `The scale of a UI transform needs finite coordinates.`, `The opacity of a UI transform is a finite number.` or `The tint of a UI transform needs finite channels.`, and the transform keeps its value. A negative scale mirrors the node along that axis.

The background, the border, the shadows, the focus ring and the area that takes the pointer follow the `polygon`, and so does the content of a node whose style clips it with `clip = 'shape'`. The children keep their own forms. A tween of the `progress` of a morph moves the form without running Lua and without laying the GUI out again:

```lua
local graphics2d = require('haylen.graphics2d')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local gui = ui.mount(ui.button{id = 'record', text = 'Record', width = 140, height = 140, align = 'center'})
local morph = graphics2d.newMorph({kind = 'circle'}, {kind = 'rectangle', rounding = 0.3})
gui:transform('record').polygon = morph
tween.to(morph, 0.4, {progress = 1}, {ease = 'backOut'})
```

```lua
local math2d = require('haylen.math')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local menu = ui.mount(ui.column{align = 'center', gap = 16,
    ui.label{id = 'title', text = 'Haylen Island', font = 'title'},
    ui.button{id = 'play', text = 'Play'},
})

local title = menu:transform('title')
title.opacity = 0
title.offset = math2d.vec2(0, -40)
title.tint = math2d.color(1, 0.9, 0.6, 1)
tween.to(title, 0.6, {opacity = 1, offset = math2d.vec2(0, 0)}, {ease = 'backOut'})
tween.to(menu:transform('play'), 0.4, {scale = math2d.vec2(1.1, 1.1)}, {repeatCount = -1, loopMode = 'pingPong'})
```

## Errors

| Message | Cause |
| --- | --- |
| `Give "ui.newSurface" a "width" and a "height" in pixels, or an "output".` | Raised by `ui.newSurface` without options. |
| `A surface of the UI is between 1 and 4096 pixels on each side.` | Raised by `ui.newSurface` and `surface:reshape` for a size out of range. |
| `The pixel density of a surface of the UI, the pixels of one UI unit, must be a finite number above 0.` | Raised by `ui.newSurface` and `surface:reshape` for a wrong `pixelDensity`. |
| `The safe insets of a surface of the UI are numbers of 0 or more that leave room inside the surface.` | Raised by `ui.newSurface` and `surface:reshape` for wrong `safeInsets`. |
| `A surface of an output takes its size, pixel density, safe area and image from the output, so leave out "width", "height", "pixelDensity", "safeInsets" and "mipmaps".` | Raised by `ui.newSurface` for an `output` with a shape. |
| `The output shows another surface of the UI. Close that surface first.` | Raised by `ui.newSurface` for an output that another surface shows. |
| `The "screenCorners" of a surface are four points, the corners of its target on the screen from the top left one clockwise, or nil.` | Raised by `surface.screenCorners` for any other value. |
| `The corners of a surface of the UI on the screen must be finite.` | Raised by `surface.screenCorners` for a corner that is not finite. |
| `The surface of an output shows on its own display, so it has no corners on the screen.` | Raised by `surface.screenCorners` for a surface of an output. |
| `The surface is not open in the UI. Make it with "ui.newSurface" and mount before it closes.` | Raised by `ui.mount` and `surface.focused` for a surface that closed. |
| `The "surface" option must be a surface that "ui.newSurface" made.` | Raised by `ui.mount` for any other value. |
| `The position of a pointer on a surface of the UI must be finite.` | Raised by `surface:pointer`. |
| `The target that a surface of the UI shares must have the size of the surface.` | Raised by `surface:setSharedTarget`. |
| `The surface of an output draws into the target of its output.` | Raised by `surface:setSharedTarget` on a surface of an output. |
| `The surface of an output shows on its own display, so it has no place on the screen.` | Raised by `surface:setScreenMap` on a surface of an output. |
| `The property "axis" of a "scroll" must be "vertical" or "horizontal".` | Raised by `ui.scroll`, as its section explains. |
| `The property "expanded" of an "accordion" must be a list of item ids.` | Raised by `ui.accordion`, as its section explains. |
| `The property "iconColor" of a "button" must name a theme color such as "accent" or "textMuted", or be "false".` | Raised by `ui.button`, as its section explains. |
| `The property "min" of a "numberField" must not be greater than "max".` | Raised by `ui.numberField`, as its section explains. |
| `The property "min" of a "slider" must be smaller than "max".` | Raised by `ui.slider`, as its section explains. |
| `The property "min" of a "slider" must be from -1e+15 to 1e+15.` | Raised by `ui.slider`, as its section explains. |
| `The property "min" of a "rangeSlider" must be smaller than "max".` | Raised by `ui.rangeSlider`, as its section explains. |
| `The property "min" of a "rangeSlider" must be from -1e+15 to 1e+15.` | Raised by `ui.rangeSlider`, as its section explains. |
| `The property "low" of a "rangeSlider" must not be greater than "high".` | Raised by `ui.rangeSlider`, as its section explains. |
| `The property "min" of a "stepper" must not be greater than "max".` | Raised by `ui.stepper`, as its section explains. |
| `The property "step" of a "stepper" must be greater than zero.` | Raised by `ui.stepper`, as its section explains. |
| `The property "value" of a "datePicker" must be a date from "0001-01-01" to "9999-12-31" written as "YYYY-MM-DD", such as "2026-12-21", or empty.` | Raised by `ui.datePicker`, as its section explains. |
| `The property "max" of a "datePicker" must leave "max" on or after "min".` | Raised by `ui.datePicker`, as its section explains. |
| `The property "value" of a "timePicker" must be a time from "00:00" to "23:59" written as "HH:MM", such as "09:30", or empty.` | Raised by `ui.timePicker`, as its section explains. |
| `The property "minuteStep" of a "timePicker" must divide 60, such as 5, 10 or 15.` | Raised by `ui.timePicker`, as its section explains. |
| `The property "value" of a "keyCapture" must be a binding such as "key:space".` | Raised by `ui.keyCapture`, as its section explains. |
| `The property "series" of a "chart" must hold objects with an id and a list of values.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" gives the series of points "<id>" no list of points.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" holds more than 16 series.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" uses the series id "<id>" more than once.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" has a "type" other than "line", "area", "bar", "scatter" or "histogram".` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" mixes series of the type "histogram" with series of other types.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" gives the series "<id>" more than 10000 values.` | Raised by `ui.chart`, as its section explains. |
| `points` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" gives the series "<id>" a value that is not a number from -1e30 to 1e30.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" gives the series "<id>" a point without the numbers "x" and "y" from -1e30 to 1e30.` | Raised by `ui.chart`, as its section explains. |
| `The property "series" of a "chart" gives the series "<id>" a color that is not a color such as "#FF2E7D32".` | Raised by `ui.chart`, as its section explains. |
| `Unknown key "<key>" in "chart.series".` | Raised by `ui.chart`, as its section explains. |
| `The property "labels" of a "chart" holds more than 10000 labels.` | Raised by `ui.chart`, as its section explains. |
| `The property "max" of a "chart" must leave "max" greater than "min".` | Raised by `ui.chart`, as its section explains. |
| `The property "expanded" of a "tree" must be a list of item ids.` | Raised by `ui.tree`, as its section explains. |
| `The property "rows" of a "table" gives the row "<id>" <count> cells for <columns> columns.` | Raised by `ui.table`, as its section explains. |
| `The property "rows" of a "table" must hold objects with an id and a list of cells.` | Raised by `ui.table`, as its section explains. |
| `The property "rows" of a "table" uses the row id "<id>" more than once.` | Raised by `ui.table`, as its section explains. |
| `Unknown key "<key>" in "table.columns".` | Raised by `ui.table`, as its section explains. |
| `The property "columns" of a "table" has a width that is not a number from 0 to 10000.` | Raised by `ui.table`, as its section explains. |
| `The property "columns" of a "table" has an "align" other than "start", "center" or "end".` | Raised by `ui.table`, as its section explains. |
| `The property "slots" of a "slotGrid" must hold objects with an id.` | Raised by `ui.slotGrid`, as its section explains. |
| `The property "slots" of a "slotGrid" uses the slot id "<id>" more than once.` | Raised by `ui.slotGrid`, as its section explains. |
| `Unknown key "<key>" in "slotGrid.slots".` | Raised by `ui.slotGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" must hold at least one column.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" must hold objects with a non-empty string key.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" uses the key "<key>" more than once.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" uses the key "<key>", but keys that start with "#" belong to the engine.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" has a width that is not a number from 0 to 10000.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" has a minimum width that is not a number from 0 to 10000.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" has an "align" other than "start", "center" or "end".` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" has a "pin" other than "start" or "none".` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" pins the column "<key>", which needs a width.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" gives "<flag>" a value that is not a boolean.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" has a "type" other than "text", "number", "check" or "choice".` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" gives options to the column "<key>", which is not a choice column.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" gives the column "<key>" options that are not a list of strings.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "columns" of a "dataGrid" gives the choice column "<key>" no options.` | Raised by `ui.dataGrid`, as its section explains. |
| `Unknown key "<key>" in "dataGrid.columns".` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "filters" of a "dataGrid" must be a table of the texts of the filters by the keys of their columns.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "filters" of a "dataGrid" gives the column "<key>" a filter that is not a string.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "filters" of a "dataGrid" names the column "<key>", which is not a filterable column.` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "selectionUnit" of a "dataGrid" must be "row" or "cell".` | Raised by `ui.dataGrid`, as its section explains. |
| `The property "sortColumn" of a "dataGrid" names the column "<key>", which "columns" does not hold.` | Raised by `ui.dataGrid`, as its section explains. |
| `The "treeTable" "<id>" shows the items of its property "items", so it takes no list or pages of items.` | Raised by `ui.treeTable`, as its section explains. |
| `The collection "<id>" has no list of items. Give it one with "setItems".` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" must hold objects with a non-empty string id.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" uses the item id "<id>", but ids that start with "#" belong to the engine.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" uses the item id "<id>" more than once.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" gives the item "<id>" a "hasChildren" that is not a boolean.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" gives the item "<id>" children that are not a list of items.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" gives the item "<id>" the field "<field>", but fields that start with "#" belong to the engine.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "items" of a "treeTable" nests items deeper than 64 levels.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "expanded" of a "treeTable" must be a list of item ids.` | Raised by `ui.treeTable`, as its section explains. |
| `The property "tracks" of a "timeline" must be a list.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" holds more than 256 tracks.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" must hold objects with a non-empty string id.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" uses the track id "<id>" more than once.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" gives the track "<id>" clips that are not a list.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" gives the track "<id>" a clip without a non-empty string id, a start and a length.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" gives the track "<id>" a key without a non-empty string id and a time.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" gives the clip "<id>" a start below zero or a length that is not above zero.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" gives the key "<id>" a time below zero.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" gives the clip "<id>" a color that is not a color such as "#FF2E7D32".` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" uses the id "<id>" for more than one clip or key.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" holds more than 10000 clips and keys.` | Raised by `ui.timeline`, as its section explains. |
| `The property "tracks" of a "timeline" leaves the clip "<id>" past the end of "duration".` | Raised by `ui.timeline`, as its section explains. |
| `Unknown key "<key>" in "timeline.tracks".` | Raised by `ui.timeline`, as its section explains. |
| `The property "commands" of a "commandPalette" must be a list.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "commands" of a "commandPalette" holds more than 10000 commands.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "commands" of a "commandPalette" must hold objects with a non-empty string id.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "commands" of a "commandPalette" uses the command id "<id>" more than once.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "commands" of a "commandPalette" gives the command "<id>" no text.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "commands" of a "commandPalette" gives the command "<id>" a shortcut that is not a string.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "commands" of a "commandPalette" gives the command "<id>" an "enabled" that is not a boolean.` | Raised by `ui.commandPalette`, as its section explains. |
| `Unknown key "<key>" in "commandPalette.commands".` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "recent" of a "commandPalette" must be a list of command ids.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "recent" of a "commandPalette" holds more than 50 command ids.` | Raised by `ui.commandPalette`, as its section explains. |
| `The property "properties" of an "inspector" must be a list of properties.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" holds more than 1000 properties.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" must hold objects with a non-empty string name.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" names the property "<name>" more than once.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" names the property "<name>", but names that start with "#" belong to the engine.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" no type, such as "number" or "color".` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" of the type "choice" no "choices".` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" a "readOnly" that is not a boolean.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" a unit that is not a string.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" choices that are not a list of strings.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" a "<key>" that is not a number.` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" one end of a range, so give it both "min" and "max".` | Raised by `ui.inspector`, as its section explains. |
| `The property "properties" of an "inspector" gives the property "<name>" a range whose "min" is above its "max" or whose "step" is negative.` | Raised by `ui.inspector`, as its section explains. |
| `Unknown key "<key>" in "inspector.properties".` | Raised by `ui.inspector`, as its section explains. |
| `The property "values" of an "inspector" must map the names of properties to their values.` | Raised by `ui.inspector`, as its section explains. |
| `The property "values" of an "inspector" gives the property "<name>" a value that its type "<type>" does not take.` | Raised by `ui.inspector`, as its section explains. |
| `The "undo" command of an "inspector" takes no arguments.` | Raised by `ui.inspector`, as its section explains. |
| `The "redo" command of an "inspector" takes no arguments.` | Raised by `ui.inspector`, as its section explains. |
| `A property editor needs the node table of its cell in "cell".` | Raised by `ui.addPropertyEditor`, as its section explains. |
| `A view of file previews needs the asset type of its files, the kind of its node and the property of the kind that takes the file.` | Raised by `ui.addFilePreview`, as its section explains. |
| `A property editor needs the functions "show" and "read".` | Raised by `ui.addPropertyEditor`, as its section explains. |
| `A property editor edits either the values of a type or the values of a property, so give it one of "type" and "property".` | Raised by `ui.addPropertyEditor`, as its section explains. |
| `The template of a property editor binds the field "<field>", which belongs to the row of the tool around it.` | Raised by `ui.addPropertyEditor`, as its section explains. |
| `The "show" function of the property editor of "<name>" must return a table of the fields of its cell.` | Raised by `ui.addPropertyEditor`, as its section explains. |
| `A language provider needs the name of its language in "language", such as "lua".` | Raised by `ui.addLanguageProvider`, as its section explains. |
| `A language provider needs at least one of the methods "suggest", "hover", "signature", "findActions", "format" and "diagnose".` | Raised by `ui.addLanguageProvider`, as its section explains. |
| `The method "<name>" of a language provider is a <type>. Give a function or leave it out.` | Raised by `ui.addLanguageProvider`, as its section explains. |
| `The language provider answered line <line>, which the text does not hold. Lines count from 1.` | An edit or a hint of a provider of [`ui.addLanguageProvider`](#uiaddlanguageproviderdefinition) names a line that the text of its request lacks. |
| `The language provider answered column <column> of line <line>, which the line does not hold. Columns count code points from 1.` | An edit or a hint of a provider names the column 0, names no column or names one past the end of its line. |
| `The language provider answered an edit that ends before it starts, at line <line>.` | The `to` of an edit of a provider lies before its `from`. |
| `The language provider answered edits that overlap. Answer edits that lie apart.` | Two edits of one answer of a provider change the same text. |
| `The property "diagnostics" of a "codeEditor" is read-only, since it holds what the provider of the language answered, so show the diagnostics of the app with "decorations".` | Raised by `ui.codeEditor`, since only its language provider sets its diagnostics. |
| `The property "buttons" of a "dialog" must hold objects with an id.` | Raised by `ui.dialog`, as its section explains. |
| `The property "buttons" of a "dialog" uses the id "<id>" more than once.` | Raised by `ui.dialog`, as its section explains. |
| `The property "buttons" of a "dialog" has a variant other than "default", "primary", "destructive", "toolbar", "icon" or "link".` | Raised by `ui.dialog`, as its section explains. |
| `The property "action" of a "touchStick" names the virtual stick to drive and cannot be empty.` | Raised by `ui.touchStick`, as its section explains. |
| `The property "action" of a "touchButton" names the virtual button to drive and cannot be empty.` | Raised by `ui.touchButton`, as its section explains. |
| `The property "class" of a "<kind>" must be a class name, a list of class names or names separated by spaces.` | Raised by [Common properties](#common-properties), as its section explains. |
| `The property "<key>" of a "<kind>" must be one, two or four non-negative numbers, or an object of sides such as "top" and "start".` | Raised by [Sides](#sides), as its section explains. |
| `The property "<key>" of a "<kind>" has no side "<side>", and takes "top", "bottom", "left", "right", "start", "end", "horizontal" and "vertical".` | Raised by [Sides](#sides), as its section explains. |
| `The property "<key>" of a "<kind>" must hold a non-negative number for each side.` | Raised by [Sides](#sides), as its section explains. |
| `must hold a number for each side.` | Raised by [Sides](#sides), as its section explains. |
| `The property "<key>" of a "<kind>" takes either "left" and "right" or "start" and "end", never both.` | Raised by [Sides](#sides), as its section explains. |
| `The property "position" of a "<kind>" must be "relative" or "absolute".` | Raised by [Absolute position](#absolute-position), as its section explains. |
| `The property "overflow" of a "<kind>" must be "visible" or "clip".` | Raised by [Absolute position](#absolute-position), as its section explains. |
| `The property "pointer" of a "<kind>" must be "auto" or "none".` | Raised by [Absolute position](#absolute-position), as its section explains. |
| `The property "zIndex" of a "<kind>" must be from -1000000 to 1000000.` | Raised by [Absolute position](#absolute-position), as its section explains. |
| `The property "anchor" of a "<kind>" must be "none" or an anchor name such as "topLeft", "center" or "stretchHorizontal".` | Raised by [Anchors](#anchors), as its section explains. |
| `The property "anchorTo" of a "<kind>" must be "safe", "screen" or "parent".` | Raised by [Anchors](#anchors), as its section explains. |
| `The UI scale mode "<mode>" is unknown. It is "design" or "physical".` | Raised by `ui.setScaleMode`, as its section explains. |
| `The UI scale must be from 0.25 to 4.` | Raised by `ui.setScale`, as its section explains. |
| `bad argument #1 to 'setDirection' (unknown value '<name>')` | Raised by `ui.setDirection`, as its section explains. |
| `The UI has no theme named "<name>".` | Raised by `ui.setTheme`, as its section explains. |
| `The duration of a theme transition must be a number of seconds or a duration of the theme: "motion.short", "motion.medium" or "motion.long".` | Raised by `ui.setTheme`, as its section explains. |
| `The duration of a theme transition must be from 0 to 10 seconds.` | Raised by `ui.setTheme`, as its section explains. |
| `The ease of a theme transition must be an easing of the theme, such as "motion.standard" or "motion.emphasized", or the four numbers of a cubic Bezier.` | Raised by `ui.setTheme`, as its section explains. |
| `The theme has no token named "<name>".` | Raised by `ui.themeToken`, as its section explains. |
| `The palette of the theme has no color named "<name>".` | Raised by `ui.themeToken`, as its section explains. |
| `The UI has no theme named "<base>" to start from.` | Raised by `ui.loadTheme`, as its section explains. |
| `The theme "<name>" uses the font "<font>", which is neither a family of "text.addFontFamily" nor listed in "fontFiles".` | Raised by `ui.loadTheme` and by a theme that comes in use, as [Fonts](#fonts) explains. |
| `The theme "<name>" styles the component "<kind>", which the UI does not know.` | Raised by [Theme files](#theme-files), as its section explains. |
| `The theme has no color role named "<role>".` | Raised by `ui.themeColor`, as its section explains. |
| `The theme has no metric named "<name>".` | Raised by `ui.themeMetric`, as its section explains. |
| `The theme has no font role named "<role>".` | Raised by `ui.themeFont`, as its section explains. |
| `The theme has no surface named "<surface>".` | Raised by `ui.themeSurface`, as its section explains. |
| `The UI sound "<path>" could not be loaded.` | Raised by [Theme sounds](#theme-sounds), as its section explains. |
| `The UI sound "<path>" plays through the audio bus "<bus>", which does not exist. Add it with "audio.addBus" first.` | Raised by [Theme sounds](#theme-sounds), as its section explains. |
| `The theme has no sound named "<name>".` | Raised by `ui.themeSound`, as its section explains. |
| `The forced colors of the UI need the color "<name>".` | Raised by `ui.setForcedColors`, as its section explains. |
| `The text scale of the UI is a number from 0.5 to 4. Leave it out to follow the text size of the system.` | Raised by `ui.setTextScale`, as its section explains. |
| `The GUI is not mounted.` | Raised by [UiCollection](#uicollection), as its section explains. |
| `This "haylen.UiCollection" was already released.` | Raised by [UiCollection](#uicollection), as its section explains. |
| `The type "haylen.UiCollection" has no member "<name>".` | Raised by [UiCollection](#uicollection), as its section explains. |
| `The type "haylen.UiCollection" has no writable property "<name>".` | Raised by [UiCollection](#uicollection), as its section explains. |
| `Unknown option "<key>".` | Raised by `collection:setPages`, as its section explains. |
| `The option "count" is required.` | Raised by `collection:setPages`, as its section explains. |
| `The option "pageSize" must be at least 1.` | Raised by `collection:setPages`, as its section explains. |
| `The option "load" must be a function.` | Raised by `collection:setPages`, as its section explains. |
| `bad argument #2 to 'remove' (the count must be at least 1)` | Raised by `collection:remove`, as its section explains. |
| `The collection "<id>" has no type named "<type>".` | Raised by `collection:setBinder`, as its section explains. |
| `The option "align" must be "nearest", "start", "center" or "end".` | Raised by `collection:scrollTo`, as its section explains. |
| `This cell no longer shows the item "<item>".` | Raised by [UiCell](#uicell), as its section explains. |
| `The template of the type "<type>" has no part named "<part>".` | Raised by `cell:set`, as its section explains. |
| `The "set" method of a cell changes properties only, so it takes an object without "kind", "id", "children", "part" or "bind".` | Raised by `cell:set`, as its section explains. |
| `The "placement" option must be "safe" or "screen". A screen of a navigation stack lays out in the area of its stack.` | Raised by `ui.mount`, as its section explains. |
| `An owner must be a table or a userdata, not <type>.` | Raised by `ui.mount`, as its section explains. |
| `There is no UI component kind named "<kind>".` | Raised by `ui.node`, as its section explains. |
| `The module "haylen.ui" has no member "<name>".` | Raised by [ui.&lt;kind&gt;(properties)](#uiltkindgtproperties), as its section explains. |
| `The module "haylen.ui" has no event "<name>". Its only event is "event".` | Raised by `ui.on`, as its section explains. |
| `The property "items" of a "<kind>" uses the item id "<id>" more than once.` | Raised by [Items](#items), as its section explains. |
| `The property "items" of a "<kind>" needs a non-empty id for every item.` | Raised by [Items](#items), as its section explains. |
| `The property "items" of a "<kind>" must hold objects with an id.` | Raised by [Items](#items), as its section explains. |
| `The property "items" of a "<kind>" cannot nest items, which only a tree does.` | Raised by [Items](#items), as its section explains. |
| `The property "items.children" of a "tree" must be a list of items.` | Raised by [Items](#items), as its section explains. |
| `The property "items.iconColor" of a "<kind>" must name a theme color such as "accent" or "textMuted", or be "false".` | Raised by [Items](#items), as its section explains. |
| `A UI image made at run time has a name that starts with "@" and holds no "/", such as "@minimap", not "<name>".` | Raised by `ui.addImage`, as its section explains. |
| `The property "<key>" of a "<kind>" does not exist.` | Raised by [Events and handlers](#events-and-handlers), as its section explains. |
| `The property "<key>" of a "<kind>" takes a boolean, a number, a string or a table of them, not a <type>.` | Raised by [Events and handlers](#events-and-handlers), as its section explains. |
| `The property "<key>" of a "<kind>" takes no function. A handler of an event starts with "on" and an upper-case letter, such as "onClick".` | Raised by [Events and handlers](#events-and-handlers), as its section explains. |
| `The handler "<key>" of a "<kind>" answers no event of the kind.` | Raised by [Events and handlers](#events-and-handlers), as its section explains. |
| `A screen needs a "build" method that returns the node table of its GUI.` | Raised by `ui.Screen`, as its section explains. |
| `The "build" method of a screen must return a node table, not <type>.` | Raised by `ui.Screen`, as its section explains. |
| `The "duration" of a navigation transition is a finite number of seconds, 0 or more.` | Raised by [Transitions](#transitions), as its section explains. |
| `A navigation stack names the GUI that holds its area with "gui".` | Raised by `ui.newNavigationStack`, as its section explains. |
| `A navigation stack names the node of its area with "id".` | Raised by `ui.newNavigationStack`, as its section explains. |
| `The GUI of a region must be mounted.` | Raised by `ui.newNavigationStack`, as its section explains. |
| `The GUI of the region has no node with the id "<id>".` | Raised by `ui.newNavigationStack`, as its section explains. |
| `Navigation tabs list their tabs in "tabs", each a table with an "id" and a "root" function.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `The item <n> of "tabs" of "navigationTabs" is invalid: table expected, got <type>.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `Navigation tabs need at least one tab.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `The navigation tab "<id>" is given more than once.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `There is no navigation tab with the id "<id>".` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `Every navigation tab needs an id.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `The "root" option is a function that returns a screen.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `A screen is a table with a "build" method, not <type>.` | Raised by `ui.newNavigationTabs`, as its section explains. |
| `A navigation split names the area of its list with "primary", such as {gui = frame, id = "list"}.` | Raised by `ui.newNavigationSplit`, as its section explains. |
| `A screen is a table with a "build" method, not nil.` | Raised by `ui.newNavigationSplit`, as its section explains. |
| `The "placeholder" option is a function that returns a screen.` | Raised by `ui.newNavigationSplit`, as its section explains. |
| `The screen already shows in a navigation stack or in a presentation.` | Raised by `ui.present`, as its section explains. |
| `The widths and heights of a presentation must be finite and positive.` | Raised by `ui.present`, as its section explains. |
| `A detent is "medium", "large", "fit" or a height in UI units, not <value>.` | Raised by `ui.present`, as its section explains. |
| `A sheet needs at least one detent.` | Raised by `ui.present`, as its section explains. |
| `The height of a detent must be finite and positive.` | Raised by `ui.present`, as its section explains. |
| `The "detent" a sheet opens at is the place of one of its detents, from 1 to <count>.` | Raised by `ui.present`, as its section explains. |
| `No presentation style is named "<name>". Use "sheet", "fullScreen", "dialog", "drawer", "popover" or a style that the app or a plugin added.` | Raised by `ui.present`, as its section explains. |
| `A presentation of the style "<style>" takes the input and the focus of everything under it, so only a style that leaves them, such as a sheet, can be not modal.` | Raised by `ui.present`, as its section explains. |
| `A presentation of the style "<style>" needs the node it points at as its anchor.` | Raised by `ui.present`, as its section explains. |
| `The presentation style "<name>" needs the function "layout", which returns where a presentation lays out and how it looks.` | Raised by `ui.addPresentationStyle`, as its section explains. |
| `The function "layout" of a presentation style returns a table of "area", "surface" and how the presentation looks.` | Raised by the layout of a presentation of a style of `ui.addPresentationStyle`, as its section explains. |
| `The function "adapt" of a presentation style returns the name of another style or nil.` | Raised by the layout of a presentation of a style of `ui.addPresentationStyle`, as its section explains. |
| `The presentation style "<name>" becomes the style "<other>" on this screen, which no one added.` | Raised by the layout of a presentation of a style of `ui.addPresentationStyle`, as its section explains. |
| `An alert lists its actions in "actions", each a table with an "id", a "text" and a "role".` | Raised by `ui.presentAlert`, as its section explains. |
| `No message style is named "<name>". Use "toast", "snackbar", "banner" or a style that the app or a plugin added.` | Raised by `ui.showMessage`, as its section explains. |
| `The message style "<name>" needs durations of zero seconds or more.` | Raised by `ui.addMessageStyle`, as its section explains. |
| `The item <n> of "actions" of "<function>" is invalid: table expected, got <type>.` | Raised by `ui.presentAlert`, as its section explains. |
| `The option "anchor" of "<function>" is invalid: table expected, got <type>.` | Raised by `ui.presentAlert`, as its section explains. |
| `An alert needs at least one action.` | Raised by `ui.presentAlert`, as its section explains. |
| `Every action of an alert needs an id.` | Raised by `ui.presentAlert`, as its section explains. |
| `The action "<id>" of an alert needs a text.` | Raised by `ui.presentAlert`, as its section explains. |
| `The alert uses the action id "<id>" more than once.` | Raised by `ui.presentAlert`, as its section explains. |
| `An alert has one cancel action at most.` | Raised by `ui.presentAlert`, as its section explains. |
| `A message needs a "title" or a "text".` | Raised by `ui.showMessage`, as its section explains. |
| `The area of the messages names the GUI that holds its area with "gui".` | Raised by `ui.setMessageArea`, as its section explains. |
| `The area of the messages names the node of its area with "id".` | Raised by `ui.setMessageArea`, as its section explains. |
| `The option "query" of "<function>" is invalid: table expected, got <type>.` | Raised by `ui.newRouter`, as its section explains. |
| `A router lists its routes in "routes", each a table with a "name" and a "path".` | Raised by `ui.newRouter`, as its section explains. |
| `A router shows its routes in the stacks of "tabs" or in one "stack".` | Raised by `ui.newRouter`, as its section explains. |
| `Every route needs a name.` | Raised by `ui.newRouter`, as its section explains. |
| `The route "<name>" is given more than once.` | Raised by `ui.newRouter`, as its section explains. |
| `The route "<name>" shows in the tab "<tab>", which the router has no tabs with.` | Raised by `ui.newRouter`, as its section explains. |
| `The route "<name>" names the parent "<parent>", which no route has.` | Raised by `ui.newRouter`, as its section explains. |
| `The parent of a route is a route of a stack, which "<parent>" is not.` | Raised by `ui.newRouter`, as its section explains. |
| `The parents of the route "<name>" lead back to a route they passed.` | Raised by `ui.newRouter`, as its section explains. |
| `The path of the route "<name>" lacks the parameter "<parameter>" of its parent "<parent>".` | Raised by `ui.newRouter`, as its section explains. |
| `The route "<name>" shows its screen as a detail or as a presentation, not as both.` | Raised by `ui.newRouter`, as its section explains. |
| `The path of the route "<name>" has a parameter without a name.` | Raised by `ui.newRouter`, as its section explains. |
| `The path of the route "<name>" has a parameter of the type "<type>", which is not "string", "integer", "number" or "boolean".` | Raised by `ui.newRouter`, as its section explains. |
| `The "screen" of a route is a function that returns a screen for the parameters of the route.` | Raised by `ui.newRouter`, as its section explains. |
| `The screen already shows in another navigation stack or in a presentation.` | Raised by `stack:push`, as its section explains. |
| `A navigation stack holds each screen once.` | Raised by `stack:push`, as its section explains. |
| `The navigation stack does not hold the screen to pop to.` | Raised by `stack:popTo`, as its section explains. |
| `The navigation stack is closed.` | Raised by `stack:close`, as its section explains. |
| `The navigation tabs are closed.` | Raised by `tabs:close`, as its section explains. |
| `The navigation split is closed.` | Raised by `split:close`, as its section explains. |
| `A sheet rests at the place of one of its detents, from 1 to <count>.` | Raised by [Properties](#properties), as its section explains. |
| `No route matches the link "<link>".` | Raised by `router:open`, as its section explains. |
| `The query parameter "<name>" of the link "<link>" must be of the type "<type>".` | Raised by `router:open`, as its section explains. |
| `No route matches the link "<location>".` | Raised by `router:push`, as its section explains. |
| `The state of a router is an object that "save" returned.` | Raised by `router:restore`, as its section explains. |
| `The router is closed.` | Raised by `router:close`, as its section explains. |
| `The type "haylen.Gui" has no member "<name>".` | Raised by [Gui](#gui), as its section explains. |
| `The type "haylen.Gui" has no writable property "<name>".` | Raised by [Gui](#gui), as its section explains. |
| `The GUI has no node with the id "<id>".` | Raised by `gui:setStyle`, as its section explains. |
| `A GUI measures at a width that is a positive number.` | Raised by `gui:measure`, as its section explains. |
| `The component kind "<kind>" does not answer the command "<name>".` | Raised by `gui:command`, as its section explains. |
| `The "focus" command takes no arguments.` | Raised by `gui:command`, as its section explains. |
| `The "open" command takes no arguments.` | Raised by `gui:command`, as its section explains. |
| `The "scrollTo" command of a "scroll" takes a table with either "node" or "offset".` | Raised by `gui:command`, as its section explains. |
| `Unknown key "<key>" in the "scrollTo" command of a "scroll".` | Raised by `gui:command`, as its section explains. |
| `The scroll "<id>" holds no node with the id "<node>".` | Raised by `gui:command`, as its section explains. |
| `The "<name>" command of a "textEditor" takes no arguments.` | Raised by `gui:command`, as its section explains. |
| `The "<name>" command of a "textEditor" needs a query in its property "search".` | Raised by `gui:command`, as its section explains. |
| `The "<name>" command of a "textEditor" takes a table with "text", the text that replaces a match.` | Raised by `gui:command`, as its section explains. |
| `The "goToLine" command of a "textEditor" takes a table with "line", the number of a line from 1.` | Raised by `gui:command`, as its section explains. |
| `The node "<id>" is a "<kind>", not a "collection".` | Raised by `gui:collection`, as its section explains. |
| `bad argument #1 to 'anchorTo' (GUI anchor expected, got <type>)` | Raised by `gui:anchorTo`, as its section explains. |
| `A GUI that a navigation screen shows lays out in the area of its stack, so it cannot follow an anchor.` | Raised by `gui:anchorTo`, as its section explains. |
| `A model of the UI takes a table of fields, such as "{volume = 0.7, name = 'Ada'}".` | Raised by `ui.newModel`, as its section explains. |
| `The field "<field>" of the model holds a value that the node that binds it refuses.` | Raised by `ui.newModel`, as its section explains. |
| `The property "bind" of a "<kind>" must map properties of the node to fields of the model of its GUI, such as "{value = 'volume'}".` | Raised by `ui.newModel`, as its section explains. |
| `The model of a GUI is a model that "ui.newModel" makes, or nil to let the GUI go of its model.` | Raised by [`gui.model`](#guimodel), as its section explains. |
| `The field "<field>" of a model of the UI takes a boolean, a number, a string or a table of them, not a <type>.` | Raised by [UiModel](#uimodel), as its section explains. |
| `A navigation stack has no event "<event>". Its only event is "change".` | Raised by [NavigationStack](#navigationstack), as its section explains. |
| `A set of navigation tabs has no event "<event>". Its only event is "change".` | Raised by [NavigationTabs](#navigationtabs), as its section explains. |
| `A presentation has no event "<event>". Its only event is "detentChange".` | Raised by [Presentation](#presentation), as its section explains. |
| `A router has no event "<event>". Its only event is "unmatched".` | Raised by [Router](#router), as its section explains. |
| `A model of the UI has no event "<event>". Its only event is "change".` | Raised by [UiModel](#uimodel), as its section explains. |
| `The property "<name>" of a "<kind>" node holds a list or a table. Change it with "gui:set".` | Raised by [UiNode](#uinode), as its section explains. |
| `A "<kind>" node has no property "<name>".` | Raised by [UiNode](#uinode), as its section explains. |
| `The node of this handle left its GUI. Take the handle of the node that replaced it with "gui:node(id)".` | Raised by [UiNode](#uinode), as its section explains. |
| `The kind of a "<kind>" node names no event "<event>". Name it in the "events" of the kind.` | Raised by [`node:emit`](#nodeemitevent-fields), as its section explains. |
| `The field "<field>" of the event "<event>" is a field of every event. Give it another name.` | Raised by [`node:emit`](#nodeemitevent-fields), as its section explains. |
| `The event "<event>" holds an object of the app. Give its fields only booleans, numbers, text, vectors, colors, lists and maps.` | Raised by [`node:emit`](#nodeemitevent-fields), as its section explains. |
| `This "haylen.UiTransform" was already released.` | Raised by [UiTransform](#uitransform), as its section explains. |
| `The offset of a UI transform needs finite coordinates.` | Raised by [UiTransform](#uitransform), as its section explains. |
| `The scale of a UI transform needs finite coordinates.` | Raised by [UiTransform](#uitransform), as its section explains. |
| `The opacity of a UI transform is a finite number.` | Raised by [UiTransform](#uitransform), as its section explains. |
| `The tint of a UI transform needs finite channels.` | Raised by [UiTransform](#uitransform), as its section explains. |
| `The ease of a theme transition must be four numbers of a cubic Bezier, such as {0.2, 0, 0, 1}.` | Raised by `ui.setTheme` for an `ease` whose list holds another value. |
| `The ease of a theme transition must keep its first and third numbers from 0 to 1, since time moves only forward.` | Raised by `ui.setTheme` for an `ease` out of range. |
| `The forced colors of the UI are a table of the eight colors that a system forces, such as {canvas = '#FF000000', canvasText = '#FFFFFFFF', ...}. Leave it out to follow the system.` | Raised by `ui.setForcedColors` for another value. |
