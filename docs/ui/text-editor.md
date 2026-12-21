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

## Several carets

Every caret of the editor takes every command: typing, deleting, moving by characters, words and lines, selecting and the clipboard. One undo takes back what every caret did in one step, and brings the carets back where they stood.

| Action | Apple platforms | Other systems |
| --- | --- | --- |
| Add a caret on the line above or below | Command, Option and an arrow | Control, Alt and an arrow |
| Add a caret where the mouse presses | Option and a click | Alt and a click |
| Leave only the main caret | Escape | Escape |

The commands `addCaretAbove` and `addCaretBelow` of `gui:command` add carets on touch screens, where no key does, such as from a button of the toolbar of the app. Escape with one caret ends the editing, so a second escape and then Tab move the focus on, while Tab inside the editor types a tab.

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

## Parts

The editor paints the parts `surface`, `text`, `gutter` and `scrollbar`, which a style names as the [styles guide](styles.md) explains. The gutter draws the numbers in the muted color of the text of the theme.
