# 📖 `haylen.accessibility`

The module `haylen.accessibility` follows the accessibility settings of the system: how large the user wants text, whether they want less motion, higher contrast or less transparency, which colors the system forces, and whether a screen reader runs. It also opens the UI to screen readers, which read the elements of every GUI aloud and act on them. Use it to calm the motion of an app, to pick a theme with stronger colors, to announce what changed and to check what a screen reader reads. The [UI guide](../ui/ui.md#accessibility-settings) explains how the UI follows these settings on its own.

```lua
local accessibility = require('haylen.accessibility')
```

The platform reports the settings when the app starts and whenever the user changes them. The engine publishes each change once, at the start of the next frame, as the [event](#events) `accessibilitySettingsChanged`.

## Functions

### accessibility.settings()

Returns a new table with the settings, as the app last heard of them at the start of a frame. A platform without a setting reports its default, as the [platforms](#platforms) section lists.

| Field | Type | Meaning |
| --- | --- | --- |
| `textScale` | number | How much larger the system draws body text of 16 points than its normal size. The value `1` is the normal size, and the larger text sizes of a phone give values such as `1.3`. Some systems grow large text less than small text, so [`accessibility.scaleText`](#accessibilityscaletextpoints-family) gives the size of text of any size. |
| `reducedMotion` | boolean | Whether the user wants less motion, such as no sliding, zooming or parallax. |
| `highContrast` | boolean | Whether the user wants higher contrast between colors. |
| `reducedTransparency` | boolean | Whether the user wants opaque surfaces instead of translucent ones. |
| `screenReader` | boolean | Whether a screen reader runs. A screen reader reads the interface aloud and moves through it with its own gestures. |
| `doubleClickInterval` | number | The longest time between the two clicks of a double click of the mouse, in seconds. The person sets it on Windows and macOS, and it is `0.5` on the other systems. |
| `doubleTapInterval` | number | The longest time between the two taps of a finger that make a double tap, in seconds. The device tells it on Android, and it is `0.35` on the other systems. |
| `longPressDuration` | number | How long a finger rests for a long press, in seconds. The person sets it on Android, and it is `0.5` on the other systems. |
| `forcedColors` | `false` or table | The colors that the system forces on every app, such as a contrast theme of Windows, or `false` while it forces none. The table holds a [`Color`](math.md#color) for each role below. |

The forced colors are the eight colors that a contrast theme lets the person choose, named as the system colors of CSS. An app that draws with its own colors draws with these while they are on, so text, links and controls keep the contrast that the person picked.

| Role | What it colors |
| --- | --- |
| `canvas` | The background of the app and of its surfaces. |
| `canvasText` | Text and icons on the background. |
| `linkText` | Links. |
| `grayText` | Disabled text and controls. |
| `highlight` | The background of what is selected or holds the focus. |
| `highlightText` | Text on the highlight. |
| `buttonFace` | The background of buttons and other controls. |
| `buttonText` | Text and icons on buttons and other controls. |

```lua
local accessibility = require('haylen.accessibility')
local tween = require('haylen.tween')

local function slideIn(panel)
    if accessibility.settings().reducedMotion then
        panel.x = 0
        return
    end
    tween.to(panel, 0.4, {x = 0}, {ease = 'cubicOut'})
end
```

```lua
local accessibility = require('haylen.accessibility')

local forced = accessibility.settings().forcedColors
local background = forced and forced.canvas or '#20242C'
local text = forced and forced.canvasText or '#F4F1E8'
```

### accessibility.scaleText(points, family)

Returns the size in points that the system draws text of `points` points in a family of text, by the text size of the system. Some systems grow small text by the whole text size and large text less, such as Android from version 14, and Apple platforms give each text style a table of its own, so the size depends on the size of the text and on its family. The UI scales the type scale of its themes the same way. Text between two sizes that the system was measured at takes the line between them, and text outside them keeps the ratio of the nearest one.

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | number | | The size of the text at the normal text size, 0 or larger. |
| `family` | string | `'body'` | The family of the text: `'display'`, `'headline'`, `'title'`, `'body'`, `'label'` or `'caption'`. |

A size that is negative or not a number raises `The text size is not a number of points that is 0 or larger. Pass the size of the text in points, such as 16.`, and an unknown family raises the error of a bad argument that names it.

```lua
local accessibility = require('haylen.accessibility')

local bodySize = accessibility.scaleText(16)
local titleSize = accessibility.scaleText(34, 'display')
```

### accessibility.announce(text, options)

Asks the screen reader to say `text`, after what it says now. Use it for a change that shows nowhere a reader moves to. Where no screen reader runs, nothing is said. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `interrupt` | boolean | `false` | Stops what the screen reader says, and says the text at once. |

An empty text raises `An announcement needs a text.`, and an unknown option raises `Unknown option "<key>".`. Bytes of `text` that are not UTF-8 are said as U+FFFD, the character that the UI draws for them too.

```lua
local accessibility = require('haylen.accessibility')

accessibility.announce('Level 3 is ready.')
accessibility.announce('Game over.', {interrupt = true})
```

### accessibility.elements()

Returns the elements of the [screen reader tree](#screen-readers) of the last frame, as a list of tables in the order a screen reader moves through them. The UI builds the tree only while a screen reader asks for it or `accessibility.setTreeEnabled(true)` turned it on. The list is empty before the first frame that built it.

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | integer | The id of the element. It stays the same while its node lives, and no two GUIs share one. |
| `parent` | integer | The id of the element that holds it, or `0` at the top. |
| `role` | string | What the element is: `'group'`, `'text'`, `'heading'`, `'image'`, `'button'`, `'checkBox'`, `'switch'`, `'radioGroup'`, `'radioButton'`, `'tabList'`, `'tab'`, `'slider'`, `'textField'`, `'comboBox'`, `'progressBar'`, `'list'`, `'menu'`, `'menuItem'`, `'scrollArea'`, `'link'`, `'dialog'`, `'alert'` or `'playArea'`. |
| `roleDescription` | string | The name of the role that a screen reader says in place of the name of `role`, such as `'Gauge'`, which the app or a plugin gives the element, or an empty string. |
| `label` | string | What the screen reader says the element is. |
| `value` | string | What the element holds, such as the number of a slider or the text of a field. |
| `hint` | string | What the element does, which screen readers say after a pause. |
| `bounds` | `Rect2D` | The part of the element that shows, in design units. An element that a scroll area hides has a line without area on the edge of the area toward it. |
| `disabled`, `checked`, `selected`, `focused`, `expanded`, `busy` | boolean | The states of the element. |
| `clipsChildren` | boolean | Whether the element cuts the elements under it to its bounds, as an area that scrolls does. |
| `sideways` | boolean | Whether the content of an area scrolls from side to side, and not up and down. |
| `mirrored` | boolean | Whether the content of such an area starts at its right end and goes on toward the left, as in an interface that reads from right to left. |
| `actions` | list of strings | What a screen reader can do with it: `'focus'`, `'activate'`, `'increment'`, `'decrement'`, `'setSelection'`, `'replaceText'`, `'longPress'`, `'scrollIntoView'`, `'scrollForward'` and `'scrollBackward'`. |
| `live` | string | How a screen reader tells a change of its label or value: `'off'` until the person reaches it, `'polite'` after what the reader says now, or `'assertive'` at once. |
| `nativeView` | integer or `nil` | The number of the view of a [`nativeView`](ui.md) node that the platform shows itself, whose own elements a screen reader reaches inside this element, present only for such a node. |
| `itemCount` | integer or `nil` | How many items a list has, also those that it holds no element of, present only for a `collection`, a menu and an element with the role of a list. |
| `itemsShown` | string or `nil` | Which items the list shows in the language of the app, such as `'11 to 20 of 200'`, present only next to `itemCount`, and empty for a list that holds an element of every item. |
| `itemPlace` | integer or `nil` | The place of an item in the list around it, counted from `1`, present only for an item. |
| `scrollPosition` | number or `nil` | Where the content of an area that scrolls stands, from `0` at its start to `1` at its end, present only while the content is longer than the area. |
| `scrollShown` | number or `nil` | The share of its content that the area shows, present only next to `scrollPosition`. |
| `text` | table or `nil` | The text of `value` as a screen reader moves through it, present only for an element whose characters a reader moves through, such as a field. |

The table `text` counts places among the characters of the value from `0`, as the selections of [text fields](input.md#inputedittextoptions) count them, where a character is a letter with its marks, such as an emoji or an accented letter made of several code points.

| Field | Type | Meaning |
| --- | --- | --- |
| `characters` | integer | How many characters the value has. |
| `wordStarts` | list of integers | The characters where words start. |
| `lineStarts` | list of integers | The characters where the lines start as they show. |
| `selectionStart`, `selectionEnd` | integer | The selection of a field, which is its caret when both are equal. |

```lua
local accessibility = require('haylen.accessibility')

accessibility.setTreeEnabled(true)
for _, element in ipairs(accessibility.elements()) do
    print(element.role, element.label, element.value)
end
```

### accessibility.focused()

Returns the id of the element that holds the focus in the last tree, or `nil` when none does.

```lua
local accessibility = require('haylen.accessibility')

local focused = accessibility.focused()
for _, element in ipairs(accessibility.elements()) do
    if element.id == focused then
        print('The focus is on ' .. element.label .. '.')
    end
end
```

### accessibility.perform(id, action, options)

Asks the element `id` for an action, the way a screen reader does. The UI performs it at its next frame, and an element that is no longer there ignores it. Tests use it to drive the UI as a screen reader would. An unknown action raises `The accessibility action "<action>" is unknown. It is "focus", "activate", "increment", "decrement", "setSelection", "replaceText", "longPress", "scrollIntoView", "scrollForward" or "scrollBackward".`.

| Action | What it does |
| --- | --- |
| `'focus'` | Moves the focus of the UI to the element. |
| `'activate'` | Presses the element, as the accept button does. |
| `'increment'`, `'decrement'` | Raises or lowers a slider or a stepper. |
| `'setSelection'` | Selects the characters of the text of the element from `selectionStart` to `selectionEnd`, or puts its caret there when both are equal. |
| `'replaceText'` | Replaces the characters from `selectionStart` to `selectionEnd` with `text`. |
| `'longPress'` | Presses the element long, as a finger that rests on it does. The innermost node around it that listens to [`longPress`](ui.md#long-presses-and-double-clicks) hears it, or the context menu around it opens. |
| `'scrollIntoView'` | Scrolls every area around the element until the element shows. |
| `'scrollForward'`, `'scrollBackward'` | Scrolls the area by a page, as long as what it shows, toward the end or the start of its content. |

The table `options` takes the places among the characters of the [text of the element](#accessibilityelements), which count from `0`. An unknown key raises `Unknown option "<key>".`, and a selection that starts after it ends raises `The selection of an accessibility action starts after it ends. Pass a "selectionStart" that is not past "selectionEnd".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `selectionStart` | integer | `0` | The first character of the selection. |
| `selectionEnd` | integer | `selectionStart` | The character after the last one of the selection. |
| `text` | string | `''` | The text that `'replaceText'` puts in place of the selection. |

```lua
local accessibility = require('haylen.accessibility')

for _, element in ipairs(accessibility.elements()) do
    if element.label == 'Play' then
        accessibility.perform(element.id, 'activate')
    elseif element.text then
        accessibility.perform(element.id, 'replaceText', {selectionStart = 0, selectionEnd = element.text.characters, text = 'Ana'})
    end
end
```

### accessibility.setTreeEnabled(enabled)

Turns on the building of the tree in every frame, also while no screen reader asks for it, such as for tests and tools. It starts off.

```lua
local accessibility = require('haylen.accessibility')

accessibility.setTreeEnabled(true)
```

### accessibility.treeEnabled()

Returns whether `accessibility.setTreeEnabled` turned the tree on.

```lua
local accessibility = require('haylen.accessibility')

print('The tree is on:', accessibility.treeEnabled())
```

### accessibility.setOutputMirrorEnabled(enabled)

Turns the mirror of the outputs on or off, which reads the GUIs on each [output](display.md#output) in the window of the app on iOS and iPadOS, as [Screen readers](#screen-readers) describes. It starts as the key `accessibility.outputMirror` of `haylen.json` says, which is on by default. Other platforms ignore it, since their screen readers reach the window of each output.

```lua
local accessibility = require('haylen.accessibility')

-- The external display shows a slideshow that the person on the device does not control.
accessibility.setOutputMirrorEnabled(false)
```

### accessibility.outputMirrorEnabled()

Returns whether the mirror of the outputs is on.

```lua
local accessibility = require('haylen.accessibility')

print('The outputs are mirrored:', accessibility.outputMirrorEnabled())
```

### Screen readers

The UI of [`haylen.ui`](ui.md) draws itself, so the engine describes it to screen readers. While a screen reader asks for it, the GUIs build a tree of elements as they draw. The engine hands the platform the whole tree once and then only the elements that changed and the ids of those that went away, so a menu that stays as it is costs nothing beyond the drawing and a window that moves sends only itself, since every element lies in the content of its parent.

- **Kinds.** Every kind of component describes itself with its role, label, value and state. A `button` is a button labeled by its text. A `toggle` is a switch that is checked or not. A `slider` is a slider with its value. A `textField` is a text field with its text, and a `secretField` one with a bullet for each character, each labeled by its placeholder, or by the label of the `formField` around it, which names the first control inside the form field. A `numberField` reads as a `textField` does, and every editor of an `inspector` by the label of its property, with the part that it edits after it, such as `Position, X`. A `progress` is a progress bar with its percentage. A `label` and a `richText` are text without their markup. A `pageHeader` and a `sectionTitle` are headings. An `alert` and a [message](ui.md#uishowmessageoptions) are alerts, a `dialog` and a `window` are dialogs, a `list`, a `table`, a `tree` and a `slotGrid` are lists, whose slots are buttons that read their `accessibilityLabel` and their count, a `carousel` holds a slider that tells the page that shows and how many there are and turns them, and a `scroll` and a `collection` are scroll areas that hold the elements of what they show.
- **Parts.** The options of a `radioGroup` and the segments of a `segmentedControl`, which are radio buttons with the picked one checked, the tabs of `tabs`, the rows of a `list`, a `tree` and a `table`, the headers of an `accordion` and the buttons of a `dialog` are elements of their own. The popup of a `combo`, a `menuButton` and a `contextMenu` is a menu that holds its items as menu items, the days of the calendar of a `datePicker` and the cells of the clock of a `timePicker` are buttons named by the date or the time they pick, and every link of a `richText` is a link inside the text, read by the words it covers, which a screen reader activates as a tap does. A row of a table reads its cells separated by commas, and a row of a tree tells whether it is open. Every interactive cell of a `collection`, a `dataGrid` and a `treeTable` is one button. Its label joins the texts, the pictures with an `accessibilityLabel` and the other named parts of the cell in the order in which they draw, separated by commas and each name once, and an `accessibilityLabel` on the template of the cell takes the place of all of them. The button reads as selected while its item is selected and, in a tree table, as expanded while its row is open. A screen reader activates it as a press does, and the controls inside a cell stay elements of their own.
- **Native views.** A [`nativeView`](../ui/native-views.md#screen-readers) node whose view the platform shows itself is a group that names its view in `nativeView`, and a screen reader reaches the elements of the view inside it, in the place of the node.
- **Surfaces.** The GUIs on a [surface of a render target](ui.md#uinewsurfaceoptions) join the tree where the app shows its target on the screen, which [`surface.screenCorners`](ui.md#surfacescreencorners) tells, such as the corners of a panel of a 3D world that the camera projects. Each element covers the box on the screen that holds its corners through the perspective of the panel, a screen reader acts on it through the focus of the surface, and the element that holds the focus of the surface that [holds the keys](ui.md#surfacefocused) holds the focus of the screen reader. A surface that shows nowhere on the screen, or whose [`decorative`](ui.md#surfacedecorative) is `true`, gives no elements.
- **Outputs.** The GUIs on the surface of an [output](display.md#output) form a tree of their own, which the engine builds while the platform wants it in the window of the output and hands over in the pixels of the target of the output, so a screen reader reads them in that window and acts on them through the focus of the surface. A decorative surface gives none, and the tree empties once the surface ends. Each platform holds the tree in the window of the output: an accessibility view over the content of the window on macOS, the root that the window answers to UI Automation on Windows, a frame of the app next to the window of the app on the accessibility bus of Linux, the virtual views of the surface of the presentation on Android and a mirror of the elements over the canvas of the window of the output on the web. On an iPhone and an iPad, UIKit shows an output in the window of an external display, which takes no input, and VoiceOver and Switch Control reach no element there ([`windowExternalDisplayNonInteractive`](https://developer.apple.com/documentation/uikit/uiscenesession/role-swift.struct/windowexternaldisplaynoninteractive), [Presenting content on a connected display](https://developer.apple.com/documentation/uikit/presenting-content-on-a-connected-display)). So there the window of the app mirrors the elements of each output, as one group for each output after the elements of the window, labeled `On the external display`, and the screen reader moves to them, presses them and adjusts them in the window of the app, which reaches the output through the focus of its surface. The elements of the mirror take no area of the window, so exploring the window by touch never lands on them. The text of the key `haylen.ui.outputMirror` of the [texts of the interface](../core/localization.md#texts-of-the-interface) labels the groups in the current language. The mirror is on by default, and [`accessibility.setOutputMirrorEnabled`](#accessibilitysetoutputmirrorenabledenabled) and the key `accessibility.outputMirror` of [`haylen.json`](../reference/haylen-json.md#input-and-ui) turn it off. Only iOS and iPadOS mirror the outputs, since every other platform holds the elements of an output in the window of the output, where its screen reader reaches them.
- **Containers.** Containers are no elements, so their children join the element around them. An `image` or an `icon` is decorative until it has a label. A scroll area without a control inside, such as a page of text, [takes the focus itself](ui.md#scrolling-with-the-focus) and reads as focused.
- **Properties.** The [common properties](ui.md#common-properties) `accessibilityLabel`, `accessibilityHint`, `accessibilityRole`, `accessibilityRoleDescription`, `accessibilityLive` and `accessibilityHidden` give a node the label, the hint, the role, the name of its role and the live setting that screen readers take instead of what its kind describes, or leave the node and its children out. A node with a label or a role of its own is an element even when its kind is not, such as a `card` that stands for one thing. A disabled node is disabled for screen readers too. A tooltip is the hint of its node, unless the node has a hint of its own. A control that has no other name, such as a button with an icon alone, takes its tooltip as its label instead, so a reader says it once.
- **Place.** An element covers only the part of its node that shows. A scroll area hides the rest, so exploring the screen by touch, the outline of the screen reader and the taps of UI tests find only what shows. A node scrolled out of sight keeps its element as a line without area on the edge of the scroll area toward the node. A screen reader still moves to it or acts on it, such as pressing a button, and the focus that follows scrolls it into view. Where elements lie over each other, a finger that explores the screen finds the one on top, such as a button that a GUI draws over a native view. On iPhones, iPads, Mac Catalyst and the Apple TV the system asks the app for that element from version 18, and from version 2 on Apple Vision Pro. Older systems take the first element in the order of the reader instead.
- **Scrolling.** An area that scrolls, such as a `scroll`, a `collection`, the lines of a `textArea` or the body of a `dialog`, offers `'scrollForward'` while its content goes on toward the end and `'scrollBackward'` while it goes on toward the start. Every element inside a `scroll` or a `collection` offers `'scrollIntoView'`, also a text that takes no focus. A page is as long as what the area shows and moves at once, so the reader reads content that rests. A `collection` keeps one more line of items on each side of what it shows, so the item after the last one that shows has its element before the reader moves there, and a reader walks a list of any length item by item. A `collection`, a `dataGrid` and a `treeTable` tell how many items they have and each item its place, and so does every element with the role of a list or a menu, such as a `list`, a `table`, a `tree`, a `slotGrid` and a container that the app gives the role `'list'`, as the lists of the systems do: TalkBack says them as it enters the list and moves through it, and VoiceOver says which items show after a page, such as `11 to 20 of 200`, in the words of the key `haylen.ui.itemsShown` of the [texts of the interface](../core/localization.md#texts-of-the-interface). Narrator and Orca read the place of an item and the count of its list, and so do the screen readers of the browser for a menu and for the items that hold texts. ARIA gives a button no place, so there an item that a press activates tells none, as AppKit has none for an element of an app. In TalkBack, two fingers that swipe scroll the content as a finger does, and TalkBack asks for the next page itself as it moves past the last item. In VoiceOver on a touch screen, three fingers that swipe ask for a page of the nearest area around the element that scrolls that way. On a Mac, VoiceOver scrolls an area through the scroll bar that the engine gives it, also while the app shows none. The bar of a `collection` says which items show, in the same words as after a page on an iPhone. An element that VoiceOver focuses as its cursor moves there comes into view, a text as well as a control, so the elements after it are there for the next move. That needs the option of VoiceOver that keeps the keyboard focus with its cursor. Narrator scrolls through the scroll patterns of UI Automation, Orca brings an element into view through AT-SPI, and on the web Page Up and Page Down scroll the area around the element that holds the focus. On an iPhone or an iPad, three fingers that swipe under VoiceOver page the area the way that the lists of the system go: a swipe up goes on, a swipe to the left shows what lies to the right, and one to the right shows what lies to the left. So a swipe to the left goes on in a shelf that reads from left to right, and back in a `mirrored` one. On a Mac the bar of a sideways area counts from its left end in every language, as the bars of the system do.
- **Focus.** The focus stays in step. The element of the control that holds the focus of the UI holds the focus of the screen reader. A screen reader that moves its focus to an element, presses it or adjusts it moves the focus of the UI there. So the player who listens and the player who looks share one focus. The element of the control that holds the focus of the UI also reads as focused, as a native control with the keyboard focus does, so assistive technologies and UI tests read where the focus is: through the input focus of its virtual view on Android, which UIAutomator finds with `By.focused(true)`, the focused attribute of AppKit on macOS, which XCUITest reads as `hasKeyboardFocus`, the keyboard focus of UI Automation on Windows, the focused state of AT-SPI on Linux and the focus of the mirror on the web. On UIKit, on the Apple TV, an iPad, visionOS and Mac Catalyst, the element is the focused item of the focus system, which XCUITest reads as `hasFocus` and as `hasKeyboardFocus` on a Mac. The engine keeps that focus on the element: the remote, the keys and the gamepads move the focus of the UI as plain input, and the focus system never moves it by itself. The system draws no halo around the element, since the UI draws its own focus. An iPhone moves no focus of UIKit, so there the element reads no focus.
- **Live elements.** An element whose `live` is `'polite'` or `'assertive'` tells every change of its label or value as it happens, such as a score or the status of a download, through the live regions of the platform where it has them and through an announcement of the label and the value elsewhere. An `alert` is assertive, a node is live through its `accessibilityLive`, and a message, which the UI announces as it comes on screen, is not live.
- **Text.** An element whose characters a reader moves through hands the screen reader the places where its characters, words and lines start and its selection, so a reader moves through a field by character, word and line and selects or replaces its text, which reaches the UI as `'setSelection'` and `'replaceText'`. A `textEditor`, a `codeEditor` and a `richTextEditor` hand the lines that show and a page around them, with the caret among them, since a long document read whole would be far more than a person listens to at once. The lines follow as the reader moves the caret or asks for a page, and a new text takes the place of the lines that the reader read. A `textField`, a `secretField` and the other fields hand their characters as they show, a word starting at a character that is no space after a space, and their lines as they wrap. A selection starts the editing of the field and selects the characters, and a new text replaces the text of the field as a value that the system filled in does, which the app hears as `change`. How far each screen reader takes it, the table below says.
- **Error screen.** The error screen, which the engine draws without the UI, reads as a dialog: its title is a heading, the details of the app, the message, the file and line, the source around the error and the stack are texts, and its buttons are buttons that screen readers press and focus.

```lua
local ui = require('haylen.ui')

-- The icon button has no text, so its label tells screen readers what it does.
ui.mount(ui.column{
    ui.button{text = 'Play', autofocus = true},
    ui.button{icon = 'ui/gear.png', variant = 'icon', accessibilityLabel = 'Settings', accessibilityHint = 'Opens the options of the game.'},
})
```

| Platform | Screen readers |
| --- | --- |
| macOS | VoiceOver and every assistive technology of AppKit, such as Accessibility Inspector. A view over the view of the app serves the elements as `NSAccessibilityElement` objects, with the roles, values and actions of AppKit. The engine builds the tree once an assistive technology asked the view for its elements, or while VoiceOver runs. Announcements go through `NSAccessibilityAnnouncementRequestedNotification`, which also say the changes of live elements, since AppKit has no live regions. An element with text gives AppKit its length, its selection, its lines, its characters and the text of any range, in the UTF-16 units of AppKit, so VoiceOver moves through it by character and line and finds its words in the text itself, and a field takes the selection and the value that VoiceOver sets. The engine knows where an element lies and not where each of its characters lies, so every range of a text lies in the frame of its element. |
| iOS, iPadOS, tvOS and Mac Catalyst | VoiceOver, Switch Control and the accessibility audits of Xcode. A view over the view of the app serves its elements as `UIAccessibilityElement` objects with the traits of UIKit. Sliders and steppers are adjustable, and a play area allows direct interaction, so a game takes its touches while VoiceOver runs. The engine builds the tree once an assistive technology asked the view for its elements, or while VoiceOver or Switch Control runs. Announcements go through `UIAccessibilityAnnouncementNotification`, which also say the changes of live elements, since UIKit has no live regions. An element asked to scroll hands the page to the nearest area around it, and the engine posts `UIAccessibilityPageScrolledNotification` once the page shows. An element that takes no focus comes into view once VoiceOver moves to it. VoiceOver moves through the value of an element by its own characters and words. UIKit takes a selection or a new text only from a view that edits text itself, so VoiceOver neither selects in nor replaces the text of an element of the engine, and a person edits a field through the keyboard that the field opens. |
| Android | TalkBack, Switch Access and every accessibility service. An `ExploreByTouchHelper` of AndroidX serves virtual views for the surface of the app, with the classes of the Android widgets for the roles. Each element keeps the id of its virtual view while it stays in the tree, as a view keeps its id, so a node that a service or a UI test holds keeps describing its element while elements before it come and go, and the node of an element that left the tree is gone. An area that scrolls holds the nodes of its items, as a list of Android does, so a service that goes up from an item finds what scrolls it, asks it for a page and hears the event of the scroll. So services explore by touch, click, scroll areas and sliders and move their accessibility focus, which moves the focus of the UI. The engine builds the tree while an accessibility service runs, or once one asked for the views. Announcements go through a virtual view that is a live region, polite, or assertive when the announcement interrupts. A live element is a live region of its own. An element with text holds its value as the text of its node with its selection in UTF-16 units, and moves through its characters, words and lines as TalkBack asks, from the caret of a field, which follows along or grows the selection, or from where TalkBack last stood in another text. TalkBack selects in a field that takes a selection and sets the whole text of a field that takes a new text. |
| Web | Every screen reader of the browser. The page keeps a mirror of the UI over the canvas without showing it, where every element is an element of the page with its ARIA role, name, value and states. Clicking, focusing or pressing an arrow key on an element of the mirror performs the action in the UI. A focus that moves in the UI moves the focus of the page along while that focus is inside the mirror. Browsers never tell whether a screen reader runs, so the engine builds the tree all the time. Announcements go through two live regions, polite and assertive. A live element is a live region of the page whose text is its label and its value. An element whose text a reader selects or replaces holds a text area with its value and its selection, where the screen reader selects and types and the engine hears the selection and the new text. Browsers give a page no way to tell the screen reader where the characters, words and lines of a text start, so screen readers move through the text area by their own. |
| Windows | Narrator and every client of UI Automation, such as Inspect. The window of the app serves providers when UI Automation asks it for its root: a root provider for the window, whose own provider gives the name and the place, and one provider for each element, which keeps its id across frames. The elements answer on the threads of UI Automation, so a reader never waits for a frame of the app. Windows itself answers for the title bar and for the window of a native view, and asks the thread of the window for it, so those answers come between two frames. Each provider has the control type of UI Automation for its role and the patterns of its kind. Buttons invoke, and check boxes and switches toggle. Sliders and progress bars give their number through the range value pattern and their text through the value pattern, where a new value moves them a step toward it. Narrator reads that text, since it would say the number as a share of a range that the engine does not know. Fields give their text through the value pattern. An element with text also serves the text pattern of UI Automation over its value, in the UTF-16 units of Windows, with its selection, its visible text and the range of its whole text. Its ranges move by the characters, the words and the lines of the element, and pages and documents take the whole text. A range gives its text, finds a text inside it and compares its ends with another range. The engine knows where an element lies and not where each of its characters lies, so every range lies in the frame of its element. Selecting a range selects its characters in a field that takes a selection. A field that takes a new text tells that it can be edited, and setting its value replaces its whole text. Tabs and radio buttons are selection items, where the radio button that is checked is the selected one, and an item that becomes selected raises the event of its selection, so Narrator says that it was picked. Combo boxes expand and collapse. The engine raises the events of the focus, of the structure and of the names, values and states that change, and the events of the text pattern when the text or the selection of an element changes. It builds the tree while the screen reader flag of the system is on, or once a client asked the window for its elements. Announcements go through the notifications of UI Automation, after what the screen reader says, or at once when the announcement interrupts. A live element is a live region of UI Automation with its live setting, polite or assertive, and raises the event of a changed live region when its label or value comes or changes, which Narrator then says. |
| Linux | Orca and every assistive technology of AT-SPI, the protocol of the accessibility bus of D-Bus. The engine serves it with the GDBus of GIO, which it loads at run time. The app is an application of the registry of the bus with a frame for its window and one for the window of each output, whose children are the elements of the GUIs that show there. Each element has the role, the name, the description and the states of AT-SPI, and the interfaces that its kind takes. Every element is a component that tells its place on the screen, takes the focus and finds the element under a point. The elements with actions click, increment and decrement through the action interface. Sliders and progress bars give their number and its text through the value interface, where setting a new value moves them a step toward it. An element with text, and a field that takes a selection or a new text even while it is empty, serves the text interface, which counts places in code points as AT-SPI does: its text, its characters, its words, its lines, its caret and its one selection, where a sentence is the whole text and a paragraph ends at a break of a line. A reader moves the caret and selects through it in a field that takes a selection, and the engine turns the places into whole characters, so a letter with its marks or an emoji is never cut. A field that takes a new text also serves the editable text interface, where a reader sets the whole text, inserts text at a place or deletes a range, while copying, cutting and pasting do nothing, since the engine does not reach the clipboard of the reader. The engine knows where an element lies and not where each of its characters lies, so every range of a text lies in the frame of its element, no character lies under a point, and the text has no attributes. The value of an element that serves neither the value nor the text interface, such as the choice of a combo box, comes before its hint in its description. The engine announces the elements that join or leave, the names, descriptions, values and states that change, the text that leaves and joins a text, its caret and its selection, and every move of the focus, as the events of AT-SPI. It builds the tree while the bus reports an assistive technology or a screen reader, or once one asked for the elements of the window. Announcements go through the announcement event of the window, polite, or assertive when the announcement interrupts, and so do the changes of live elements, since AT-SPI has no live regions outside a document. Without GIO or an accessibility bus nothing happens. |

Every role reaches the screen readers of every platform as the role that the platform has for it. A `'menu'` is a menu of AppKit, UI Automation, AT-SPI and ARIA, and on Android the list that the popup menus of Android show, while UIKit has no trait of a menu, so VoiceOver reads its items as a group. A `'scrollArea'` is a scroll area of AppKit, a pane of UI Automation, a scroll pane of AT-SPI and a scroll view of Android, while UIKit and ARIA have no role of an area that scrolls, so it reads as a group there. A `'link'` is a link of AppKit, UIKit, AT-SPI and ARIA and a hyperlink of UI Automation that Narrator invokes, while no class of Android describes a link that stands alone, so TalkBack reads it as a text that activates.

UIKit and TalkBack have no role for a menu item, so an item of a menu reads as a button there.

An element offers the action `'longPress'` where a node around it listens to `longPress` or a `contextMenu` lies around it, and the table of [long presses](ui.md#long-presses-and-double-clicks) tells how each screen reader gives it.

A role of its own is a name that the app or a plugin gives an element on top of the role that behaves like it, such as a slider that reads as a gauge or a button that reads as a chess piece. The element keeps its role, so it still takes the actions and the states of that role, and the screen reader says the name in place of the name of the role. A node takes one through `accessibilityRoleDescription`, an element that a node draws itself through the key `roleDescription` of [`gui:describeElements`](ui.md#guidescribeelementsid-elements), and an element of a plugin through the field `roleDescription` of the elements of the [plugin contract](../reference/contract.md). The name speaks to people, so it comes from the [texts of the app](localization.md#language-tables) in the current language.

| Platform | Where the name of the role goes |
| --- | --- |
| macOS | The `accessibilityRoleDescription` of the element of AppKit. |
| iOS, iPadOS, tvOS and Mac Catalyst | Nowhere. UIKit has no public way to name the role of an element, so VoiceOver says the trait of the role. |
| Android | The role description of the node of AndroidX, which TalkBack says in place of the class of the widget. |
| Web | The `aria-roledescription` of the element of the mirror. |
| Windows | The localized control type of UI Automation, which Narrator says in place of the name of the control type. |
| Linux | The localized role name of AT-SPI, which Orca says in place of the name of the role. |

ARIA makes the children of a button, a check box, a switch, a radio button, a tab, a slider, a progress bar and an image presentational, so a screen reader reads such an element as one, and its children are not elements of their own on the web.

On the web, the mirror moves an element among its siblings or to another parent with `moveBefore` of the DOM, which keeps the focus of the page on an element that moves. Chrome and Edge from version 133 and Firefox from version 144 have it. Safari on macOS and iOS and older versions of the other browsers lack it, so there the mirror moves the other siblings around the element with the focus, which keeps it, while an element with the focus that moves to another parent loses the focus of the page, which goes back to the body of the page. The mirror never gives the focus back by itself, since a focus that the page moves on its own would make the screen reader speak again.

### What follows the settings

The engine follows the settings on its own where it can, and leaves the rest to the app.

- The UI scales its text by the text size of the system for each family of its type scale, until the app sets a scale with [`ui.setTextScale`](ui.md#uisettextscalescale). It draws the high contrast theme of its theme with `highContrast`, and draws the surfaces of its theme opaque with `reducedTransparency`, as the [UI guide](../ui/ui.md#accessibility-settings) describes.
- Tweens and scene transitions that opt in with their option `reducedMotion` shorten or skip their motion while `reducedMotion` is on, as the options of [tweens](tween.md#options) and [transitions](scene.md) describe. The others keep their motion, since only the app knows which motion carries meaning.
- The post-processing of world canvases shows how players with a deficiency of color vision see the app, or corrects for it, with the options `colorVision` and `correctColorVision` of [`haylen.graphics2d`](graphics2d.md#graphics2dbeginworldcamera-options). An app offers that as a setting of its own.
- The cameras, the effects, the texts and the GUIs of a 3D world follow the settings as the guide of [accessibility in 3D](../3d/accessibility.md) describes.

```lua
local scene = require('haylen.scene')
local tween = require('haylen.tween')

local logo = {y = 0}
tween.to(logo, 0.6, {y = 200}, {ease = 'backOut', reducedMotion = 'skip'})
scene.replace(require('scenes.menu'), {duration = 0.5, effect = 'slideIn', reducedMotion = 'shorten'})
```

### Platforms

| Platform | Text scale | Reduced motion | High contrast | Reduced transparency | Screen reader | Forced colors |
| --- | --- | --- | --- | --- | --- | --- |
| macOS | Always `1`, since macOS has no text size for apps. | The display options of the accessibility settings. | Increase contrast. | Reduce transparency. | VoiceOver. | Always `false`, since macOS forces no colors on apps. |
| iOS, iPadOS, visionOS and Mac Catalyst | Each family follows the `UIFontMetrics` of a text style at the preferred content size of the app: `display` the large title, `headline` the first title, `title` the third title, `body` the body, `label` the subheadline and `caption` the first caption. The engine reads the metrics without the rounding to the pixels of the screen that they give a value of a layout, since text takes any size. | Reduce motion. | Increase contrast. | Reduce transparency. | VoiceOver. | Always `false`, since Increase Contrast forces no colors and turns on `highContrast` instead. |
| tvOS | As on iOS, where `display` follows the first title, since tvOS has no large title. | Reduce motion. | Increase contrast. | Reduce transparency. | VoiceOver. | Always `false`, as on iOS. |
| Android | The size that `TypedValue.applyDimension` gives text in scaled pixels at the font scale of the configuration, which grows large text less than small text from Android 14 and grows every size alike before, for every family. The activity handles its changes itself, because the manifest of the template lists `fontScale` in its `configChanges`. | The animator duration scale of the global settings, whose `0` means the user removed animations. | The contrast of the UI mode on Android 14 and later, and `false` before. | Always `false`, since Android has no such setting. | Touch exploration, which TalkBack and other screen readers turn on. | Always `false`, since the contrast of Android forces no colors and turns on `highContrast` instead. |
| Web | The default font size of the browser, over its usual 16 pixels, for every size alike. The zoom of the page needs no scale of its own, since it scales the whole canvas. | The media query `prefers-reduced-motion`. | The media query `prefers-contrast: more`. | The media query `prefers-reduced-transparency` where the browser has it, and `false` elsewhere. | Always `false`, since browsers never tell it. | The system colors of CSS while the media query `forced-colors: active` matches, such as with a contrast theme of Windows. |
| Windows | The text size of the accessibility settings, for every size alike. | The animation effects of the accessibility settings. | The contrast themes. | The transparency effects of the personalization settings. | The screen reader flag that screen readers set. Narrator leaves that flag off, and Windows offers no other documented sign of it, so `screenReader` stays `false` while only Narrator runs. Narrator still reads the UI, because the engine builds the tree once a client of UI Automation asks for it. | The system colors of `GetSysColor` while a contrast theme is on. |
| Linux | The text scaling factor of the GNOME interface settings, through the settings portal, for every size alike. | The reduced motion of the appearance settings of the portal, which recent portals have. | The contrast of the appearance settings of the portal. | Always `false`, since Linux has no such setting. | The status `ScreenReaderEnabled` of the accessibility bus, which screen readers such as Orca turn on. | Always `false`, since the higher contrast of the portal forces no colors. |

The `doubleClickInterval` is the double click speed of the mouse settings on Windows and of the pointer settings on macOS. The engine reads no such setting on the other systems. The `longPressDuration` is the touch and hold delay of the accessibility settings of Android, and the `doubleTapInterval` the time that the device gives two taps there. The app hears of a new delay when it comes back from the settings. A time below a tenth of a second or above ten seconds counts as none, with a warning in the log. No other system tells apps these two times.

Every platform reports every change while the app runs, besides a change of the double click speed of macOS, which macOS announces to no app, so the engine reads it as the app starts and with every change of the other settings. A browser announces no change of its default font size or of the colors of a contrast theme that stays on, so the page reads them again whenever the person comes back to it. On Linux the engine reaches the settings portal and the accessibility bus through GIO, which it loads at run time. Without GIO, the portal or the bus the settings keep their defaults.

## Events

| Event | When | Data |
| --- | --- | --- |
| `accessibilitySettingsChanged` | One or more of the settings changed. | The table that `accessibility.settings()` returns. |

```lua
local events = require('haylen.events')

events.on('accessibilitySettingsChanged', function(settings)
    print('Text scale', settings.textScale, 'screen reader', settings.screenReader, 'forced colors', settings.forcedColors ~= false)
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `The text size is not a number of points that is 0 or larger. Pass the size of the text in points, such as 16.` | Raised by `accessibility.scaleText`, as its section explains. |
| `An announcement needs a text.` | Raised by `accessibility.announce`, as its section explains. |
| `Unknown option "<key>".` | Raised by `accessibility.announce`, as its section explains. |
| `The accessibility action "<action>" is unknown. It is "focus", "activate", "increment", "decrement", "setSelection", "replaceText", "longPress", "scrollIntoView", "scrollForward" or "scrollBackward".` | Raised by `accessibility.perform`, as its section explains. |
| `The selection of an accessibility action starts after it ends. Pass a "selectionStart" that is not past "selectionEnd".` | Raised by `accessibility.perform`, as its section explains. |
