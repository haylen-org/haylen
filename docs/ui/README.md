# 🪟 UI

The UI draws the interface players see and the tools developers use, in design units, inside the safe area and with themes. Read [UI](ui.md) first, whose start is a whole small app, and [Navigation](navigation.md) after it. The other guides each go deeper into one part, so read them when a screen needs that part.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Native views | How a GUI shows a view of a plugin, such as a map or a web page, with the `nativeView` node: its placeholder, how the view follows the node in every frame, the parts of the view that the GUI keeps for the pointer, how long a view lives and what each platform provides. | [`native-views.md`](native-views.md) |
| Navigation | How an app moves between its screens: a frame whose bars stay, stacks that push and pop screens in its middle, tabs that keep their stacks, a list and its detail that collapse into one stack on a phone, presentations that open a new flow, the system back and deep links. | [`navigation.md`](navigation.md) |
| Pointer and gestures | How a GUI decides which node a mouse, a finger or a pen reaches: the display list of every GUI, hit tests, nodes that let the pointer through, the gesture arena where taps, long presses, drags, claims and scrolls compete for a pointer, and hovering pointers. | [`pointer.md`](pointer.md) |
| Styles | How a node gets its look: the parts of each kind, the layers of the theme, its variants, its classes and the own style of the node, the blocks of states and conditions, text values that pass to the nodes inside and what a change of a style costs. | [`styles.md`](styles.md) |
| Text editor | How the editor of long documents lays out only the lines that show, edits with several carets, numbers its lines and keeps the state of every document it showed. | [`text-editor.md`](text-editor.md) |
| Text input | How text fields edit through the native text input of each platform, with input methods, composition and on-screen keyboards, and what each platform does. | [`text-input.md`](text-input.md) |
| Tools | How to build tools and editors: data grids of any number of rows whose columns the person filters, sorts, resizes, moves, pins and edits in place, tree tables that load the children of an item as it opens, timelines of tracks with clips, keys and a playhead, charts of lines, areas, bars, points and histograms that zoom and pan, inspectors that edit the properties of an object with undo and redo, command palettes that find and run commands from the keyboard, and media views that show an image, play a sound with its waveform or play a video with its controls, picked by the type of a file. | [`tools.md`](tools.md) |
| UI | How to build a GUI step by step: mount it, lay it out, place it in the safe area, react to the player, theme it, move the focus with every device, share the screen with the game and scroll long lists. | [`ui.md`](ui.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.ui` | The 82 component kinds of retained GUIs with their properties and events, layout and anchors, glass surfaces, themes and styles, focus and navigation, accessibility, long collections, screens with their stacks, tabs, splits, presentations, messages and routes, and the types `Gui`, `UiCollection`, `UiCell`, `UiTransform`, `NavigationStack`, `NavigationTabs`, `NavigationSplit`, `Presentation`, `Message` and `Router`. | [`lua-api/ui.md`](../lua-api/ui.md) |
