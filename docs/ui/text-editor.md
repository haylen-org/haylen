# 📝 Text editor

This guide explains the `textEditor` component, an editor of long documents such as code, notes, logs and scripts, and how it stays fast for documents of any length. The [`haylen.ui` reference](../lua-api/ui.md#uitexteditorproperties) lists its properties, events and commands.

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

Every caret of the editor takes every command: typing, deleting, moving by characters, words and lines, selecting and the clipboard. One undo takes back what every caret did in one step, and brings the carets back where they stood.

| Action | Apple platforms | Other systems |
| --- | --- | --- |
| Add a caret on the line above or below | Command, Option and an arrow | Control, Alt and an arrow |
| Add a caret where the mouse presses | Option and a click | Alt and a click |
| Leave only the main caret | Escape | Escape |

The commands `addCaretAbove` and `addCaretBelow` of `gui:command` add carets on touch screens, where no key does, such as from a button of the toolbar of the app. Escape with one caret ends the editing, so a second escape and then Tab move the focus on, while Tab inside the editor types a tab.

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
    ui.textEditor{id = 'code', grow = 1, onSearch = function(event)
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

## Parts

The editor paints the parts `surface`, `text`, `gutter` and `scrollbar`, which a style names as the [styles guide](styles.md) explains. The gutter draws the numbers in the muted color of the text of the theme.
