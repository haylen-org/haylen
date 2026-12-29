# 📝 Text editor

This guide explains the `textEditor` component, an editor of long documents such as code, notes, logs and scripts, how it stays fast for documents of any length, the `codeEditor` component over it, which edits code, and the `richTextEditor` component, which edits styled text. The [`haylen.ui` reference](../lua-api/ui.md#uitexteditorproperties) lists their properties, events and commands.

## When to use it

A `textArea` is a field of a form, such as a comment or a note of a few paragraphs. A `textEditor` is the main view of a tool that edits a document, such as a code editor, a script console or a level editor that edits its data as text. It differs from a text area in four ways:

- It lays out only the lines that show, so a file of a hundred thousand lines opens and scrolls as fast as a short one.
- The person edits with several carets at once, which all type, delete and move together.
- An optional gutter numbers the lines, and the lines wrap at the width of the editor or run past it and scroll sideways.
- The editor keeps the state of every document it showed, so a tool with tabs of files switches between them with their carets, history and scroll as they were.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.textEditor{
    id = 'code',
    document = 'main.lua',
    value = 'print("Hello")\n',
    lineNumbers = true,
    wrap = false,
    grow = 1,
    onChange = function(event)
        print(event.saved and 'Saved.' or 'Not saved.')
    end,
})
```

## Lines that show

The editor holds the text as one document and shows it line by line. Each frame, it lays out the lines in the band that shows, with a few lines past each edge, so the arrows and the page keys always find the next line ready. Every other line keeps an estimated height until it shows for the first time, and then the editor keeps its measured height until an edit changes that line. As the person scrolls, the heights settle, and the line at the top of the editor stays in place while the lines above it take their measured heights, so nothing jumps.

An edit changes only the lines it touches. The editor maps the heights of every other line through the edit, so typing in a line of a long file never measures the file again. Another font, size or width of the lines estimates every height again, since each line may wrap differently.

The lines keep their storage and the layouts of their text from frame to frame, so scrolling back over lines that showed before allocates nothing. The UI benchmark, which `haylen engine bench --suite ui` runs, opens an editor of a hundred thousand lines, flings its lines and types into it, and prints the time of the frames of each.

## Several carets

Every caret of the editor takes every command: typing, deleting, moving by characters, words and lines, selecting and the clipboard. One undo takes back what every caret did in one step, and brings the carets back where they stood. The property `undo` bounds the steps of each document, by their number with `limit`, 200 by default, and by the bytes they take with `memory`, 8 MiB by default. The oldest steps leave once the first of the two is reached.

| Action | Apple platforms | Other systems |
| --- | --- | --- |
| Add a caret on the line above or below | Command, Option and an arrow | Control, Alt and an arrow |
| Add a caret where the mouse presses | Option and a click | Alt and a click |
| Leave only the main caret | Escape | Escape |

The commands `addCaretAbove` and `addCaretBelow` of `gui:command` add carets on touch screens, where no key does, such as from a button of the toolbar of the app. Escape with one caret ends the editing, so a second escape and then Tab move the focus on, while Tab inside the editor types a tab. Shift+Tab moves the focus to the control before the editor.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.column{
    ui.button{text = 'Caret below', onClick = function(event)
        event.gui:command('code', 'addCaretBelow')
    end},
    ui.textEditor{id = 'code', grow = 1, value = 'local a = 1\nlocal b = 2\n'},
})
```

## Rectangles

A drag with Shift and Option on Apple platforms, or Shift and Alt on the others, selects a rectangle: one range on each line from the line of the press to the line of the pointer, between the columns of both. A column counts one for each character, and a tab reaches the next stop of four columns. Every line of the rectangle then edits at once, as several carets do, so typing writes the same text on every line, which aligns a column of a table or comments out a block.

## Find and replace

The property `search` names what the editor finds, with the same options as [`document:find`](../lua-api/text.md#documentfindquery-options): the case, whole words and regular expressions. The editor marks every match on the lines that show and finds the matches again after every edit, so the marks follow the text as the person types. A document of up to 64 KiB searches as the editor draws, and a longer one searches on the task pool, so the frame never waits for it. Only the last search hands its matches over, so a search that typing made old changes nothing. The event `search` reports how many matches the search found, and the sentence of a query that finds nothing, such as a regular expression that is not valid, so a find bar shows both as the person types.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.column{
    ui.textField{id = 'query', placeholder = 'Find', onChange = function(event)
        event.gui:set('code', {search = {query = event.value, regex = true}})
    end},
    ui.label{id = 'matches', text = 'No search'},
    ui.textEditor{id = 'code', grow = 1, search = {query = 'sum(\\d)', regex = true}, onSearch = function(event)
        local found = 'Matches: ' .. event.count
        event.gui:set('matches', {text = event.error ~= '' and event.error or found})
    end},
})

gui:command('code', 'findNext')
gui:command('code', 'replace', {text = 'total = $1'})
gui:command('code', 'replaceAll', {text = 'count'})
```

The commands `findNext` and `findPrevious` select the next match or the one before it. The command `replace` replaces the match that the main range holds and selects the next one, and `replaceAll` replaces every match in one step of undo, so one undo brings the text back. With a regular expression, `$1` to `$99` in the text of a replace stand for the groups of each match. The command `selectMatches` puts a range on every match, so the person edits them all at once.

## Documents

The property `document` names the document that the editor shows, such as the path of a file. When it changes, the editor keeps the text, the carets, the history and the scroll of the document it leaves under its name, and brings back the one it kept under the name it shows next, or starts an empty one. The property `value` sets the text of the document that shows, which starts its history again.

```lua
gui:set('code', {document = 'player.lua', value = playerSource})
gui:set('code', {document = 'main.lua'})
```

The first call keeps `main.lua` and opens `player.lua` with its text, and the second brings `main.lua` back as the person left it.

The event `change` carries no text, since the text of a long document would cost a copy at every key. It tells whether the text is the one that the command `markSaved` last marked, which an undo reaches again, so a tab shows a dot while its file has changes. The app reads the text with `gui:get('code').value` when it saves.

```lua
local text = gui:get('code').value
writeFile(path, text)
gui:command('code', 'markSaved')
```

## Typing

The editor types through the native text input of the platform, as every text field does, so input methods, composition, dictation and on-screen keyboards work as the [text input guide](text-input.md) explains. A `readOnly` editor opens no on-screen keyboard and takes only the keys that move the carets, select and copy.

The native field of the platform holds a window of the document around the main caret, the paragraphs around it up to 4096 characters, and never the whole document, so a long file never crosses to the system at every edit. The window follows the caret when the person moves it in the editor, grows and shrinks with what the system types, and moves between compositions once the caret comes near one of its edges, so an input method never sees its text change under it.

A finger edits the document as it edits a text field. A tap places the caret with its handle, a finger held still on a word selects it and opens the edit menu, and the handles drag the ends of the selection, with the loupe over the line under the finger, in the look of the system. The handles move the main caret and leave it the only one.

Apple TV types into a field through a keyboard screen of the system, which suits a short field and not a document of many lines, so an editor of long documents is not a tool of Apple TV. The editor still shows and scrolls its document there, and a `readOnly` editor suits a viewer of logs or of code.

## Code

A `codeEditor` is a `textEditor` for code. It numbers its lines, runs them past its width and draws them in the monospace font by default, and it adds what an editor of code needs on top of everything the text editor does.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.codeEditor{
    id = 'code',
    document = 'main.lua',
    value = 'local function greet(name)\n    print("Hello, " .. name)\nend\n',
    markers = {{line = 2, kind = 'warning'}},
    grow = 1,
    onGutter = function(event)
        print('Pressed line ' .. event.line)
    end,
})
```

The editor highlights the code with the rules of its language, through the same highlighter as [`text.newHighlighter`](../lua-api/text.md#textnewhighlighterrules-buffer). The property `codeLanguage` names the built-in rules of Lua, JSON or the Haylen shader language, or gives a table of rules of another language in the [format of rule files](../graphics/text.md#highlight-rules). Without it, the extension of the document picks the rules, so `main.lua` shows as Lua. Each token takes the color of the theme named after it, such as `codeKeyword` for the token `keyword` and `codeString` for `string`, so a theme recolors the code of every editor, and rules of an app that name a token such as `keyword` take the same colors.

The highlighter keeps the state at the end of every line, such as an open comment, and highlights again only from the line that an edit changed until a line ends as it ended before. It works within a share of each frame, so a long file opens at once and its colors arrive over a few frames from the top, and an edit inside one line highlights that line again without allocating.

Typing follows the shape of code:

- A new line keeps the indentation of its line, and indents once more after an opening bracket. Between a bracket and its closer, the closer moves to a line of its own.
- Tab moves the caret to the next stop of the indentation, and a selection over several lines indents each of them. The property `indent` sets the spaces of one level, or a tab with `0`.
- An opening bracket or a quote types its closer when nothing that would join it follows the caret, and a quote after a letter, such as the apostrophe of a word, types alone. Typing a closer that follows the caret steps over it, and a bracket typed over a selection wraps it. A backspace between an empty pair removes both. The property `pairs` turns all of this off.

Every caret types the same way. The native text field of a platform types one character at a time, and the editor follows a new line or a bracket that it typed with the same indentation and closer.

The property `brackets` outlines the bracket at the caret and the one that matches it. The search for the match skips the brackets inside strings and comments, and goes through at most 2000 lines either way.

Blocks of code fold. An arrow in the gutter shows beside each line that starts a block, a region of the rules that opens on the line, such as a long comment, or the lines after it that indent deeper, such as the body of a function. A press on the arrow hides the lines of the block after its first line, which then shows `…` after its end, and a second press shows them again. The commands `fold`, `unfold`, `foldAll` and `unfoldAll` do the same from code, such as a menu of the app. The arrows and the carets skip the lines that a fold hides, an edit that reaches them or a caret that lands on them, as a search does, shows them again, and the editor lays out none of them, so a folded block of any length costs nothing.

```lua
gui:command('code', 'foldAll')
gui:command('code', 'unfold', {line = 12})
```

The property `decorations` shows what a checker of the code found. A diagnostic, an error, a warning or an information, underlines its columns with a wave in the color of its severity, and its message follows the end of its line, so the person reads it without moving the pointer. A hint underlines nothing and shows its message in the muted color of the text, such as the type that a line returns.

```lua
gui:set('code', {decorations = {
    {line = 3, from = 7, to = 11, severity = 'warning', message = 'Unused value.'},
    {line = 8, severity = 'hint', message = 'Returns a number.'},
}})
```

The property `minimap` shows a lane at the end of the lines with the whole document in small, each word a short bar in the color of its token, and a box over the lines that show. A document taller than the lane shows the part of it around the scroll. A press or a drag in the lane scrolls the line under it to the middle of the area, so the person moves through a long file at a glance.

```lua
local editor = ui.codeEditor{id = 'code', document = 'main.lua', minimap = true}
```

The property `compare` compares the text with another document, such as the version of a file before the person changed it. The editor finds the fewest lines removed and added that turn one into the other, and compares again after every edit. Long documents compare on the task pool, so typing never waits: the line that the person types on shows as changed at once, and the bands settle once the comparison answered. Inline, the lines that only the other document holds show in a gap above the lines that replace them, on a band in the danger background color, and the lines that the text adds or changes show on a band in the success background color. Side by side, the other document shows in a lane before the gutter that takes half of the width, each line beside the line it matches, and the side with fewer lines in a change leaves a gap, so the lines after it stay level. Both sides take the colors of the language. The comparison of the lines is also a function of documents, `document:compareLines`, which the [text reference](../lua-api/text.md) describes.

```lua
gui:set('code', {compare = {text = savedText, view = 'sideBySide'}})
gui:set('code', {compare = false})
```

The gutter draws the marks of `markers` in a lane before the arrows and the numbers: a breakpoint as a red dot, a bookmark as a square in the accent color, and the diagnostics `error`, `warning` and `information` as small dots in their colors. A press on the gutter outside an arrow reports the event `gutter` with the line, so a debugger toggles a breakpoint there, and it neither moves the carets nor selects.

## Language services

A code editor asks a language provider about its code: the suggestions that complete the word at the caret, the hint of a name under the pointer, the signature of the call around the caret, the code actions that fix the selection, the edits that format the document and the diagnostics of the whole text. The engine understands no language itself. The app adds a provider for the name of a language with [`ui.addLanguageProvider`](../lua-api/ui.md#uiaddlanguageproviderdefinition), and every code editor of that language asks it. The name is the property `codeLanguage` of the editor, or the extension of its document, so `main.lua` asks the provider of `lua`. The provider added last for a language answers, so a plugin covers the provider of an app, and the one before it answers again once the newer one ends.

```lua
local ui = require('haylen.ui')

ui.addLanguageProvider{
    language = 'lua',
    suggestionTriggers = '.:',
    signatureTriggers = '(,',
    suggest = function(self, request)
        return {suggestions = {
            {label = 'print', kind = 'function', detail = 'print(...)', documentation = 'Writes its values to the log.'},
            {label = 'pairs', kind = 'function', detail = 'pairs(table)'},
        }}
    end,
    diagnose = function(self, request, done)
        if not request.text:find('end') then
            done({diagnostics = {{line = 1, severity = 'error', message = 'The function needs its "end".'}}})
            return
        end
        done({diagnostics = {}})
    end,
}
```

Every method hears the table of the provider as `self`, one request and the function that takes its answer. The request holds the `id` of the request, the `revision` of the text, the `document`, the `language`, the whole `text`, the place of the caret or of the start of the selection in `position` and its end in `end`, each `{line, column}` counted from 1 with columns in characters, and the `trigger`, the character that the person typed, such as `'.'`, or `nil` when a key or a command asked. A method returns its answer, returns a promise that resolves with it, or calls the function with it, so a provider that asks a server or a worker answers in a later frame. Each request is answered once, and the editor drops an answer that comes too late:

- An edit cancels every request still waiting and moves the revision on, so an answer never applies to a text it was not made for.
- A newer request of a service cancels the one before it. The method `cancel` hears the id of each request that the editor no longer wants, so the provider stops its work.

The services show the way editors of code show them:

- Suggestions show in a list under the caret. The first letters of a word ask for them, and so does a character of `suggestionTriggers`, Control and the space bar on every system, or the command `suggest`. The list keeps the suggestions whose labels hold the letters of the word in order, the best match first, with the matched letters in the accent color, and ranks them again as the word grows, without asking the provider again. The arrow keys move through the list, Enter or Tab accept the chosen suggestion, Escape closes the list, and a press on a row accepts it. The suggestion replaces the word before the caret with its `insert`, or its `label`, as one step of undo. The documentation of the chosen suggestion shows in a card beside the list.
- A hint shows in a card above the word under a mouse pointer that rests on it for half a second, and closes once the pointer leaves the word.
- The signature shows in a card above the caret once the person types a character of `signatureTriggers`, such as an opening parenthesis, with the parameter that the caret stands in, counted from 0 in `active`, in the accent color. It closes at the closing parenthesis, on another line or when the editing ends.
- The command `codeActions` asks for the actions of the selection, which show in the same list, and the action that the person accepts applies its edits as one step of undo.
- The command `format` applies the edits of the provider to the whole text as one step of undo.
- Diagnostics come by themselves after a pause of 0.3 seconds in the edits, and the command `diagnose` asks at once. The editor shows them as it shows the `decorations` of the app, with waves under their columns, their messages after their lines and dots of their severity in the gutter, keeps them in the property `diagnostics` and reports the event `diagnostics` with how many of each severity it holds. The commands `nextDiagnostic` and `previousDiagnostic` move the caret to the next or the previous one.

The native text field of a platform keeps typing while the list shows. The editor tells it that the person chooses, so the arrow keys, Enter and Tab of a hardware keyboard move through the list and accept on macOS, iOS, iPadOS, Android and the web, as the keys do on Windows and Linux.

A plugin brings a language in full through a client of the Language Server Protocol, which runs the server of the language and turns its answers into the tables above. On a desktop, the client starts the server as a process through the `process` module. iOS, iPadOS, tvOS and the web start no processes, so there the client reaches a server on another machine through the network, such as a socket of the `socket` module. Every provider joins one list, whatever language it is written in. A C++ plugin adds a `ui::LanguageProvider` through the `ui::LanguageProviders` of `Ui::getLanguageProviders`, and a plugin of any language, a prebuilt one included, adds an object of the interface `haylen.ui.LanguageProvider` with its capabilities through the registry `haylen.ui.LanguageProviders` of the [plugin contract](../tools/contract.md), which `ui.addLanguageProvider` uses too. The capabilities name the services that the provider offers, the characters of its triggers and whether it hears cancels, and each request carries a callback that the provider invokes once with its answer. A provider writes only the requests that its capabilities name.

## Rich text

The `richTextEditor` component is a `textEditor` for styled text, such as the notes of an app, the description of a product or a message with links. It wraps its lines and has no gutter by default. The text of its document stays plain, so search, replace, the carets and the native text field of the platform work on it as on any editor, and the styles live beside the text:

- Spans of the text take bold, italic, underline, strike, a color, a font, a size and a link. The spans are ranges of the text that follow every edit, and the text typed inside a span takes its style.
- Each line can be an item of a bulleted list or of a numbered list, whose numbers count the items of a run of numbered lines from 1. A new line that the person types in a list is an item of the same list.

A toolbar styles the text through commands of the editor. A command styles every range of the selection as one step of undo, and on a caret alone it styles the text typed there next. Text typed at a caret takes the style of the character before it, so typing after a bold word goes on in bold, except a link, which ends where its text ends. The event `format` tells the styles at the caret each time they change, so the buttons of the toolbar show which styles are on.

```lua
local ui = require('haylen.ui')

local gui
gui = ui.mount(ui.column{grow = 1, children = {
    ui.row{children = {
        ui.button{text = 'Bold', onClick = function() gui:command('notes', 'bold') end},
        ui.button{text = 'Red', onClick = function() gui:command('notes', 'color', {color = '#E5484D'}) end},
        ui.button{text = 'List', onClick = function() gui:command('notes', 'list', {kind = 'bullet'}) end},
    }},
    ui.richTextEditor{id = 'notes', markup = 'Buy [b]milk[/b] and [url=https://example.com]bread[/url].', grow = 1, onFormat = function(event)
        print(event.bold and 'Bold at the caret.' or 'Plain at the caret.')
    end},
}})
```

The property `markup` reads and writes the text with its styles as [rich text markup](../graphics/text.md#markup), so an app saves the document as markup and a `richText` shows it as it was edited. Each line is a paragraph, and the lists are `[ul]` and `[ol]` blocks. Markup that holds what the editor does not edit, such as an image, a table, a nested list or an effect, raises an error that names it. Every change of a style or a list takes a step of undo, and undo and redo bring the styles back with the text.

## Parts

The editors paint the parts `surface`, `text`, `gutter` and `scrollbar`, and the code editor its list of completions and actions in the part `popup`, which a style names as the [styles guide](styles.md) explains. The gutter draws the numbers in the muted color of the text of the theme.

```lua
local ui = require('haylen.ui')

ui.mount(ui.textEditor{lineNumbers = true, style = {
    surface = {background = 'panel'},
    gutter = {background = 'window', color = 'textMuted'},
    text = {color = 'text'},
}})
```
