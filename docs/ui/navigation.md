# 🧭 Navigation

This guide explains how an app moves between its screens: a frame with bars that stays, stacks that push and pop screens in the middle of the frame, tabs that each keep their own stack, a list and its detail that sit side by side on a tablet and work as one stack on a phone, presentations that open a new flow over everything, such as sheets, popovers, drawers, dialogs, alerts and action sheets, and the toasts, snackbars and banners that tell of what happened. It also explains the results of a flow, unsaved work, the system back, the routes of links and the hooks of a screen. The [`haylen.ui` reference](../lua-api/ui.md#navigation) lists every function, option and error.

## Screens, stacks and the frame

An app is built from screens. A screen is one page, such as a feed, a profile or one step of a new post. The bars around the screens, such as a tab bar, a sidebar, a top bar or the player of a music app, belong to the frame. The frame is a GUI that the app mounts once. It holds an empty node where the screens go.

A navigation stack shows screens in the area of that node. Only the top screen shows. A push puts a new screen on top, and a pop takes the top screen away. The stack plays the transition of the change inside its area, so the screens slide under the bars while the bars stay still. The frame is never built again, so its state, its focus and its scroll stay as they are.

This is a whole app. Put it in the `source/main.lua` of an app from `haylen app new`: each press of the button opens one more profile, and Back goes through them again.

```lua
local haylen = require('haylen')
local ui = require('haylen.ui')

local Profile = haylen.class('Profile', ui.Screen)

function Profile:init(name)
    self.name = name
end

-- Returns the node table of the GUI of the screen, which the stack builds the first time the screen shows.
function Profile:build()
    return ui.column{
        ui.label{text = self.name, font = 'title'},
        ui.button{text = 'Open a friend', onClick = function()
            self.stack:push(Profile('A friend of ' .. self.name))
        end},
    }
end

local frame = ui.mount(ui.column{gap = 0,
    ui.row{height = 96, ui.button{text = 'Back', onClick = ui.goBack}},
    ui.column{id = 'middle', grow = 1},
}, {sharedFocus = true})

ui.newNavigationStack{gui = frame, id = 'middle', root = Profile('Ana')}
```

A screen is a table, usually made by a class of [`haylen.class`](../lua-api/haylen.md) that extends `ui.Screen`. Its `build` method returns the node table of its GUI. The engine sets three fields on the screen: `gui` is its GUI once it is built, `stack` is the stack that holds it, and `presentation` is the presentation that shows it. A screen shares the focus with the frame, so a remote or a gamepad moves from the screen to the bars and back.

## What a stack does

A stack changes by a new list of screens. Every operation is one of these lists:

- `stack:push(screen)` adds a screen on top.
- `stack:pop()` takes the top screen away.
- `stack:popTo(screen)` takes away every screen above a screen.
- `stack:popToRoot()` keeps only the first screen.
- `stack:replace(screen)` puts a screen in the place of the top one, such as the next step of a form.
- `stack:replaceAll(list)` replaces the whole list at once, as a deep link does.

A change moves the screens only once the GUI of the screen that comes laid out and every picture it shows arrived, so no picture pops in while the screen slides or rises. Until then the screen that comes waits out of sight, and the screen that leaves stays still. A change waits half a second at most, so a picture that takes longer, or never arrives, cannot hold the app: the change then plays, and the late picture shows once it arrives. A presentation waits for its screen the same way. The time of the frame that built the screen never counts for the move, so a heavy screen moves in from its start too.

A change goes forward when the new top screen is new, and back when it was already in the stack. A forward slide comes in from the end of the reading direction, and a back slide comes in from its start. A right to left interface mirrors both. The screens of a change take no input until it ends. A change that starts while another one plays finishes the other one at once, so a fast series of taps never leaves screens halfway.

Each operation takes a transition table as its last argument, such as `{effect = 'fade', duration = 0.2}`. The built-in effects are `slide`, `fade`, `rise` and `none`. A `rise` brings the screen up from the bottom of the screen, which suits a player that opens over a list. While the system asks for reduced motion, a slide and a rise cross fade instead. The app and its plugins add effects of their own, as [effects of transitions](#effects-of-transitions) explains.

A popped screen leaves for good. Its GUI unmounts, and everything it owns ends, such as its timers, its listeners and its tasks. A screen that stays under another one keeps its GUI, with its scroll and its fields, and shows it again when the screens above it leave.

## Effects of transitions

An effect says how a screen looks at each point of its transition. The navigation keeps its effects by name, and the `effect` of a transition names one. In every frame of a transition, the navigation asks the effect how each screen that comes or goes draws. It hands the effect the distance of the screen from its place, from 0 where it rests to 1 out of sight, the offset that takes it out of its area across the reading direction, the distance that takes it below the screen, whether it is the screen above the other and whether the system asks for reduced motion. The effect answers with a pose: an offset, a scale around the center of the screen, an opacity and a tint. The surface of a presented screen takes the same pose, so a sheet, a dialog or a drawer can arrive in any way too.

[`ui.addNavigationEffect`](../lua-api/ui.md#uiaddnavigationeffectname-pose-options) adds an effect from Lua, `Navigation::getEffects().add` adds a `ui::NavigationEffect` from C++, and a plugin of any language adds one through the service `haylen.ui.NavigationEffects` of the contract. The effect added last for a name answers, so an effect named `slide` covers the built-in slide for the whole app, and the built-in slide answers again once that effect leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends, and a change that names an effect that no one added fails before anything moves.

```lua
local ui = require('haylen.ui')
local m = require('haylen.math')

-- The screen above drops in from a little higher while it fades in, and the screen under it dims.
ui.addNavigationEffect('drop', function(frame)
    if frame.above then
        return {offset = m.vec2(0, -40 * frame.distance), opacity = 1 - frame.distance}
    end

    local light = 1 - 0.4 * frame.distance
    return {tint = m.color(light, light, light, 1)}
end, {owner = self})

stack:push(Detail(), {effect = 'drop', duration = 0.35})
```

## The life of a screen

A screen hears hooks as it lives, and all of them are optional except `build`. It builds its GUI the first time it shows. It hears `appear` when it starts to show and `appeared` once its transition ended, and `disappear` and `disappeared` as it leaves the screen, which happens every time another screen covers it or its tab hides. While it shows, `update` runs every frame, and `render` draws what it shows besides its GUI. The system back asks `back` before it takes the screen away, and `remove` tells the screen that it left for good. The [reference of `ui.Screen`](../lua-api/ui.md#uiscreen) lists every hook and field.

The event bus tells every screen that comes and goes too, with `screenAppeared` and `screenDisappeared`. They carry the `name` of the screen and the location that a router showed it for, so an analytics follows the screens without a call in each one:

```lua
local events = require('haylen.events')

events.on('screenAppeared', function(event)
    print('The person sees ' .. event.name .. '.')
end)
```

The function `ui.screenState(screen)` returns where the screen is: `created`, `appearing`, `shown`, `disappearing`, `hidden` or `removed`.

```lua
local events = require('haylen.events')

-- Listens only while the screen shows.
function Inbox:appear()
    self.arrivals = events.on('messageArrived', function(message) self:add(message) end, {owner = self})
end

function Inbox:disappear()
    self.arrivals:disconnect()
end
```

## Tabs that keep their stacks

Tabs give every tab a stack of its own in one area. Only the stack of the selected tab shows. The other stacks keep their screens, with their scroll, their focus and their fields, until their tab shows again. Each tab names a function that makes its root screen, which runs the first time the tab shows. The frame of this example holds a button for each tab, with the ids `tab-home`, `tab-search` and `tab-messages`, beside its column `middle`.

```lua
local tabs = ui.newNavigationTabs{gui = frame, id = 'middle', selected = 'home',
    tabs = {
        {id = 'home', root = function() return Home() end},
        {id = 'search', root = function() return Search() end},
        {id = 'messages', root = function() return Messages() end},
    },
}
tabs:on('change', function(event)
    frame:set('tab-' .. event.previous, {iconColor = 'textMuted'})
    frame:set('tab-' .. event.selected, {iconColor = 'accent'})
end)

tabs:select('search')
```

The tab bar is part of the frame, so the app changes only the look of its buttons with `gui:set` when the selection changes, and never builds the bar again. Selecting the tab that shows pops its stack to the root, the way native tab bars do. The system back on the root of another tab goes to the first tab.

## A list and its detail

A split shows a list and its detail, such as the conversations and the open chat. It has two areas: `primary` for the list and `detail` for the detail. On a wide screen, the split is expanded. The list and the detail show side by side, and a placeholder shows in the detail area while nothing is picked. On a narrow screen, the split is collapsed. The detail screens move on top of the list, in the area of the list, so they work as one stack with a slide and the system back. When the window grows again and the split expands, the detail screens move back to the detail area with their GUIs and their state. The frame of this example holds two columns with the ids `list` and `detail`.

```lua
local split = ui.newNavigationSplit{
    primary = {gui = frame, id = 'list'},
    detail = {gui = frame, id = 'detail'},
    root = Inbox(),
    placeholder = function() return PickAChat() end,
    collapsed = not wide,
}

-- Shows a chat beside the list on a tablet, or slides it in over the list on a phone.
split:showDetail(Chat(person))
```

The app decides when the split collapses, in the same place where it lays out its frame for the width of the window. It sets `split.collapsed` and hides the detail node of the frame when there is no room for it. A [`splitter`](../lua-api/ui.md#uisplitterproperties) whose panes are the two areas does both with its `collapse` width: it reports `collapse` in the frame its width crosses that value and hides every pane but the first in the next frame, so its handler sets `split.collapsed` and the detail screens move in the frame the panes change. A split can live inside a screen too: the screen holds the two areas, so a tab of a tablet shows a list and a detail while the tab bar stays.

## Presentations open a new flow

A presentation shows a screen over everything the app shows, such as a new post, a checkout, a picker or a sign in. It starts a new flow. Its screen may hold bars of its own and stacks of its own. A modal presentation takes the input and the focus of the GUIs under it until it leaves, and then the focus goes back to the control that had it. Screen readers reach only the modal presentation and what lies above it until it leaves.

| Style | What it looks like | When to use it |
| --- | --- | --- |
| `sheet` | A surface that rises from the bottom over a dimmed backdrop. | A task that the person finishes or drops, such as a new post, the queue of a player or the details of a ride. |
| `fullScreen` | A surface over the whole screen, on the theme `background` color. | A flow that needs the whole screen and may not be dragged away, such as a camera or a sign in. |
| `dialog` | The screen fades in over a dimmed backdrop and draws its own card, usually a [`dialog`](../lua-api/ui.md#uidialogproperties). | A short question with a few fields, such as the name of a new playlist. |
| `drawer` | A panel the height of the screen that slides in from the start edge. | The places of an app on a phone, such as a menu of sections. |
| `popover` | A floating card with an arrow that points at a control, and a sheet on a compact screen. | Choices or details of one control, such as the colors of a pen or the options of a filter. |

```lua
local NewPost = haylen.class('NewPost', ui.Screen)

-- A flow of its own: a top bar with Cancel, and a stack of steps under it.
function NewPost:build()
    return ui.column{gap = 0,
        ui.row{height = 88, ui.button{text = 'Cancel', onClick = function() self.presentation:dismiss() end}},
        ui.column{id = 'steps', grow = 1},
    }
end

function NewPost:appear()
    if not self.steps then
        self.steps = ui.newNavigationStack{gui = self.gui, id = 'steps', root = PickPicture(), owner = self}
    end
end

ui.present(NewPost(), {style = 'sheet', onDismiss = function() print('The new post closed.') end})
```

A screen is compact while its safe area is narrower than a form sheet with its margins, such as a phone in portrait. The width counts in UI units and in points of the screen, so a phone is compact also when its UI lays out a wide design. The same presentation adapts to the screen it shows on: a sheet fills the width of a compact screen and floats as a card on a wide one, and a popover becomes a sheet on a compact screen. When the window changes size, such as a tablet that turns or a split screen, the presentation lays out again at once.

The options `opacity` and `blur` let the screen under a presentation show blurred through its surface, such as a sheet of frosted glass over a map. The theme metrics `overlayOpacity` and `overlayBlur` do it for every presentation, menu and picker, as the [effects guide](../graphics/effects.md#blur-behind-what-floats) shows.

```lua
ui.present(NewPost(), {opacity = 0.7, blur = 24})
```

A tap on the backdrop, Escape, the system back and a drag dismiss a dismissible presentation. A presentation with `dismissible = false` stays until the app dismisses it.

## Sheets and their detents

A detent is a height a sheet rests at. A sheet lists its detents from the lowest to the highest: `'medium'` rests at half the screen, `'large'` near the top, `'fit'` at the height its screen measures, and a number at that height in UI units. A sheet with more than one detent shows a grabber along its top while it rests at its detents. The person drags the grabber, or any part of the sheet that no control takes, and the sheet glides to the detent nearest to where it was heading. A tap on the grabber moves it to the next detent, and screen readers read the grabber as a button that does the same. A drag well below the lowest detent dismisses the sheet, and so does a quick flick down. The sheet settles with the speed of the finger that let go of it.

Content that scrolls passes the finger on, so a list that fills its sheet moves it too. A finger that moves up over the list raises the sheet to its highest detent first and then scrolls the list. A finger that moves down scrolls the list to its start first and then lowers the sheet, all in one drag. A list that pulls to refresh keeps that pull. Set `contentDrags = false` for a sheet whose content keeps the finger for itself, such as a map or a drawing.

```lua
-- The queue rests at half the screen, and the person pulls it up to see more.
local queue = ui.present(Queue(), {detents = {'medium', 'large'}})
queue:on('detentChange', function(event)
    queue.screen:showMore(event.detent == 2)
end, {owner = queue.screen})
```

On a compact screen, the GUIs behind a modal sheet shrink a little as it nears the top, so the sheet reads as a card over the screen it came from. On a wide screen, a form sheet floats as a card in the middle. It rests at no detent, so it shows no grabber, and it keeps one size: the height its screen measures when every detent is `'fit'` or a number, such as a picker, and otherwise the height a form sheet grows to. A page sheet keeps its detents along the bottom with a bounded width, which suits a sheet that the person resizes, such as the details of a ride on a tablet.

A sheet with `modal = false` leaves the input of the app to the GUIs under it and draws no backdrop, such as a map whose ride details stay open while the person moves the map. The system back moves such a sheet down to its lowest detent, and goes on to the app once it rests there.

## Popovers, drawers and context menus

A popover points at the node of its `anchor` with an arrow. It sits under the node when its screen fits there, and over it otherwise, and it is as tall as its screen measures. On a compact screen, it is a sheet instead, since a small card would be hard to reach there.

```lua
ui.present(Filters(), {style = 'popover', anchor = {gui = frame, id = 'filter'}, width = 520})
```

A drawer slides in from the start edge, which is the right edge of a right-to-left interface. It holds the places of an app on a phone, where a sidebar has no room. A drag toward its edge or a tap on the backdrop closes it.

A context menu belongs to a control rather than to the flow, so it is the [`contextMenu`](../lua-api/ui.md#uicontextmenuproperties) node of the GUI. It opens with a right click, a long press or the menu key, and closes with the system back before the navigation goes back.

## Styles of presentations

A style says where a presentation lays out its screen and how it looks: its area, its surface with its corners, shadow and color, its grabber and arrow, whether a modal presentation dims what lies under it, and how the person drags it. The built-in styles are `sheet`, `fullScreen`, `dialog`, `drawer` and `popover`. The navigation keeps its styles by name, and the `style` of a presentation names one. As a presentation opens, the navigation reads the traits of its style: the transition it plays when the presentation names none, whether it may leave the input of the app, and whether it needs an anchor. In every frame it then asks the style whether the presentation becomes another style on that frame, as a popover becomes a sheet on a compact screen, and asks the layout of the style it shows as. The layout reads the screen, the options of the presentation and where a drag or a glide moved it, so a style that rests at detents moves like a sheet.

[`ui.addPresentationStyle`](../lua-api/ui.md#uiaddpresentationstylename-style-options) adds a style from Lua, `Navigation::getPresentationStyles().add` adds a `ui::PresentationStyle` from C++, and a plugin of any language adds one through the service `haylen.ui.PresentationStyles` of the contract. The style added last for a name answers, so a style named `sheet` covers the built-in sheet for the whole app. A presentation keeps the style it was presented with, and leaves at once if that style leaves before it.

```lua
local ui = require('haylen.ui')
local m = require('haylen.math')

-- A panel of tools along the end edge, which leaves the app its input and becomes a sheet on a phone.
ui.addPresentationStyle('tools', {
    modeless = true,
    adapt = function(frame)
        if frame.compact then
            return 'sheet'
        end
    end,
    layout = function(frame)
        local panel = m.rect2d(frame.safe.x + frame.safe.width - 360, frame.safe.y, 360, frame.safe.height)
        return {area = panel, surface = panel, shadow = true, backdrop = false}
    end,
}, {owner = self})

ui.present(Tools(), {style = 'tools', modal = false})
```

## Alerts and action sheets

An alert interrupts with a decision, such as whether to delete a draft. An action sheet offers the choices of one control, such as the ways to share a picture. The engine builds both from a title, a message and a list of actions, so they look and behave the same in every app, with the keyboard, a gamepad, a remote and a screen reader.

```lua
local answer = ui.presentAlert{
    title = 'Delete the draft?',
    actions = {{id = 'keep', text = 'Keep', role = 'cancel'}, {id = 'delete', text = 'Delete', role = 'destructive'}},
}.result:await()
```

Every action has a role. The cancel action leads, and the person also chooses it by dismissing the alert. A destructive action shows in the danger color. The last default action is the preferred one and starts with the focus. An alert without one starts the focus on its cancel action, so a destructive action never takes it first. An alert without a cancel action stays until the person picks an action, such as an update that the app needs.

An action sheet points at its anchor as a popover on a wide screen, and rises from the bottom of a compact one as a sheet as tall as its actions.

## Messages

A message tells the person of something that happened and goes away on its own, without a decision and without the focus, so the person goes on with what they were doing. The navigation shows messages above every GUI and every presentation, in three styles that follow the platforms people know:

- A toast confirms something short, such as a saved file, in a pill at the bottom middle that fits its text. A few toasts show together, and each lasts 3 seconds.
- A snackbar tells of an action that the person may take back, such as an undo after a deletion, in a bar across the bottom with its action at the end. One snackbar shows at a time, for 4 seconds, or 6 with an action.
- A banner tells of news that the person may open, such as a chat message, in a card that drops in under the status bar with a picture at its start. One banner shows at a time, for 5 seconds, and a tap on it reports that the person wants to see more.

```lua
ui.showMessage{text = 'Saved to your collection.', tone = 'success', indicator = 'icon'}

ui.showMessage{style = 'snackbar', text = 'Removed from your collection.', action = 'Undo', onAction = function()
    Collection.add(post)
end}

ui.showMessage{style = 'banner', title = 'Ana', text = 'See you at six?', icon = 'images/ana.png', onTap = function()
    openChat('ana')
end}
```

The messages lie in the safe area. An app whose frame holds bars, such as a tab bar or the player of a music app, keeps them inside the middle of its frame with `ui.setMessageArea`, so a snackbar never covers its tabs. The area counts while its node draws and no modal presentation covers it, and the messages go back to the safe area over a presentation, which covers the bars anyway.

```lua
ui.setMessageArea{gui = frame, id = 'middle'}
```

Messages of one position stack without covering each other, as a list or as a deck with the newest in front. The others wait their turn in a queue, a higher priority before a lower one, and a snackbar or a banner of a higher priority replaces the one that shows, such as a warning that the connection dropped over a confirmation. The time of a message stops while the pointer or a finger rests on its stack, and the person taps it, swipes it away, closes it or presses its action. Its `result` resolves with the reason it left, so a snackbar can wait for the undo before it deletes for good, and rejects with the code `cancelled` when its owner ended it. Screen readers hear every message that comes on screen, and a high priority interrupts them. They read the action and the close button of a message as buttons, which they press though neither takes the focus. Use an alert instead when the person must decide before going on.

An app adds styles of messages of its own, such as the replies of a chat that drop in at the top end and stay until the person lets them go. A style says where its messages stack, how long they stay without an action and with one, how many show at once, whether one of a higher priority replaces the one that shows, whether they fill the width and how they round and come in, while the theme paints them like every message. [`ui.addMessageStyle`](../lua-api/ui.md#uiaddmessagestylename-style-options) adds a style from Lua, `Navigation::getMessageStyles().add` adds a `ui::MessageStyle` from C++, and a plugin of any language adds one through the service `haylen.ui.MessageStyles` of the contract. The style added last for a name answers, and a message keeps what its style said as it was shown.

```lua
ui.addMessageStyle('chat.reply', {position = 'topEnd', duration = 0, limit = 1, replaces = true, fill = true, corners = 'panel', travel = 'height'}, {owner = self})
ui.showMessage{style = 'chat.reply', title = 'Ana', text = 'See you at six?'}
```

## Results of a flow

A presented flow can hand a value back to whoever presented it, such as the color the person picked or the post they wrote. The screen dismisses its presentation with a result, and the `result` of the presentation is a promise that resolves with it once the presentation left. A dismissal by the person resolves it with `nil`, and an alert resolves it with the id of the action. A presentation that leaves because its `owner` ended has no result, so its promise rejects with the code `cancelled`.

```lua
function ColorPicker:pick(color)
    self.presentation:dismiss({result = {color = color}})
end

async.spawn(function()
    local picked = ui.present(ColorPicker(), {detents = {'fit'}}).result:await()
    if picked then
        pen.color = picked.color
    end
end)
```

A result is a value that JSON holds, the way the results of other screens of the system are plain data, so it can also be saved with the state of the navigation.

## Unsaved work

A screen that holds unsaved work, such as a draft, keeps its place with its `back` hook. The hook hears every way the person goes back: the system back, a tap on the backdrop and a drag that would dismiss the sheet. It returns `true` to keep the screen and asks first, and the sheet glides back to its detent.

A link that opens the app somewhere else asks the same way. Every screen that the link would close hears `back`, from the one the person sees first down. While one of them keeps its place, nothing changes and the link waits. The router opens it once that screen left, and a newer link takes its place. `router.waitingLink` tells which link waits, and `router:dropWaitingLink()` drops it, such as when the person chooses to keep editing. `router:open` asks nobody, since the app itself decides there.

```lua
function Compose:back()
    if self.text == '' then
        return false
    end

    async.spawn(function()
        local answer = ui.presentAlert{title = 'Discard the draft?', actions = {
            {id = 'keep', text = 'Keep editing', role = 'cancel'},
            {id = 'discard', text = 'Discard', role = 'destructive'},
        }}.result:await()
        if answer == 'discard' then
            self.presentation:dismiss()
        end
    end)
    return true
end
```

## The system back

The system back is the back button of Android and of a gamepad, Escape, the east button of a gamepad and the menu button of a TV remote. A focus scope that takes it, such as an open dialog or popup, takes it first. Then the navigation takes it, in this order:

It goes through the layers from the top: each presentation, and then the app under them. In each layer:

1. The innermost stack that shows and has a screen under its top one pops. In a split, the detail goes back before the list.
2. Tabs whose selected tab is not the first go to the first tab.
3. A modal presentation is dismissed, when it is dismissible, and keeps the back from the layers under it either way. A sheet that is not modal goes down to its lowest detent, and once it rests there the back goes on to the layer under it.

The screen that a pop or a dismissal would take away hears `back` first and may keep its place. Only when nothing goes back does the press reach the app: the root of the GUI with the focus hears `cancel`, or the root of the frame that shows the screen in one of its regions, and on Android the back button leaves the app. So an app built on the navigation never calls `window.setBackLeavesApp`. A back button in a bar calls `ui.goBack()`, which goes back the same way, and `ui.canGoBack()` tells whether it would.

A press goes on only from a screen that the person saw. A button that wears out bounces and presses twice within a few hundredths of a second, so a press that comes before the screen of the last back showed for a tenth of a second changes nothing. It neither takes another screen away nor leaves the app. The time starts once the screen begins to come in, so a screen that still loads its pictures keeps its place too. Two presses on purpose come further apart and go back twice, also while the transition of the first one plays. The rule belongs to the navigation alone: an app that goes back nowhere, such as a game with the same button for a move of its own, hears every press, and `ui.goBack()` goes back each time the app calls it.

## Back from the edge

On iPhones and iPads, the screens of the system go back as a finger drags them from the edge of the screen, so the stacks do the same there. The finger lands within 20 points of the edge where the interface starts, the left one or the right one in a right-to-left interface, and drags inside. The top screen follows the finger, and the screen under it shows. Past half of the way, or with a flick, the stack goes back. Otherwise the screen returns to its place, so the person can look and change their mind.

The edge takes only that drag. A tap still presses the button under it, and a drag up or down still scrolls. The screen hears `back` before anything moves, so a screen with [unsaved work](#unsaved-work) keeps its place. A screen that returns hears `disappear` and then `appear` and `appeared`, and the screen under it hears `appear` and then `disappear` and `disappeared`, so every hook has its pair.

Set `edgeBack = false` for a stack that keeps its edge for itself, such as one with a drawing, or `edgeBack = true` to go back this way on every platform with a touch screen. `ui.setEdgeBack(value)` chooses for every stack that sets nothing, such as the stacks of tabs. Both count from the next frame that the interface draws, so a finger that lands in the same frame as the change still follows the choice before it. A finger on a [play area](../lua-api/ui.md#uiplayareaproperties) belongs to the game, so the edge leaves it alone unless the app sets `true`. Android goes back with a gesture of its own.

```lua
local stack = ui.newNavigationStack{gui = frame, id = 'middle', root = Home(), edgeBack = false}
```

## Routes for links

A link that opens the app, such as a link to an album that a friend sent, lands on the screen it names, with the screens the person would have reached by hand under it. The routes of the app decide that state. A route has a path whose segments may be typed parameters, such as `artist/{artist:integer}`, and typed query parameters. It names the tab it shows in, the route whose screens lie under it, and whether its screen is a detail or a presentation. The screens of the parents come from the parameters of the route, so its path holds every path parameter of its parents. A plus sign stands for a space only in a query.

```lua
local router = ui.newRouter{tabs = tabs, schemes = {'music'}, hosts = {'music.example.com'}, restore = true, routes = {
    {name = 'home', path = 'home', tab = 'home'},
    {name = 'artist', path = 'artist/{artist:integer}', tab = 'search', screen = function(p) return Artist(p.artist) end},
    {name = 'album', path = 'artist/{artist:integer}/album/{id:integer}', parent = 'artist', screen = function(p) return Album(p.id) end},
    {name = 'chat', path = 'chat/{person}', tab = 'messages', detail = true, screen = function(p) return Chat(p.person) end},
    {name = 'player', path = 'player', present = {detents = {'large'}}, screen = function() return Player() end},
}}
```

The link `music://artist/42/album/7` reads as the location `artist/42/album/7`, since the host of a link of a scheme of the app is the first segment of its path. A web link of a host of the app, such as `https://music.example.com/artist/42/album/7`, reads its path the same way. The first route that matches takes the link. A segment that does not read as the type of its parameter makes the route not match, so `artist/42/album/seven` reaches no album.

The router opens every link that [`linkOpened`](../core/lifecycle.md#the-whole-lifecycle) reports, the one that launched the app and those that arrive while it runs, through the same flow that the platform and the plugins use for links. A link that opens the app before it creates its router, such as the link that launched it while its first scene loads, waits for the first router that opens links, which opens the last such link once the app registered it. Opening a link builds the whole state, once every screen that it closes [agreed](#unsaved-work): the modal presentations leave, the tab of the route shows, and its stack holds the root of the tab, the screens of the parents of the route and the screen of the route. A route with `detail` shows its screen as the detail of the split that the screen under it holds, and a route with `present` presents it over them. A link that no route matches leaves the app as it is, and the router logs `No route matches the link "<link>".` and tells the listeners of its event `unmatched`.

Code goes to a route the same way. `router:open(location)` builds the whole state like a link, and `router:push(location)` shows the screen of the location in the flow that shows, such as a button that opens an album from an artist. A screen that a route presented belongs to the router, so it leaves with it once the `owner` of the router ends or `router:close()` closes it, while the screens of the tabs and stacks leave with those.

## Shared elements

A shared element carries one thing across a change of screens, such as a photo of a grid that grows into the photo of its detail screen. Give the node in each screen the same `transitionId`. When a stack changes screens, the node of the screen that comes flies in a straight line from where its pair drew as the change started to the place it takes once its screen rests, and the pair of the screen that leaves hides meanwhile. The node flies above both screens, whole and cut to the area of the stack, while the screens slide, fade or rise beneath it. Both nodes return to their screens as they are once the change ends.

```lua
local haylen = require('haylen')
local ui = require('haylen.ui')

local Detail = haylen.class('Detail', ui.Screen)

function Detail:build()
    return ui.column{ui.image{image = 'photos/harbor.jpg', transitionId = 'harbor', aspectRatio = 4 / 3}}
end

local Grid = haylen.class('Grid', ui.Screen)

function Grid:build()
    return ui.grid{columns = 3, gap = 4,
        ui.imageButton{image = 'photos/harbor.jpg', transitionId = 'harbor', onClick = function()
            self.stack:push(Detail())
        end},
    }
end
```

The flight follows the progress and the easing of the transition of the stack, in both directions, so a back to the grid flies the photo back into its cell. A name that only one screen holds stays in its screen, and reduced motion leaves every node in its screen.

## Keeping the state of the navigation

Mobile systems end apps in the background to free memory, and a person who comes back expects the app where they left it. A router with `restore = true` keeps the state of the navigation: the selected tab and the locations of the screens it showed in every stack, as details and as presentations. The engine writes it to the storage of the app when the app goes to the background and when it restarts, such as after a change of its code in development, and drops it when the app comes back to the foreground or stops normally. A launch after a restart or after the system ended the app builds the state again, each screen from its location, and a link that launched the app opens after it. A detail shows in its split once the split exists, so the detail of a split that a screen creates the first time it shows, such as in a tab that is not selected, waits until that tab shows.

Only the screens that the router showed have a location, so an app that wants its whole state back shows its screens through its routes. A screen that keeps more, such as a draft or the scroll of a list, keeps it with the [resume state](../lua-api/storage.md#resume-state) of `haylen.storage`.

## Scenes and navigation

Scenes and navigation work at two levels. A [scene](../core/lifecycle.md#scene-lifecycle) is a whole flow of the app, such as the sign in, the main app or a level of a game, with its own frame. The navigation moves between the screens inside a scene. A frame that a scene owns, and every stack in it, leaves with the scene, and a scene transition moves the frame and its screens together. A frame that no scene owns, such as the frame of an autoload, stays above the scenes. Use a scene change when the whole app changes, and a stack, tabs or a presentation when only the middle changes.

## Cost

A stack draws only the top screen of each stack that shows, and both screens of a change that plays. A presentation draws its screen and its surface, and a sheet that moves lays its screen out again at its new height. A message draws in a pane of its own above everything. A screen or a message that stays still costs nothing more than any other GUI, and a frame in which nothing moves allocates nothing in the navigation. The screens of hidden tabs keep their GUIs in memory and draw nothing. A transition moves the GUIs of two screens in their area with a clip, so its cost is the cost of drawing those two GUIs.

## From C++

The classes of `haylen::ui` are the same model. `ui::Screen` builds its GUI in `build` and hears the same hooks. The `ui::Navigation` of the UI plugin creates stacks with `createStack`, tabs with `createTabs`, splits with `createSplit`, presentations with `present`, alerts with `presentAlert`, messages with `showMessage`, which takes the options of `ui.showMessage` as JSON properties, in the area of `setMessageArea`, and the routes of links with `createRouter`, and `goBack` takes the system back. A presentation tells that it left with its `dismissed` signal, and `getResult` returns its result as JSON. A `ui::Message` tells what happened with its signals `appeared`, `tapped`, `actionPressed` and `dismissed`, and `getReason` of both says why it left, with the reason `Owner` when the owner they were tied to through a `ui::NavigationLink` ended them.

```cpp
#include <memory>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/Screen.hpp"

class Home final : public haylen::ui::Screen {
  public:
    std::shared_ptr<haylen::ui::Gui> build(haylen::core::Engine& engine, haylen::ui::Placement placement) override {
        const haylen::core::Json tree = {{"kind", "label"}, {"text", "Home"}};
        return engine.getService<haylen::ui::Ui>().createGui(tree, placement);
    }
};

class Frame final {
  public:
    // Shows a home screen in the middle of the frame, and pushes another one over it with a slide.
    static void openHome(haylen::core::Engine& engine, const std::shared_ptr<haylen::ui::Gui>& frame) {
        haylen::ui::Navigation& navigation = engine.getService<haylen::ui::Ui>().getNavigation();
        const std::shared_ptr<haylen::ui::NavigationStack> stack = navigation.createStack({.region = {.gui = frame, .node = "middle"}, .root = std::make_shared<Home>()});
        stack->push(std::make_shared<Home>(), {.effect = std::string(haylen::ui::NavigationTransition::kSlide)});
    }
};
```

Three classes of the UI plugin draw and hear what the navigation shows around the screens. The `ui::EdgeBackView` hears the finger that drags a stack back from its edge. The `ui::PresentationView` draws the backdrop, the surface, the arrow and the grabber of a presentation and follows the drags and the taps on them, and what the person asked for there that runs code of the app, such as a dismissal, waits for the next update. The `ui::MessageView` draws each message in a pane of its own in the `ui::MessageStack` of its position. Both hand the grabber, the action and the close button to screen readers through `AccessibilityTree::addButton`, so a screen reader presses them though they never take the focus. The GUIs under a modal presentation draw in an inert pane, which takes no input and hands screen readers no element.

## From plugins

A plugin of any language drives the same navigation through the service `haylen.ui.Navigation` of the [plugin contract](../tools/contract.md), whose C++ client is `haylen::ui::NavigationClient`. Its screens are objects of the interface `haylen.ui.Screen`: `build` returns the tree of nodes of the GUI of the screen, as `haylen.ui.Guis` mounts a tree, and the other functions, which a screen may leave out, hear the same steps of its life as a `ui::Screen`, until `remove` ends it. The function `getName` names a screen, as `Screen::setName` does in C++, and the events `ScreenAppeared` and `ScreenDisappeared` of the service tell a plugin of any language every screen of the app by its name and its location, those of scripts and of other plugins included. A stack, tabs and a split show their screens in the area of a node of a GUI that the plugin mounted through `haylen.ui.Guis`, and each returns a handle that goes stale once it closed, whoever closed it, while the end of the owner it was created with closes it. `createStack` makes a stack that `push`, `pop`, `popToRoot` and `replace` change, `createTabs` makes tabs whose stacks `getTabStack` returns and `selectTab` shows, `createSplit` makes a split whose detail `showDetail` and `clearDetail` change and `setSplitLayout` expands or collapses, and `present` shows a screen in a style of `haylen.ui.PresentationStyles`, a sheet, a full screen cover, a dialog, a drawer, a popover or a style that a plugin added, until `dismiss`. A style of the interface `haylen.ui.PresentationStyle` answers `describe` with its traits once as the service adds it, `adapt`, which a style may leave out, with the name of the style that a presentation takes on a frame or an empty name, and `layout` with every field of the layout. `showMessage` shows a message in a style of `haylen.ui.MessageStyles`, a built-in one or a style of the interface `haylen.ui.MessageStyle`, which answers `describe` with its traits once as the service adds it, under an owner whose end lets the message go. It returns a handle: `updateMessage` changes what the message says, such as the progress of an upload, `dismissMessage` lets it go, and `listenMessage` tells that it came on screen, that the person pressed its action or tapped it, and that it left with the reason. A transition names its effect, a built-in one or one that the service `haylen.ui.NavigationEffects` added, or leaves it empty for the effect of the change, and a duration of 0 takes the duration of the engine. An effect of the interface `haylen.ui.NavigationEffect` answers `pose` with every field of the pose, so a screen at rest has no offset, a scale of 1, an opacity of 1 and a white tint. The [reference of the contract](../reference/contract.md) lists every function and option.

<!-- example
class Home;
void example(haylen::core::Engine& engine, HaylenHandle frame, Home& home, Home& detail, HaylenOwner owner)
-->
```cpp
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/ScreenProvider.hpp"

class Home final : public haylen::ui::ScreenProvider {
  public:
    const haylen::core::Variant& build() override {
        return tree;
    }

    haylen::core::Variant tree;
};

const auto navigation = engine.getClient<haylen::ui::NavigationClient>();
const HaylenHandle stack = navigation.createStack({.gui = frame, .node = "middle", .root = home.getClient(), .owner = owner});
navigation.push(stack, detail.getClient(), {.effect = "slide"});
```

The routes of a plugin open its screens by links, as [the routes of an app](#routes-for-links) do, through the service `haylen.ui.Routers`. Its `create` takes the tabs or the stack that show the screens, the routes with their paths, and an object of the interface `haylen.ui.RouteScreens`, whose `makeScreen` returns the screen of a route from the parameters of the link and whose `unmatched` hears of a link that no route takes. The functions `open`, `push`, `match`, `getLocation`, `save` and `restore` do what a `Router` does.

```cpp
const std::array routes{RoutersClient::Route::toC({.name = "artist", .path = "artist/{id:integer}"}), RoutersClient::Route::toC({.name = "album", .path = "artist/{id:integer}/album/{name}", .parent = "artist"})};
const std::array schemes{haylen::core::ContractValues::toC("music")};
const HaylenHandle router = routers.create(owner, screens.getClient(), {.stack = stack, .routes = routes, .schemes = schemes, .links = true});
routers.open(router, "music://artist/7/album/Blue%20Sea", {});
```
