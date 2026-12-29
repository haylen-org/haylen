# 📖 `haylen.text`

The module `haylen.text` holds text as data, apart from any GUI. It lays text out once, so a text that an app draws every frame never shapes again. It also holds the documents that editors work on: texts that never change, buffers that edit them with undo and redo, highlighters that color code, ranges that follow edits, the heights of the lines of a view, and search. Offsets count bytes of UTF-8 from 0, and lines count from 1. The [text guide](../graphics/text.md#documents) explains how these parts fit together.

```lua
local text = require('haylen.text')
```

| Function | Returns | Section |
| --- | --- | --- |
| [`text.layout(font, text, style)`](#textlayoutfont-text-style) | A text shaped once | [TextLayout](#textlayout) |
| [`text.newDocument(text)`](#textnewdocumenttext) | A text that never changes | [TextDocument](#textdocument) |
| [`text.newBuffer(text, options)`](#textnewbuffertext-options) | A text with its selection and its undo history | [TextBuffer](#textbuffer) |
| [`text.newHighlighter(rules, buffer)`](#textnewhighlighterrules-buffer) | A highlighter that follows a buffer | [RuleHighlighter](#rulehighlighter) |
| [`text.newRangeSet()`](#textnewrangeset) | Ranges that follow edits | [RangeSet](#rangeset) |
| [`text.newLineHeights(estimate, count)`](#textnewlineheightsestimate-count) | The heights of the lines of a view | [LineHeights](#lineheights) |
| [`text.graphemes(text)`](#textgraphemestext) | The starts of the grapheme clusters | [Segmentation](#segmentation) |
| [`text.lineBreaks(text, options)`](#textlinebreakstext-options) | The places where a line may start | [Segmentation](#segmentation) |
| [`text.scripts(text)`](#textscriptstext) | The runs of the scripts | [Segmentation](#segmentation) |
| [`text.addLanguageSegmenter(segmenter, options)`](#textaddlanguagesegmentersegmenter-options) | A `Connection` that removes the segmenter | [Segmentation](#segmentation) |

## Functions

### Layouts

A layout is a text shaped and placed once with a font and a style: its glyphs, its lines and its size. [`graphics2d.drawText(layout, x, y, style)`](graphics2d.md#graphics2ddrawtextlayout-x-y-style) draws it every frame without shaping it again, in any color. The [text guide](../graphics/text.md) explains fonts, shaping and layout.

#### text.layout(font, text, style)

Lays the UTF-8 `text` out with `font`, a `Font` or a `FontFamily` of [`haylen.graphics`](graphics.md), or with the default font of the engine when `font` is `nil`, and returns a `TextLayout`. The table `style` is optional and takes the [text style](graphics2d.md#text-style), whose size, wrap, alignment, direction and other keys of layout shape the text. The layout keeps its font alive for as long as Lua holds it. A key that no text style has raises `Unknown option "<key>".`.

```lua
local text = require('haylen.text')

local message = text.layout(nil, 'A long message that wraps inside its panel.', {size = 32, maxWidth = 400})
print(message.lineCount, message.width, message.height)
```

### Documents

#### text.newDocument(text)

Returns a `TextDocument` of the UTF-8 `text`, or of no text when `text` is `nil`. Text that is not valid UTF-8 raises `The text of a document must be valid UTF-8.`.

```lua
local text = require('haylen.text')

local document = text.newDocument('first line\nsecond line')
print(document.lineCount, document:line(2))
```

### Selections

A selection is a table `{ranges = {{anchor, head, goalColumn, endsRow}, ...}, main}`. Each range runs from its `anchor`, where it started, to its `head`, where the caret stands, and an empty range is a caret. The optional `goalColumn` is the column that moves up and down aim for. A long line wraps into several rows on screen, and the place of the wrap is the end of one row and the start of the next. The caret shows at the start of the next row, or at the end of the row before when the range holds `endsRow = true`, as after the End key. The number `main` counts from 1 and names the main range. Ranges that overlap merge into one. Where a selection is set, a number places one caret at that offset.

### Buffers

#### text.newBuffer(text, options)

Returns a `TextBuffer` of the UTF-8 `text`, with a caret at its start. The table `options` is optional and takes `pause`, the seconds within which typing joins one step of undo, `0.5` by default, `limit`, the most steps that undo keeps, `200` by default, and `memory`, the bytes that the steps take, `8388608` by default, which is 8 MiB. The oldest steps leave once the first of the two bounds is reached, and the last step always stays.

### Highlighters

#### text.newHighlighter(rules, buffer)

Returns a `RuleHighlighter` that colors the text of the `TextBuffer` `buffer` by `rules`: the name of built-in rules, `'lua'`, `'json'` or `'shader'` for the Haylen shader language, or a table of rules in the [format of rule files](../graphics/text.md#highlight-rules). The highlighter follows every change of the buffer and keeps it alive. Rules with a mistake raise an error that names the key, such as `Unknown key "colors" in the table of highlight rules.`.

### Range sets

#### text.newRangeSet()

Returns an empty `RangeSet`.

### Line heights

#### text.newLineHeights(estimate, count)

Returns `LineHeights` for `count` lines, `0` by default, each of the `estimate` height until the view measures it.

### Segmentation

These functions split a text by the rules of Unicode, the same way the layouts of the engine split it, so an editor, a custom text view or a tool moves, cuts and wraps text where people expect. Each one reads the text as UTF-8, where a sequence that is not UTF-8 reads as the replacement character `U+FFFD`, and answers byte offsets from 0.

#### text.graphemes(text)

Returns the offsets where the grapheme clusters of the text start. A grapheme cluster is what a person sees as one character, such as a letter with its accents or a whole emoji sequence, so a caret that moves from one start to the next and a cut at a start never split one.

```lua
local text = require('haylen.text')

local starts = text.graphemes('e\u{301}a')
print(#starts, starts[2])
```

#### text.lineBreaks(text, options)

Returns the places where a line of the text may start, as a list of `{offset, kind}` tables in order, where `offset` is the byte right after the character that ends the line before. The `kind` is `'allowed'` for a place such as after a space, `'mandatory'` after a line break and `'overflow'` for a joint inside a name, such as after the slash of a path or a hyphen inside an identifier, where a line breaks only when the whole name is wider than the line. The table `options` takes `language`, a language tag such as `'ja'`, whose rules of its own tailor the places, and an unknown option raises `Unknown option "<key>".`.

```lua
local text = require('haylen.text')

for _, place in ipairs(text.lineBreaks('Read docs/guide.md now', {language = 'en'})) do
    print(place.offset, place.kind)
end
```

#### text.scripts(text)

Returns the runs of the scripts of the text, as a list of `{from, to, script}` tables in order, where the run takes the bytes from `from` up to `to` and `script` is the ISO 15924 tag of its script, such as `'Latn'`, `'Arab'` or `'Hani'`. Spaces, punctuation, digits and marks take the script of the run around them, so a sentence of one script is one run.

```lua
local text = require('haylen.text')

for _, run in ipairs(text.scripts('Haylen \u{645}\u{631}\u{62D}\u{628}\u{627}')) do
    print(run.script, run.from, run.to)
end
```

#### text.addLanguageSegmenter(segmenter, options)

Adds a segmenter that changes how the engine splits every text, in the functions above and in every layout, and returns a `Connection` that removes it. The [text guide](../graphics/text.md#language-segmenters) explains language segmenters. The `segmenter` is a table with one or more of these methods:

| Method | What it changes |
| --- | --- |
| `segmentScripts(text, found, write)` | The runs of the scripts, each a `{from, to, script}` table as `text.scripts` returns them. The runs that it writes cover the whole text in order. |
| `segmentCharacters(text, found, write)` | The starts of the characters that a person sees, each an `{offset}` table. |
| `segmentLines(text, language, found, write)` | The places where a line may start, each an `{offset, kind}` table as `text.lineBreaks` returns them. The `language` is the language tag of the text, or an empty text. |

A method gets in `found` the list that the engine and the segmenters added before made. It either returns `false`, which keeps that list, or calls `write(item)` for every item of the list that takes its place and returns `true`. A method that the table lacks changes nothing. The text is one paragraph, and the end of a text keeps the break that the engine gives it.

The table `options` takes the `owner` that the segmenter ends with, or the default owner, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. Text that is laid out already lays out again when the segmenter comes or leaves. The methods run while text is laid out, so they look words up in tables that they prepared before.

```lua
local text = require('haylen.text')

text.addLanguageSegmenter({
    segmentLines = function(self, value, language, found, write)
        for _, place in ipairs(found) do
            write(place)
        end
        for from in value:gmatch('()_') do
            write({offset = from, kind = 'overflow'})
        end
        return true
    end,
}, {owner = self})
```

## TextLayout

A `TextLayout` is the result of [`text.layout`](#textlayoutfont-text-style). It never changes, so it is safe to keep and draw for as long as the text stays the same.

| Property | Type | Meaning |
| --- | --- | --- |
| `size` | Vec2 | The width and height of the block of text, in the units of the style. |
| `width` | number | The width of the block. |
| `height` | number | The height of the block. |
| `lineCount` | integer | The lines of the text. |
| `minimumWidth` | number | The narrowest the text wraps to without breaking inside a word: its widest word, where the parts of a path or a hyphenated name count apart. A `maxWidth` narrower than it breaks that word between its characters. |
| `characterCount` | integer | The characters that the layout places, where a letter with its marks or the letters that a ligature joins count once and a line feed counts none. |
| `waitingForFonts` | boolean | Whether a character that no font of the text holds waited for a font of the system, so laying the text out again once the font arrives draws it. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local title = text.layout(nil, 'Haylen Island', {size = 64})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- The title is centered on the screen by its width.
        graphics2d.drawText(title, 960 - title.width / 2, 80, {color = '#FFFFD166'})
    end,
})
```

## TextDocument

A `TextDocument` never changes. An edit returns a new document that shares every part it did not touch, so keeping an old document costs almost nothing. A position inside a character, a range that cuts one or a line outside the text raises an error that says so.

| Property | Type | Meaning |
| --- | --- | --- |
| `size` | integer | The bytes of the text. |
| `lineCount` | integer | The lines of the text, one more than its line feeds. |

### document:text(from, to)

Returns the text from the offset `from` to the offset `to`, the whole text without them.

### document:line(line)

Returns the text of a line without its line feed.

### document:lineStart(line)

Returns the offset where a line starts.

### document:lineEnd(line)

Returns the offset where a line ends, before its line feed.

### document:lineOf(offset)

Returns the line that holds an offset. The offset of a line feed belongs to the line it ends.

### document:count(unit)

Returns how many of the `unit` the text holds: `'byte'`, `'codePoint'` or `'utf16'`, the units that browsers and platforms count text in.

### document:convert(position, from, to)

Converts a position from one unit to another. A position of UTF-16 inside a pair of surrogates stands at the start of its character.

### document:replace(from, to, text)

Returns a new `TextDocument` with the range from `from` to `to` replaced by `text`. The document itself stays as it was.

### document:compareLines(other)

Returns the hunks that turn this document into the `TextDocument` `other`, the fewest lines removed and added, in the order of the documents. Each hunk is `{beforeFirst = integer, beforeCount = integer, afterFirst = integer, afterCount = integer}`: the `beforeCount` lines from line `beforeFirst` of this document give way to the `afterCount` lines from line `afterFirst` of `other`, where either count may be 0 and lines count from 1. Equal documents return an empty list. When the lines between what both documents share at their start and at their end differ in more than 1000 lines, those lines come back as one hunk, so the comparison stays quick.

```lua
local before = text.newDocument('a\nb\nc')
local hunk = before:compareLines(text.newDocument('a\nB\nc'))[1]
print(hunk.beforeFirst, hunk.beforeCount, hunk.afterFirst, hunk.afterCount) -- 2 1 2 1
```

### document:find(query, options)

Returns the offsets where the next match of `query` starts and ends, or `nil`. The table `options` is optional and takes `from`, the offset to search from, `0` by default, `backward`, which finds the last match that ends before `from`, `false` by default, `wrap`, which goes on from the other end of the text, `true` by default, `matchCase`, `false` by default, `wholeWord`, `false` by default, and `regex`, `false` by default. Without `matchCase`, letters compare by the case folding of Unicode, so `Ä` finds `ä`. With `wholeWord`, a match stands between characters that are no letters, digits or underscores. With `regex`, `query` is a regular expression in the syntax of Perl, which matches inside one line and finds no match of no characters. It knows the properties of Unicode, so without `matchCase` every letter compares by its case folding, and `\w`, `\d` and `\b` know the letters and digits of every script. A query that is no valid regular expression raises `The search "<query>" is not a valid regular expression.`. Each match of a line runs within a bound of steps, depth and memory, so a pattern that backtracks without end, such as `(a|aa)+$` over a long run of `a`, raises `The search "<query>" is a regular expression that needs more work than a search allows on line <line> of the text.` instead of holding the app.

### document:findAll(query, options)

Returns every match of `query` as a list of `{from, to}` tables, which never overlap. The table `options` is optional and takes `from` and `to`, the range to search, the whole text by default, `limit`, the most matches to return, and `matchCase`, `wholeWord` and `regex` as `document:find` takes them.

```lua
local text = require('haylen.text')

local document = text.newDocument('Cat, cat and concat.')
for _, match in ipairs(document:findAll('cat', {wholeWord = true})) do
    print(match.from, match.to)
end
```

### document:expand(query, from, to, replacement, options)

Returns the text that replaces the match of `query` from `from` to `to`. The table `options` takes `matchCase`, `wholeWord` and `regex` as `document:find` takes them. Without `regex`, it returns `replacement` as it is. With `regex`, `$&` stands for the match, `$1` to `$99` for its groups and `$$` for a dollar sign.

```lua
local text = require('haylen.text')

local document = text.newDocument('width = 10')
local from, to = document:find('(\\w+) = (\\d+)', {regex = true})
print(document:expand('(\\w+) = (\\d+)', from, to, '$2 = $1', {regex = true}))
```

### document:column(offset, options)

Returns the column of an offset, counted from 1, where a tab reaches the next stop. The table `options` is optional and takes `tabSize`, `4` by default.

### document:rectangle(anchorLine, anchorColumn, headLine, headColumn, options)

Returns a [selection](#selections) with one range on each line from `anchorLine` to `headLine`, between the columns of both, counted from 1. A line shorter than the columns takes a caret at its end, and the main range is on the line of the head. The table `options` is optional and takes `tabSize`, `4` by default.

## TextBuffer

A `TextBuffer` is the text that an editor works on: a document, its selection and its undo history. Every change goes through it, and its `change` event tells every listener what changed.

| Property | Type | Meaning |
| --- | --- | --- |
| `document` | TextDocument | The text as it is now, which stays the same when the buffer changes later. |
| `text` | string | The whole text. |
| `size` | integer | The bytes of the text. |
| `lineCount` | integer | The lines of the text. |
| `minimumWidth` | number | The narrowest the text wraps to without breaking inside a word: its widest word, where the parts of a path or a hyphenated name count apart. A `maxWidth` narrower than it breaks that word between its characters. |
| `selection` | table | The [selection](#selections), which a move of the caret sets and which ends the step of typing it follows. |
| `canUndo` | boolean | Whether a step can be taken back. |
| `canRedo` | boolean | Whether a step that was taken back can be done again. |
| `saved` | boolean | Whether the text is at the step that `buffer:markSaved` marked, which undo and redo reach again. |
| `revision` | integer | The revision that the text is at, which every recorded step makes anew and undo and redo reach again, so what an app keeps beside the text for each step, such as styles, follows undo. |

### buffer:apply(edit)

Applies the table `edit`, which takes `changes`, a list of `{from, to, text}` tables whose offsets count in the text before the edit, sorted and apart, where `to` is `from` by default, `selection`, the selection after the edit, which follows the changes by default, `kind`, `'typing'`, `'deleting'`, `'backspacing'`, `'pasting'`, `'command'` or `'format'`, `'command'` by default, and `time`, the seconds of the edit, the clock of the system by default. Typing, deleting and backspacing join the step before them when it is of the same kind and came within the pause, and every other edit makes a step of its own. An edit without changes records nothing, except a `'format'` edit, which takes a step of undo for a change that lives beside the text, such as a style. Changes that do not fit the text, or a selection outside the text after the edit, raise an error that says so.

### buffer:replace(from, to, text, options)

Replaces the range from `from` to `to` with `text` as one edit, and moves the selection with the change. The table `options` is optional and takes `kind` and `time` as `buffer:apply` takes them.

### buffer:undo()

Takes back the last step, with the text and the selection it changed, and returns `true`, or `false` when there is none.

### buffer:redo()

Does again the last step that was taken back and returns `true`, or `false` when there is none. An edit after an undo forgets the steps it could redo.

### buffer:reset(text)

Replaces the whole text, as loading a file does, forgets the history and puts the caret at the start.

### buffer:hasRevision(revision)

Returns whether undo or redo can still reach the revision, so an app forgets what it keeps for the revisions that an edit after an undo dropped.

### buffer:noteMemory(bytes)

Counts the `bytes` that the app keeps beside the text for the current revision, such as its styles, to the memory of the last step of undo. So a history whose app keeps much for each step lets its oldest steps go within the same `memory`. A count below 0 raises `The memory beside a step of undo is a count of bytes of zero or more.`.

```lua
styles[buffer.revision] = copyOf(style)
buffer:noteMemory(#style * 24)
```

### buffer:markSaved()

Marks the current step as saved, which `saved` reports.

### buffer:beginGroup()

Joins every edit until the matching `buffer:endGroup` into one step of undo, such as the edits of one command that changes several places. Groups nest, and the inner ones join the outermost one. An undo or a redo inside a group ends its step, and the edits after it make another.

### buffer:endGroup()

Ends the group that `buffer:beginGroup` started. A call without a group raises `The "endGroup" call has no matching "beginGroup".`.

### buffer:breakGroup()

Makes the next edit start a step of its own, even when it is typing that comes within the pause.

### buffer:beginComposition()

Joins every edit of an input method until the matching `buffer:endComposition` into one step of undo, however long the person takes. An editor that takes the text of the event [`textEdited`](input.md#inputedittextoptions) calls it when a composition starts.

### buffer:endComposition()

Ends the composition that `buffer:beginComposition` started. A composition that only typed letters, or only deleted them, then counts as typing, so letters that a keyboard composes one by one are one step like any other letters without a pause. A composition that replaced what it composed, such as kana that became a word, stays a step of its own. A call without a composition raises `The "endComposition" call has no matching "beginComposition".`.

### buffer:completeSelection(selection)

Puts the [selection](#selections) where the last edit left it, for an editor that hears of the caret after the text. It ends no step of typing, as setting `selection` does, and `buffer:redo` brings the selection back with the edit. A selection that does not fit the text raises the same error as one that `selection` takes.

### buffer:on(event, listener, options)

Listens to `'change'`, which calls the listener after every change of the text with the table `{changes, kind, source, before, after}`: the list of `{from, to, text}` changes in the offsets of the text before the change, the kind of the edit, what made it, `'edit'`, `'undo'`, `'redo'` or `'reset'`, and the `TextDocument` before it and after it. A listener may edit the buffer, such as one that closes a bracket. Every listener then hears that edit after the change it hears now, so the document of the buffer may hold more edits than `after`, and all listeners hear the changes in the order they were made. It returns a `Connection`. The optional table `options` takes `owner`. Without one the listener belongs to the [default owner](events.md#owners), or without that to the buffer, so a listener that refers to the buffer never keeps it alive. Another event raises `The text buffer has no event "<event>". Its only event is "change".`.

```lua
local text = require('haylen.text')

local buffer = text.newBuffer('hello')
buffer:on('change', function(event)
    print(event.source, #event.changes, event.before:text())
end)

buffer:replace(5, 5, ' world')
buffer:undo()
```

## RuleHighlighter

A `RuleHighlighter` keeps the tokens of every line and the state at the end of each line, such as an open comment. After an edit it highlights from the first line that changed until a line ends in the state it ended in before.

| Property | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the language of the rules. |
| `tokenNames` | table | The names of the tokens of the rules, such as `keyword` and `string`. |
| `done` | boolean | Whether every line is highlighted. |

### highlighter:update(budget)

Highlights the lines that wait for about `budget` seconds at most and returns `true` once every line is highlighted. An app calls it every frame with a small budget, so a long text never holds a frame up.

### highlighter:tokens(line)

Returns the tokens of a line as a list of `{from, to, token}` tables, where `token` is the name of the token.

### highlighter:regionOpen(line)

Returns `true` when a region of the rules, such as a long comment or a long string, is open at the end of the line, counted from 1, which a fold of the region reads. A line that is not highlighted yet returns `false`.

```lua
local text = require('haylen.text')
local scene = require('haylen.scene')

local buffer = text.newBuffer('local answer = 42 -- the answer')
local highlighter = text.newHighlighter('lua', buffer)

scene.push({
    update = function(self)
        if highlighter:update(0.002) then
            for _, token in ipairs(highlighter:tokens(1)) do
                print(token.token, buffer.document:text(token.from, token.to))
            end
        end
    end,
})
```

## RangeSet

A `RangeSet` holds ranges of a text with a whole number each, such as diagnostics, the matches of a search or marks, sorted by where they start. It follows the edits of the text through `set:map`: a range moves with the text around it, grows with text typed inside it and goes away when its text is deleted, while an empty range stays.

| Property | Type | Meaning |
| --- | --- | --- |
| `size` | integer | The ranges of the set. |

### set:add(from, to, value)

Adds the range from `from` to `to` with the whole number `value`, `0` by default.

### set:replace(begin, finish, ranges)

Removes the ranges that start from `begin` up to `finish` and adds the list of `{from, to, value}` tables `ranges`, which must start there too, as a tool that works line by line does.

### set:clear()

Removes every range.

### set:find(from, to)

Returns the ranges that overlap the range from `from` to `to`, and the empty ones inside it, as a list of `{from, to, value}` tables.

### set:starting(from, to)

Returns the ranges that start from `from` up to `to`, as a list of `{from, to, value}` tables.

### set:map(event)

Moves the ranges through the event of a `change` of a `TextBuffer`.

```lua
local text = require('haylen.text')

local buffer = text.newBuffer('let value = 1')
local errors = text.newRangeSet()
errors:add(4, 9, 1)
buffer:on('change', function(event) errors:map(event) end)

buffer:replace(0, 0, '-- ')
print(errors:find(0, buffer.size)[1].from)
```

## LineHeights

`LineHeights` keep the height of every line of a view, measured for the lines that were laid out and estimated for the others, so a view of a long text finds the line at a height and the top of a line at once, without laying out every line.

| Property | Type | Meaning |
| --- | --- | --- |
| `count` | integer | The lines. |
| `total` | number | The height of every line together. |
| `estimate` | number | The height of the lines not measured yet, which changes every such line when it is set. |

### heights:get(line)

Returns the height of a line.

### heights:set(line, height)

Sets the measured height of a line.

### heights:measured(line)

Returns whether a line was measured.

### heights:top(line)

Returns the distance from the top of the first line to the top of a line, where the line after the last one gives the total.

### heights:lineAt(top)

Returns the line that holds a distance from the top, the first line above the text and the last line below it.

### heights:splice(line, removed, added)

Replaces `removed` lines from `line` with `added` lines of the estimated height, as an edit that joins or splits lines does. The line after the last one adds lines at the end.

```lua
local text = require('haylen.text')

local heights = text.newLineHeights(20, 10000)
heights:set(42, 60)
local first = heights:lineAt(1200)
print(first, heights:top(first), heights.total)
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `text.layout`, as its section explains. |
| `The language segmenter needs one of the methods "segmentScripts", "segmentCharacters" and "segmentLines".` | The table of `text.addLanguageSegmenter` has none of its methods. |
| `A language segmenter named the byte <offset> of a text of <count> bytes, where no character starts.` | A method of a segmenter wrote an offset inside a character or past the end of the text. |
| `A language segmenter broke a line before the first character of the text. Give the byte where the next line starts, after the first character.` | The method `segmentLines` wrote the offset `0`. |
| `A language segmenter named the script "<script>". Name a script by the four letters of its ISO 15924 tag, such as "Latn".` | The method `segmentScripts` wrote a script that has no four letters. |
| `A language segmenter gave script runs that do not follow each other from the byte <offset> of the text. Give runs that cover the whole text in order.` | The method `segmentScripts` wrote runs with a hole, out of order or without text. |
| `A language segmenter gave script runs that end at the byte <offset> of a text of <count> bytes. Give runs that cover the whole text in order.` | The method `segmentScripts` left the end of the text out. |
| `The text of a document must be valid UTF-8.` | Raised by `text.newDocument`, as its section explains. |
| `The memory beside a step of undo is a count of bytes of zero or more.` | Raised by `buffer:noteMemory`, as its section explains. |
| `The "endGroup" call has no matching "beginGroup".` | Raised by `buffer:endGroup`, as its section explains. |
| `The "endComposition" call has no matching "beginComposition".` | Raised by `buffer:endComposition`, as its section explains. |
| `The text buffer has no event "<event>". Its only event is "change".` | Raised by `buffer:on`, as its section explains. |
| `Line <line> lies outside the <count> lines of the text. Lines count from 1.` | A method of a [`TextDocument`](#textdocument) got a line that the text does not have. |
| `Columns count from 1.` | The method `document:rectangle` got a column below 1. |
| `A tab needs a size of 1 column or more.` | The option `tabSize` of a method of a `TextDocument` is below 1. |
| `The main range <main> of a selection must be one of its <count> ranges, counted from 1.` | The `main` of a selection names no range of it. |
| `The budget of a highlighter must be zero or more seconds.` | The `budget` of `highlighter:update` is negative or not finite. |
| `Line <line> lies outside the lines from 1 to <count> of the view.` | A method of a [`LineHeights`](#lineheights) got a line that the view does not have. |
