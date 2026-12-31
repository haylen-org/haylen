# 📖 `haylen.text`

The module `haylen.text` holds text as data, apart from any GUI. It makes fonts and font families, measures text and lays it out once, so a text that an app draws every frame never shapes again, and it makes rich text from markup with the effects and icons that its tags name. The draws of [`haylen.graphics2d`](graphics2d.md#text), the [texts of the world](graphics3d.md#text3d) and the UI show them. It also holds the documents that editors work on: texts that never change, buffers that edit them with undo and redo, highlighters that color code, ranges that follow edits, the heights of the lines of a view, and search. Offsets count bytes of UTF-8 from 0, and lines count from 1. The [text guide](../graphics/text.md) explains fonts, markup and documents.

```lua
local text = require('haylen.text')
```

| Function | Returns | Section |
| --- | --- | --- |
| [`text.layout(font, text, style)`](#textlayoutfont-text-style) | A text shaped once | [TextLayout](#textlayout) |
| [`text.measure(font, text, style)`](#textmeasurefont-text-style) | The width and height of a text block | [Measuring](#measuring) |
| [`text.measureRichText(markup, options)`](#textmeasurerichtextmarkup-options) | The width and height of a rich text block | [Measuring](#measuring) |
| [`text.defaultFont()`](#textdefaultfont) | The default font of the engine | [Measuring](#measuring) |
| [`text.escapeRichText(text)`](#textescaperichtexttext) | The markup that shows a text as it is | [Rich text](#rich-text) |
| [`text.newBitmapFont(data, pages)`](#textnewbitmapfontdata-pages) | A font from a BMFont file and its pages | [Font](#font) |
| [`text.newGridFont(texture, options)`](#textnewgridfonttexture-options) | A font from an image of equal cells | [Font](#font) |
| [`text.newFontFamily(faces)`](#textnewfontfamilyfaces) | A family of the faces of one typeface with its fallbacks | [FontFamily](#fontfamily) |
| [`text.systemFonts()`](#textsystemfonts) | The names of the fonts of the system | [FontFamily](#fontfamily) |
| [`text.addFontFamily(name, family, options)`](#textaddfontfamilyname-family-options) | A `Connection` that removes the family | [FontFamily](#fontfamily) |
| [`text.fontFamily(name)`](#textfontfamilyname) | The family of a name, or `nil` | [FontFamily](#fontfamily) |
| [`text.fontFamilyNames()`](#textfontfamilynames) | The names of the font library | [FontFamily](#fontfamily) |
| [`text.newRichText(markup, options)`](#textnewrichtextmarkup-options) | A laid out rich text | [RichText](#richtext) |
| [`text.addEffect(name, effect, options)`](#textaddeffectname-effect-options) | A `Connection` that removes the effect | [Rich text](#rich-text) |
| [`text.addIcon(name, texture, options)`](#textaddiconname-texture-options) | A `Connection` that removes the icon | [Rich text](#rich-text) |
| [`text.effectNames()`](#texteffectnames) | The names of the registered text effects | [Rich text](#rich-text) |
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

Lays the UTF-8 `text` out with `font`, a [`Font`](#font) or a [`FontFamily`](#fontfamily), or with the [family `default`](../graphics/text.md#default-fonts) when `font` is `nil`, and returns a `TextLayout`. A `Font` draws only what it holds, with no letter from the [fonts of the system](../graphics/text.md#fonts-of-the-system). The table `style` is optional and takes the [text style](graphics2d.md#text-style), whose size, wrap, alignment, direction and other keys of layout shape the text. The layout keeps its font alive for as long as Lua holds it. A key that no text style has raises `Unknown option "<key>".`.

```lua
local text = require('haylen.text')

local message = text.layout(nil, 'A long message that wraps inside its panel.', {size = 32, maxWidth = 400})
print(message.lineCount, message.width, message.height)
```

### Measuring

#### text.measure(font, text, style)

Returns the width and height of the text block that `graphics2d.drawText` would draw with the same arguments. The argument `font` can be a `Font`, a `FontFamily` or `nil` for the family `default`. Only the layout keys of `style` and its `scale` change the result, and its draw order keys change nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        local width, height = text.measure(nil, 'Paused', {size = 64})
        graphics2d.drawRect({960 - width / 2 - 20, 500 - 10, width + 40, height + 20}, '#C0000000')
        graphics2d.drawText(nil, 'Paused', 960 - width / 2, 500, {size = 64, layer = 1})
    end,
})
```

#### text.measureRichText(markup, options)

Returns the width and height of the block that `graphics2d.drawRichText` would draw with the same markup and options. A block that wraps at a `maxWidth` is as wide as `maxWidth`, so its paragraphs align inside it, and the boxes of its lines in [`richText:frame()`](#richtextframe) end where their text ends.

```lua
local text = require('haylen.text')

local width, height = text.measureRichText('[b]Quest complete[/b]\nYou found [color=gold]12 coins[/color].', {size = 28, maxWidth = 400})
print(width, height)
```

#### text.defaultFont()

Returns the `Font` that the engine uses when a text function receives `nil` as its font.

```lua
local text = require('haylen.text')

local font = text.defaultFont()
print(font:lineHeight(24))
```

### Rich text

A [`RichText`](#richtext) is markup laid out once. The [text guide](../graphics/text.md#markup) lists every tag and explains the effects and the reveal.

#### text.newRichText(markup, options)

Returns a new `RichText` from `markup`, laid out once and drawn every frame with [`graphics2d.drawRichText`](graphics2d.md#graphics2ddrawrichtexttext-x-y-options). The table `options` is optional and takes the [rich text options](#rich-text-options).

Markup errors raise `Rich text markup at line <line>, column <column>: <problem>`, such as `The tag "[b]" is never closed.` or `The markup "[wiggle]" is neither a tag nor a registered text effect.`, as the [text guide](../graphics/text.md#markup) lists. Unknown option keys raise `Unknown option "<key>".`. A `maxWidth` that is not a finite number raises `Rich text needs a finite maximum width.`, a size, scale or line spacing that is not a positive number raises `Rich text needs a positive size, scale and line spacing.`, and a negative reveal speed raises `Rich text cannot reveal at a negative speed.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont()})
local story = text.newRichText('[b]Welcome[/b], traveler!\nPress [color=gold]Start[/color] to [wave]begin[/wave].', {family = family, size = 36, maxWidth = 600, revealSpeed = 25})
local chapter = text.newRichText('Chapter [i]One[/i] in [font=title]gold[/font]', {family = family, size = 48, bold = true, fonts = {title = assets.font('fonts/title.ttf')}})

scene.push({
    update = function(self, dt)
        story:update(dt)
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText(chapter, 660, 320)
        graphics2d.drawRichText(story, 660, 400)
    end,
})
```

#### text.escapeRichText(text)

Returns the markup that shows the string `text` as it is, with its brackets, so no tag in it works. Text of other people, such as a name or a message of a chat, goes through it before it joins markup of the app.

```lua
local text = require('haylen.text')

local line = '[b]' .. text.escapeRichText('[gg] Ana') .. '[/b] joined.'
print(line) -- [b][lb]gg[rb] Ana[/b] joined.
```

#### Rich text options

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `family` | FontFamily or Font | the family `default` | The family of text without a `[font]` tag. A `Font` becomes the regular face of a family of its own, which draws what it lacks with the fonts of the system. |
| `size` | number | `32` | The size of text without a `[size]` tag, in canvas units: the height of the em square of the font. |
| `bold` | boolean | `false` | Styles all the text bold, as if inside `[b]`. |
| `italic` | boolean | `false` | Styles all the text italic, as if inside `[i]`. |
| `color` | Color | `'#FFFFFFFF'` | The color of text without a `[color]` tag. |
| `maxWidth` | number | `0` | The width the paragraphs wrap at. 0 never wraps, and the block is as wide as its widest line. |
| `balance` | string | `'lastLine'` | How the wrapped lines of every paragraph share its words, `'lastLine'`, `'allLines'` or `'none'`, like the text style option. |
| `align` | string | `'start'` | The alignment of paragraphs without their own: `'start'`, `'end'`, `'left'`, `'center'`, `'right'` or `'fill'`, where `'start'` and `'end'` follow the direction of each paragraph. |
| `lineSpacing` | number | `1.2` | The distance between lines as a multiple of their height. |
| `lineHeight` | string | `'natural'` | How tall the lines are, `'natural'` or `'uniform'`, like the text style option. |
| `direction` | string | `'auto'` | The direction of paragraphs without a `[p dir]` of their own: `'auto'` takes the direction of the first strong letter of each paragraph, and `'leftToRight'` and `'rightToLeft'` force it. |
| `tableDirection` | string | `'auto'` | The direction that tables lay their columns in where neither a `[p dir]` around them nor `direction` names one: `'auto'` takes the direction of the first paragraph of the table, and `'leftToRight'` and `'rightToLeft'` force it. |
| `language` | string | `''` | The BCP 47 language tag that the text is shaped for, such as `'ar'` or `'hi'`. |
| `scale` | number | `1` | Multiplies every size of the markup and the options. |
| `revealSpeed` | number | `0` | The characters per second that the typewriter reveal shows as `richText:update` advances. 0 shows everything at once. |
| `underlineLinks` | boolean | `true` | Whether `[url]` text is underlined. |
| `ligatures` | boolean | `true` | Joins letters into the ligatures of the font, like the text style option. The text of `[code]` never takes ligatures. |
| `code` | boolean | `false` | Lays all of the text out as code, like the text of `[code]` but in the faces the markup picks, as the text style option of the same name does. |
| `pixelSnap` | boolean | `false` | Draws every line on whole pixels of the destination, like the [text style](graphics2d.md#text-style) option, with its underlines, strikes, backgrounds and table borders a whole number of pixels thick. A letter that an effect such as `[wave]` moves keeps moving smoothly from its line. |
| `fonts` | table | none | The families or fonts that `[font=name]` tags name, as `{name = family}`, which come before the families of the [font library](#textaddfontfamilyname-family-options). A key that is not a string raises `The "fonts" option maps font names to families, so its keys must be strings.`. |

#### text.addEffect(name, effect, options)

Adds a text effect that runs as `[name]...[/name]` in rich text, in `haylen.graphics2d` and in `ui.richText`, and returns a [`Connection`](signal.md#connection) that removes it. The effect is a function or a table of keys. Every frame, it runs once for each tag over every glyph of the tag. The optional `options` table takes `owner`, a table or a userdata, and the effect ends with its owner, or with the [default owner](../core/lifecycle.md#subscription-scopes) when the options name none, such as the module that registered it. Any other key raises `Unknown option "<key>".`.

A function runs as `effect(run, attributes)`. The table `run` holds `count`, the number of glyphs of the tag, `time`, the seconds the text has run, and one [`FloatBuffer`](collections.md#floatbuffer) for each field of the glyphs, whose values count from 1 up to `count`:

| Buffer | Meaning |
| --- | --- |
| `index` | The place of the glyph, counted from 1 over every character inside the tag, spaces and images included. |
| `character` | The place of its character, counted from 1 in the whole text. |
| `codePoint` | The code point of the character. |
| `x`, `y` | The pen position of the glyph on the baseline. |
| `offsetX`, `offsetY` | The offset of the glyph, which the effect changes. |
| `red`, `green`, `blue`, `alpha` | The color of the glyph from 0 to 1, which the effect changes. |
| `visible` | 1 when the glyph shows and 0 when it hides, which the effect changes. |

The table `attributes` holds the attributes of the tag, with numbers as numbers, and `[name=value]` as `attributes.value`. The run, its buffers and the attributes table are the same tables every frame, and the buffers grow only for a tag longer than any before, so a frame of the effect allocates nothing.

A table plays keys without Lua. It takes `keys`, a list of keys in order of their time, `stagger`, the seconds each glyph starts after the glyph before it, 0 by default, and `loop`, whether the keys play again from the first once the last one passed, `true` by default, or hold the last key. Each key takes `time` in seconds, 0 by default, `offsetX` and `offsetY`, 0 by default, `color`, which multiplies the color of the glyph and is white by default, and `ease`, the [easing curve](tween.md#easing) to the next key, `'linear'` by default. A glyph holds the first key until its time comes, and the attribute `speed` of the tag multiplies the time, such as `[hop speed=2]`.

An effect that takes the name of one of the engine, such as `wave`, answers that name, and the full name, such as `[haylen.wave]`, always runs the effect of the engine, so an effect that a later version of the engine adds breaks no app. The effect added last under a name answers it, and the one before it answers again once that one leaves, because its connection ends or is blocked or its owner ends. Text that already shows the tag follows from its next frame. While no effect answers the name, that text shows plain glyphs in the tag, and new markup cannot name it. An error inside the effect stops the app like any script error. An effect runs while its text builds the picture of the moment, so changing or measuring that text from inside the effect raises `A text effect cannot change or lay out the rich text it runs on.`. These raise an error:

| Error | Cause |
| --- | --- |
| `A text effect name must be a single word, not "<name>".` | The name is empty or has spaces, line breaks or one of `=`, `[`, `]` and `/`. |
| `The name "<name>" belongs to a rich text tag, so no effect can take it.` | The name is a tag, such as `b` or `color`. |
| `The name "<name>" starts with "haylen.", which only the engine gives. Use another name.` | The name starts as the full names of the effects of the engine do. |
| `bad argument #2 to 'addEffect' (function or table expected, got <type>)` | The effect is neither a function nor a table. |
| `A keyframe text effect needs at least one key.` | The list `keys` is empty. |
| `The keys of a keyframe text effect need times of zero or more seconds, in order.` | A key has a negative time or an earlier time than the key before it. |
| `The offsets of the keys of a keyframe text effect must be finite numbers.` | An `offsetX` or `offsetY` is infinite or not a number. |
| `The stagger of a keyframe text effect must be zero or more seconds.` | The stagger is negative. |

```lua
local text = require('haylen.text')

text.addEffect('bounce', function(run, attributes)
    local height = attributes.height or 8
    for glyph = 1, run.count do
        local lift = math.abs(math.sin(run.time * 6 + run.index[glyph] * 0.5)) * height
        run.offsetY[glyph] = run.offsetY[glyph] - lift
    end
end)

text.addEffect('rise', {
    stagger = 0.05,
    loop = false,
    keys = {{time = 0, offsetY = 20, color = '#00FFFFFF', ease = 'cubicOut'}, {time = 0.4}},
})

local title = text.newRichText('[bounce height=12]Jump![/bounce] [rise]Level 2[/rise]', {size = 64})
```

#### text.addIcon(name, texture, options)

Adds an image that `[icon=name]` shows inline, such as an input prompt, and returns a [`Connection`](signal.md#connection) that removes it. The table `options` takes `owner`, a table or a userdata, and the icon ends with its owner, or with the [default owner](../core/lifecycle.md#subscription-scopes) when the options name none. The icon added last under a name answers, and the one before it answers again once that one ends. Text that shows an icon lays out again when an icon comes or ends, and raises the error of a missing icon once no one holds the name.

The options also take `source`, a `Rect2D` of the texture that is the whole texture by default, and `width` and `height`. An icon without a size is as tall as its text and keeps the shape of its region, as one with a `width` or a `height` alone does, and the tag may set its own `width`, `height`, `color` and `valign`. An empty name raises `A text icon needs a name.`, a texture that is not valid raises `The text icon "<name>" needs a texture.`, and a number that is negative, infinite or no number raises `The text icon "<name>" needs a source and a size of finite numbers whose sides are not negative.`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local prompts = assets.texture('ui/prompts.png', {filter = 'linear'})
text.addIcon('confirm', prompts, {source = {0, 0, 64, 64}, owner = self})
local hint = text.newRichText('Press [icon=confirm] to open the chest.', {size = 28})
```

#### text.effectNames()

Returns a sorted list of the names of every text effect, the built-in ones included. A built-in effect whose name an effect of the app answers stands under its full name, such as `haylen.wave`.

```lua
local text = require('haylen.text')

print(table.concat(text.effectNames(), ', '))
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

Returns the places where a line of the text may start, as a list of `{offset, kind}` tables in order, where `offset` is the byte right after the character that ends the line before. The `kind` is `'allowed'` for a place such as after a space, `'mandatory'` after a line break and `'overflow'` for a joint inside a name, such as after the slash of a path or a hyphen inside an identifier, where a line breaks only when the whole name is wider than the line. The kind `'hyphenated'` is a place inside a word, such as after a soft hyphen (U+00AD): a word that does not fit in the rest of its line splits there, and the line ends with a hyphen that the text does not hold. The table `options` takes `language`, a language tag such as `'ja'`, whose rules of its own tailor the places, and an unknown option raises `Unknown option "<key>".`.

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
| `minWidth` | number | The narrowest the text wraps to without breaking inside a word: its widest word, where the parts of a path or a hyphenated name count apart, and so do the parts of a word between its places of the kind `'hyphenated'`, each with its hyphen. A `maxWidth` narrower than it breaks that word between its characters. |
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

## Font

A `Font` is a TrueType or OpenType font drawn through a signed distance field, or a bitmap font drawn from its own images, as the [text guide](../graphics/text.md#fonts) explains. Every function that takes a font takes either kind. The glyphs that the `COLR` table of a TrueType font paints, such as color emoji, draw in their own colors as [color glyphs](../graphics/text.md#color-emoji). A bitmap font draws pixel for pixel at its native size, scales at other sizes and draws nothing for the characters it lacks. Two font values compare equal with `==` when they refer to the same font, such as a face read twice from a family or a font loaded twice with the same options.

The function `assets.font(path, options)` of [`haylen.assets`](assets.md#assetsfontpath-options) loads either kind by the extension of the file:

- A `.ttf` or `.otf` file takes `bakeSize`, the em size of the glyphs in the atlas, 48 by default. It takes `spread`, how far the distance field reaches past a glyph in pixels at the bake size, 8 by default, which bounds outlines, glows and blurred shadows. It takes `atlasSize`, the first size of a page of the atlas, 512 by default, which rounds up to a power of two. It takes `face`, the index from 0 of the face of a collection, a `.ttc` file, 0 by default. Each one must be positive and at most the maximum texture size of the device, or it raises an error such as `The bake size of a TrueType font must be positive and at most the maximum texture size of 4096.`.
- A `.fnt` BMFont file takes the `filter` and `wrap` of its page textures.
- A file of a [font format of a plugin](../graphics/text.md#font-formats-of-plugins) takes the options of a `.ttf` file.

The functions `text.newGridFont` and `text.newBitmapFont` make bitmap fonts from textures, and `text.defaultFont()` returns the font of the engine.

### text.newBitmapFont(data, pages)

Makes a bitmap `Font` from the contents of a BMFont `.fnt` file, in its text or binary format, and `pages`, a list with one texture for each of its pages, in order. The function `assets.font(path)` loads a `.fnt` file and its page images in one call, which suits most apps. A file that is not a BMFont raises an error that names the problem, such as `A BMFont file needs its "info" and "common" lines.`, and the [errors](#errors) list them all. A list with another number of textures raises `A bitmap font needs one texture for each of its <count> pages.`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local pixel = text.newBitmapFont(assets.bytes('fonts/pixel.fnt'), {assets.texture('fonts/pixel-0.png', {filter = 'nearest'})})
print(pixel.nativeSize, pixel.pageCount)
```

### text.newGridFont(texture, options)

Makes a bitmap `Font` from an image of equal cells, read left to right and top to bottom. The table `options` takes these keys:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `characters` | string | required | The characters of the cells in order, as UTF-8. |
| `cellWidth`, `cellHeight` | integer | required | The size of a cell in pixels, at least 1. |
| `spacing` | Vec2 | `{0, 0}` | The gap between cells, never negative. |
| `margin` | Vec2 | `{0, 0}` | The gap around the grid, never negative. |
| `advance` | number | `0` | The pen advance of every character, where 0 takes the width of a cell. |
| `lineHeight` | number | `0` | The height of a line, where 0 takes the height of a cell. |
| `baseline` | number | `0` | The baseline below the top of a cell, where 0 takes the height of a cell. |

Cells smaller than a pixel raise `A grid font needs cells at least one pixel wide and tall.`, a negative gap raises `A grid font cannot have a negative spacing or margin.`, and no characters raise `A grid font needs the characters of its cells.`. An image with fewer cells than characters, such as one whose margins leave no room, raises an error such as `The grid font image holds 0 cells, fewer than its 10 characters.`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local digits = text.newGridFont(assets.texture('fonts/digits.png', {filter = 'nearest'}), {characters = '0123456789', cellWidth = 12, cellHeight = 16, baseline = 14})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `nativeSize` | number | read | The size the glyph images were made for: the bake size of a TrueType font or the size of a bitmap font. |
| `distanceField` | boolean | read | The value is `true` for TrueType fonts, whose text takes outlines, glows, blurs and synthetic styles. |
| `pageCount` | integer | read | The number of the last page. A TrueType font of many glyphs may have let go of earlier ones. |

```lua
local assets = require('haylen.assets')

local pixel = assets.font('fonts/pixel.fnt', {filter = 'nearest'})
print(pixel.nativeSize, pixel.distanceField, pixel.pageCount)
```

### font:measure(text, style)

Returns the width and height of `text` shaped and laid out with `style`, stretched by its `scale`, which is the block that `graphics2d.drawText` covers. The style takes the text keys of [`graphics2d.drawText`](graphics2d.md#text-style) without its draw order keys, which raise `Unknown option "<key>".` because a font draws nothing itself. A `size`, `maxWidth`, `maxHeight`, `minScale` or `lineSpacing` that is not a finite number raises `Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.`.

```lua
local text = require('haylen.text')

local width, height = text.defaultFont():measure('Hello', {size = 32})
print(width, height)
```

### font:layout(text, style)

Lays `text` out with the layout keys of `style`, like `graphics2d.drawText` does, where `style` takes the same keys as `font:measure`. It returns a table with these fields. Positions are relative to the anchor point of the text block, before rotation and scale.

| Field | Type | Meaning |
| --- | --- | --- |
| `quads` | table | One entry per visible glyph in the order the lines show them, each with `position` (`Vec2`, the top-left corner), `size` (`Vec2`), `source` (`Rect2D` in the page), `page` (counted from 1) and `font`, the font that draws it. A color glyph also has `image`, the `VectorImage` of its colors, which its quad shows in place of a region of a page. Spaces and line breaks have no entry. A shaped cluster, such as a ligature or a letter with its marks, has one entry per glyph the font draws for it. |
| `size` | Vec2 | Width and height of the whole block, as `font:measure` returns them. |
| `lineCount` | integer | Number of lines after wrapping. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local font = text.defaultFont()
local layout = font:layout('Press start', {size = 48, anchor = {0.5, 0.5}})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(font, 'Press start', 960, 540, {size = 48, anchor = {0.5, 0.5}})
        for _, quad in ipairs(layout.quads) do
            graphics2d.drawRectOutline({960 + quad.position.x, 540 + quad.position.y, quad.size.x, quad.size.y}, 1, '#80FF4040')
        end
    end,
})
```

### font:outlines(text, style, options)

Lays `text` out like `font:layout` and returns the shape that its ink covers as a list of outlines, each a list of `Vec2` points in the units of the layout with `y` pointing down, which never cross. The holes of the letters wind the other way around, so a [`Path2D`](graphics2d.md#path2d), [`m.polygon`](math.md#polygon-operations) and [`primitives.extrude`](graphics3d.md#primitives) keep them open. The outlines hold the synthetic bold and slant, the underlines and the strikes, and letters that overlap become one outline. Glyphs that draw in their own colors, such as emoji, inline images and backgrounds leave none. The optional table `options` takes `tolerance`, how far the curves may stray from the font, which is a two hundredth of the size of each letter when it is 0, the default. A bitmap font raises `A bitmap font has no outlines. Use a TrueType or an OpenType font.`.

```lua
local text = require('haylen.text')

local outlines = text.defaultFont():outlines('O', {size = 64})
print(#outlines .. ' outlines, the ring and its hole')
```

### font:hasGlyph(character)

Returns whether the font has a glyph for `character`, given as a string of one character or as a code point. A longer string raises a `bad argument` error that ends with `expected one character or a code point`, and a number outside the code points of Unicode raises one that ends with `expected a code point from 0 to 0x10FFFF`.

```lua
local text = require('haylen.text')

local font = text.defaultFont()
print(font:hasGlyph('A'), font:hasGlyph(0x4E16))
```

### font:hasColorGlyph(character)

Returns whether the glyph of `character` draws in its own colors, such as an emoji of a color font, rather than in the color of the text. The `character` is a string of one character or a code point, as for `font:hasGlyph`. A bitmap font returns `false`, since the color of the text tints its images.

```lua
local assets = require('haylen.assets')

local emoji = assets.font('fonts/noto-color-emoji-regular.ttf')
print(emoji:hasColorGlyph('\u{1F600}'), emoji:hasColorGlyph(0x2600))
```

### font:glyph(character)

Returns the glyph that `character` shapes to on its own, at the native size, as a table:

| Field | Meaning |
| --- | --- |
| `index` | The glyph index in the font, 0 for a missing glyph. |
| `source` | The `Rect2D` of the glyph in its page. A color glyph lies in no page, and its source is the box of its image at the origin. |
| `offset` | The `Vec2` from the pen on the baseline to the top-left corner of the image. |
| `advance` | How far the pen moves after the glyph. |
| `page` | The page that holds the glyph, counted from 1. |
| `visible` | Whether the glyph draws anything. |
| `ink` | The `Rect2D` that the outline of the glyph, or the paint of a color glyph, covers from the pen on the baseline, with y pointing down, which a [natural line](../graphics/text.md#line-heights) grows to hold. It is empty for a glyph without an outline, such as a space, and for every glyph of a bitmap font. |
| `image` | The `VectorImage` of the colors of a color glyph, as large as its box at the native size, and `nil` for every other glyph. It draws at any size with `graphics2d.drawVector`. |

```lua
local text = require('haylen.text')

local glyph = text.defaultFont():glyph('g')
print(glyph.index, glyph.advance, glyph.offset.y, glyph.source.height, glyph.ink.y)
```

### font:glyphByIndex(index)

Returns the glyph with an index that `font:shape` gave, as the same table as `font:glyph`. This is how an app draws shaped text from the atlas itself. The index of a glyph of a bitmap font is its code point. A negative index raises a `bad argument` error that ends with `expected a glyph index`. A TrueType font raises `The font has no glyph with index <index>.` for an index it does not have. A glyph too large for any atlas the device allows raises `The glyph is larger than the largest font atlas the device can hold.` every time it is used.

```lua
local text = require('haylen.text')

local font = text.defaultFont()
for _, shaped in ipairs(font:shape('office', {size = 48})) do
    local glyph = font:glyphByIndex(shaped.index)
    print(shaped.cluster, glyph.source.width, glyph.page)
end
```

### font:shape(text, options)

Shapes `text` as one run and returns its glyphs in visual order. Each glyph is a table with these fields:

| Field | Meaning |
| --- | --- |
| `index` | The glyph index in the font, which `font:glyphByIndex` reads. |
| `cluster` | The position of the first character of its cluster in the text, counted in code points from 1. |
| `advance` | How far the pen moves after the glyph, at the size of the options. |
| `offset` | The `Vec2` from the pen, where positive y points down. |

A TrueType font shapes with HarfBuzz in the script of the first letter. So the glyphs show ligatures, the joining forms of Arabic, the conjuncts of Indic scripts, kerning and the marks placed on their letters. A bitmap font maps every character to its glyph and applies its kerning pairs. The functions `font:layout` and the draw functions split mixed text into runs and shape each one themselves.

| Option | Default | Meaning |
| --- | --- | --- |
| `size` | the native size | The text size of the lengths. |
| `direction` | `'auto'` | The value `'auto'` reads the direction of the first strong letter of the first paragraph, and `'leftToRight'` and `'rightToLeft'` force it. |
| `language` | `''` | A BCP 47 tag such as `'fa'` or `'sr'`, which picks the forms a language prefers. |

Unknown keys raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')

local arabic = assets.font('fonts/noto-sans-arabic-regular.ttf')
for _, glyph in ipairs(arabic:shape('لا سلام', {size = 32, language = 'ar'})) do
    print(glyph.index, glyph.cluster, glyph.advance)
end
print(#assets.font('fonts/serif.ttf'):shape('office'))
```

### font:page(index)

Returns the texture of a page, counted from 1, with the glyphs used so far uploaded. An index out of range raises a `bad argument` error that ends with `page out of range`. A page of a TrueType font becomes a new, larger texture when it grows. So a page read earlier keeps only the glyphs of its time, and an app that draws from the page reads it again after using new glyphs. A font of many glyphs [lets go of pages](../graphics/text.md#pages-of-an-atlas) that nothing drew for a while, and asking for one raises `The font let go of page <page>, which nothing drew for a while. Ask for its glyphs again to find the page that holds them now.`. An app that draws from the pages itself asks for its glyphs with `font:glyph` or `font:glyphByIndex` in each frame.

```lua
local text = require('haylen.text')

local atlas = text.defaultFont():page(1)
print(atlas.width, atlas.height)
```

### font:toDistance(pixels, size)

Converts a length of `pixels` at a text `size` to the distance field units of the text shader, where 0.5 spans the spread of the field. This shows how far an outline or a glow can reach. Bitmap fonts return 0.

```lua
local text = require('haylen.text')

print(text.defaultFont():toDistance(3, 32))
```

### font:lineHeight(size)

Returns the height of one line of text at `size`.

```lua
local assets = require('haylen.assets')

local font = assets.font('fonts/title.ttf', {bakeSize = 64})
print(font:lineHeight(40))
```

### font:ascent(size)

Returns the distance from the top of a line to its baseline at `size`, which lines text up with other drawings.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local font = text.defaultFont()

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(font, 'Baseline', 100, 100, {size = 40})
        graphics2d.drawLine(100, 100 + font:ascent(40), 400, 100 + font:ascent(40), 1, '#FFFF4040')
    end,
})
```

### font:capHeight(size)

Returns how high the capital H of the font reaches above the baseline at `size`. A font without a capital H returns its ascent. Center a word of capitals or a number on a button or a badge by its cap height. The ascent keeps room for accents, so it would put the word too low.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local font = text.defaultFont()

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 100, 300, 80}, '#FF2C3147')
        local baseline = 140 + font:capHeight(48) / 2
        graphics2d.drawText(font, 'SCORE', 250, baseline - font:ascent(48), {size = 48, anchor = {0.5, 0}})
    end,
})
```

## FontFamily

A `FontFamily` is the set of faces of one typeface, with fallback fonts for the characters its faces lack, as the [text guide](../graphics/text.md#font-families) explains. Rich text draws with a family, and `graphics2d.drawText` and `text.measure` take one in place of a font. Two family values compare equal with `==` when they refer to the same family.

### text.newFontFamily(faces)

Makes a `FontFamily` from the table `faces`:

| Key | Type | Meaning |
| --- | --- | --- |
| `regular` | Font | The regular face, which every family needs. |
| `bold`, `italic`, `boldItalic`, `mono` | Font | The other faces, each one optional. |
| `fallbacks` | list of Font | Fonts for the characters a face lacks, such as a CJK, Arabic, Devanagari or symbol font, tried in order. |
| `systemFonts` | boolean | Draws what none of its fonts holds with the fonts of the system, `true` by default, as [fonts of the system](../graphics/text.md#fonts-of-the-system) explains. The value `false` draws the missing glyph of the face instead, which keeps the look of the text the same on every device. |

A family picks the font of every character with its marks as one unit, so a letter and its marks always come from one font. Each run of one font is shaped on its own. Rich text draws `[b]` and `[i]` with the real faces the family has and synthesizes the others. A TrueType face grows its strokes and leans its glyphs through its distance field. A bitmap face draws a bold glyph twice a native pixel apart and leans italic ones. The tag `[code]` uses the mono face, or the regular faces when the family has none.

A family without `regular` raises `A font family needs a regular face.`, a fallback that is not a font raises `A font family fallback must be a font.`, and unknown keys raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local serif = text.newFontFamily({
    regular = assets.font('fonts/serif.ttf'),
    bold = assets.font('fonts/serif-bold.ttf'),
    mono = assets.font('fonts/mono.ttf'),
    fallbacks = {assets.font('fonts/cjk.ttf'), assets.font('fonts/symbols.ttf')},
})
```

### Font family files

A file with the extension `.fontfamily` describes a family as JSON, and `assets.load` reads it as the `fontFamily` asset. Its keys are those of `text.newFontFamily`, with the path of a `.ttf`, `.otf`, `.ttc` or `.fnt` file of the package in place of each font. Its fonts load as the assets of their files, so a family and the code that loads one of its fonts share that font. A family file that changes in development leaves the cache, so the next load reads it again.

```json
{
    "regular": "fonts/serif.ttf",
    "bold": "fonts/serif-bold.ttf",
    "mono": "fonts/mono.ttf",
    "fallbacks": ["fonts/cjk.ttf", "fonts/symbols.ttf"]
}
```

```lua
local assets = require('haylen.assets')

local serif = assets.load('fonts/serif.fontfamily')
```

A file without `regular` raises `The font family "<path>" lacks the key "regular".`, a key that is not one of the keys above raises `Unknown key "<key>" in the font family "<path>".`, a path of a file that is no font raises `The font family "<path>" names "<font>", which is no font. Name a .ttf, .otf, .ttc or .fnt file, or a file of a font format that a plugin adds.`, and an empty fallback raises `The font family "<path>" names a fallback without a path. Give every fallback the path of its font.`.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `regular` | Font | read | The regular face. |
| `bold`, `italic`, `boldItalic`, `mono` | Font or `nil` | read | The other faces, `nil` for the faces the family lacks. |
| `fallbacks` | list of Font | read | The fallback fonts. |
| `systemFonts` | boolean | read | Whether the family draws what none of its fonts holds with the fonts of the system. |

```lua
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont()})
print(family.regular.nativeSize, family.bold, family.italic, family.boldItalic, family.mono, #family.fallbacks)
```

### family:select(style)

Returns the face that draws a style as one table: the `font`, and `syntheticBold` and `syntheticItalic`, which tell whether bold and italic are synthesized because the family lacks the real face. Its `loading` and `blank` are `false`, since a face of the family never waits for the fonts of the system. The table `style` takes `bold`, `italic` and `mono`.

```lua
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont()})
local face = family:select({bold = true})
print(face.font == family.regular, face.syntheticBold, face.syntheticItalic) -- true true false
```

### family:resolve(character, style)

Returns the font that draws `character` in a style, as the table `{font, syntheticBold, syntheticItalic, loading, blank}` of [`family:select`](#familyselectstyle). Its `loading` tells whether a font of the system that draws it is still to come, and its `blank` whether the text keeps an empty place for it meanwhile, until the first search ends. The font is the first of these that fits:

- For a character that shows as an emoji, by default or through U+FE0F, the first of the fonts below that draws it as a color glyph, and for one that U+FE0E asks to show as text, the first that draws it in the color of the text.
- The selected face, when it has a glyph for every code point of the character.
- The first fallback that has them, which synthesizes the styles asked for.
- The first font of the system that arrived and has them, in a family that uses them.
- The selected face or the first fallback that has the base letter of the character, without its marks.
- The selected face again, which draws its missing glyph. A family that uses the fonts of the system asks them for the character then, once, and `loading` is `true` until the answer comes. The character is a code point or a string, which may hold a letter with its marks. The table `style` takes `bold`, `italic` and `mono`, and an empty string raises a `bad argument` error that ends with `expected a character`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont(), fallbacks = {assets.font('fonts/cjk.ttf')}})
local face = family:resolve('世', {bold = true})
print(face.font == family.fallbacks[1], face.syntheticBold)
```

### text.systemFonts()

Returns the names of the faces of the system that families loaded so far, in the order they arrived, such as `'PingFangSC-Regular'` on Apple platforms, where a face is named by its PostScript name, or `'/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc#2'` elsewhere, where it is named by its file and its index in the file. The list is empty until a family asks for a character none of its fonts holds, and on the web, which has no fonts of the system, as [fonts of the system](../graphics/text.md#fonts-of-the-system) explains.

```lua
local text = require('haylen.text')

for _, name in ipairs(text.systemFonts()) do
    print(name)
end
```

### text.addFontFamily(name, family, options)

Adds a family under a name of the font library, which every lookup of a family by name shares, such as the `[font=name]` tags of rich text whose options give no family of that name, and returns a `Connection` that removes it. The argument `family` is a `FontFamily`, or a `Font` that becomes the regular face of a family that draws what it lacks with the fonts of the system. The family added last under a name answers, so a family replaces one of the engine, `default` or `monospace`, for [all text that uses it](../graphics/text.md#default-fonts), and the family before it answers again once it is removed. The family ends with the `owner` of `options`, or with the default owner, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. The [text guide](../graphics/text.md#font-families) explains the font library.

An empty name raises `A font family needs a name.`, the names `engine` and `engineMonospace` raise `The font family name "<name>" belongs to the engine. Add the family under another name, or under "default" or "monospace" to replace the fonts of the app.`, and unknown keys of `options` raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

scene.push({
    enter = function(self)
        local title = text.newFontFamily({regular = assets.font('fonts/title.ttf'), bold = assets.font('fonts/title-bold.ttf')})
        text.addFontFamily('title', title, {owner = self})
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText('[font=title][b]Night 3[/b][/font] begins', 40, 40, {size = 32})
    end,
})
```

### text.fontFamily(name)

Returns the family that a name of the font library answers with, or `nil` for a name that no family has. The names `default` and `monospace` always answer, with the family added last under them or with the family of the default font, whose mono face is the monospace font, and with the family of the monospace font. The names `engine` and `engineMonospace` answer with the fonts that the engine embeds, whatever families replace them.

```lua
local text = require('haylen.text')

local default = text.fontFamily('default')
print(default.regular.nativeSize, default.mono ~= nil, text.fontFamily('title'))
```

### text.fontFamilyNames()

Returns the names of the font library, `default` and `monospace` first and then the names that families were added under, in the order they were first added, without `engine` and `engineMonospace`, which no family replaces.

```lua
local text = require('haylen.text')

for _, name in ipairs(text.fontFamilyNames()) do
    print(name)
end
```

### family:measure(text, style)

Returns the width and height of `text` laid out in the family with `style`, like `font:measure` does. The style takes the text keys of `graphics2d.drawText`, where `bold` and `italic` pick the faces. Every character that the selected face lacks comes from the first fallback that has it.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont(), fallbacks = {assets.font('fonts/noto-sans-hebrew-regular.ttf')}})
print(family:measure('Shalom שלום', {size = 32}))
```

### family:layout(text, style)

Lays `text` out in the family and returns the same table as `font:layout`, where the `font` of every quad is the face or fallback that draws it.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont(), fallbacks = {assets.font('fonts/noto-sans-devanagari-regular.ttf')}})
local layout = family:layout('Hindi हिन्दी', {size = 32})
for _, quad in ipairs(layout.quads) do
    print(quad.font == family.regular, quad.position.x)
end
```

### family:outlines(text, style, options)

Returns the outlines of `text` like `font:outlines`, with the faces and the fallbacks of the family.

```lua
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont()})
local outlines = family:outlines('Sign', {size = 48, bold = true})
```

## RichText

A `RichText` is BBCode markup laid out with a font family. It caches its layout for its width and scale, runs its effects and its typewriter reveal as `richText:update(dt)` advances, and draws the moment it has reached. The [text guide](../graphics/text.md#markup) lists every tag and explains the effects and the reveal. A [text of the world](graphics3d.md#text3d) shows one in 3D too, and two values of one rich text are `==`.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `markup` | string | read and write | The markup. Setting another one lays the text out again and starts its effects and reveal over, and the one it has already changes nothing. |
| `maxWidth` | number | read and write | The width the paragraphs wrap at, 0 for none. |
| `balance` | string | read and write | How the wrapped lines of every paragraph share its words. |
| `scale` | number | read and write | Multiplies every size of the text. A scale that is not positive raises `Rich text needs a positive scale.`. |
| `family` | FontFamily | read and write | The family of text without a `[font]` tag. Setting a `Font` makes it the regular face of a family of its own, which draws what it lacks with the fonts of the system. |
| `bold`, `italic` | boolean | read and write | Whether all the text is bold or italic, as if inside `[b]` or `[i]`. |
| `color` | Color | read and write | The color of text without a `[color]` tag. |
| `align` | string | read and write | The alignment of paragraphs without their own, like the `align` option. |
| `direction` | string | read and write | The direction of paragraphs without a `[p dir]` of their own, like the `direction` option. |
| `tableDirection` | string | read and write | The direction that tables lay their columns in, like the `tableDirection` option. |
| `language` | string | read and write | The BCP 47 language tag the text is shaped for. |
| `lineSpacing` | number | read and write | The distance between lines as a multiple of their height. |
| `lineHeight` | string | read and write | How tall the lines are, like the `lineHeight` option. |
| `revealSpeed` | number | read and write | The characters per second that the typewriter reveal shows, 0 for everything at once. |
| `underlineLinks` | boolean | read and write | Whether `[url]` text is underlined. |
| `ligatures` | boolean | read and write | Whether letters outside `[code]` join into the ligatures of the font. |
| `code` | boolean | read and write | Whether all of the text lays out as code. |
| `pixelSnap` | boolean | read and write | Whether every line draws on whole pixels of the destination. |
| `visibleCharacters` | integer | read and write | How many characters show. Setting it moves the reveal there, and a reveal that runs continues from there, while a negative count shows everything. |
| `visibleRatio` | number | read and write | The share of characters that show, from 0 to 1. Values outside that range count as its ends, and NaN raises `The visible ratio of rich text must be a number.`. |
| `characterCount` | integer | read | The characters of the text: one per cluster, which is a letter with its marks, a conjunct or a ligature, and one per image or icon. |
| `revealing` | boolean | read | Whether the reveal still has characters to show. |
| `time` | number | read | The seconds the text has run, which drive its effects. |

The option properties take the values of the [rich text options](#rich-text-options). Setting one to another value lays the text out again, while its effects keep their time and its reveal keeps the count that shows. Only `color` keeps the layout, so a tween may move it in every frame at no cost. A text that shows whole stays whole, so a `revealSpeed` set later reveals it only once `visibleCharacters` moves back, and a `revealSpeed` of 0 shows the rest at once. The base `size` and the `fonts` of `[font]` tags stay the ones the text was made with, and `scale` resizes the whole text.

```lua
local text = require('haylen.text')

local line = text.newRichText('Hello [b]there[/b]', {revealSpeed = 20})
line:update(0.25)
print(line.visibleCharacters, line.characterCount, line.revealing, line.time)
line.visibleRatio = 1
line.markup = 'Goodbye'
line.maxWidth = 400
line.scale = 1.5
line.family = text.defaultFont()
line.bold = true
line.italic = true
line.color = '#FFFFD070'
line.align = 'center'
line.direction = 'leftToRight'
line.language = 'en'
line.lineSpacing = 1.3
line.lineHeight = 'uniform'
line.revealSpeed = 0
line.underlineLinks = false
```

### richText:update(dt)

Moves the effects and the reveal `dt` seconds forward. A `dt` that is negative or not finite raises `Rich text moves forward by a number of seconds that is finite and not negative.`. A `[pause=seconds]` tag holds the reveal before the next character, and `[speed=factor]` reveals the text inside it faster or slower. An image that was still loading takes its room once it arrives, at the next update.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local dialogue = text.newRichText('Wait for it...[pause=1] [shake]Boo![/shake]', {size = 40, revealSpeed = 15})

scene.push({
    update = function(self, dt)
        dialogue:update(dt)
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText(dialogue, 100, 100)
    end,
})
```

### richText:size(maxWidth)

Returns the width and height of the text block. With `maxWidth`, it returns the size the block would take wrapped at that width, without changing the width of the text, which is how a panel measures text before it places it. The layouts of the last few widths stay cached.

```lua
local text = require('haylen.text')

local label = text.newRichText('[size=48]Score[/size] 1200 points this round')
local width, height = label:size()
local narrowWidth, narrowHeight = label:size(200)
print(width, height, narrowWidth, narrowHeight)
```

### richText:linkAt(x, y)

Returns the payload of the `[url]` link under a point of the text block, relative to its top-left corner, or `nil`. A link without a payload, such as `[url]https://haylen.dev[/url]`, uses its text. A link that the reveal has not reached is not there yet: all of it answers once its first character shows.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local text = require('haylen.text')

local help = text.newRichText('Read the [url=manual]manual[/url] or the [hint=Frequently asked questions]FAQ[/hint].', {size = 28})

scene.push({
    update = function(self, dt)
        local x, y = input.mousePosition()
        if input.mousePressed('left') then
            print(help:linkAt(x - 100, y - 100))
        end
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText(help, 100, 100)
    end,
})
```

### richText:hintAt(x, y)

Returns the text of the `[hint]` under a point of the text block, relative to its top-left corner, or `nil`. Like a link, a hint answers once its first character shows.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local text = require('haylen.text')

local help = text.newRichText('Ask the [hint=The old keeper of the lighthouse]keeper[/hint].', {size = 28})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText(help, 100, 100)
        local x, y = input.mousePosition()
        local hint = help:hintAt(x - 100, y - 100)
        if hint then
            graphics2d.drawText(nil, hint, x + 16, y + 16, {size = 20})
        end
    end,
})
```

### richText:frame()

Returns the text as it draws at this moment, with its effects applied and the characters that the reveal has not reached hidden. The table has `size` (`Vec2`), `lineCount` and these lists:

| Field | Entries |
| --- | --- |
| `glyphs` | `char` (the first code point of its character), `index` (the glyph index in its font), `character` (counted from 1), `rect` (the quad), `baseline`, `color`, `visible`, `size` (the text size), `syntheticBold` and `syntheticItalic`, and for a color glyph `image`, the `VectorImage` of its colors, in the order the lines show them. |
| `boxes` | `kind` (`'background'`, `'underline'`, `'strike'`, `'rule'`, `'cellBackground'` or `'cellBorder'`), `rect`, `color` and `visible`. |
| `images` | `rect`, `texture` and `visible` of every image and icon. |
| `links` | `rect`, `link` and `visible` of every piece of a link, several when it wraps. All of them are visible once the first character of the link shows. |
| `hints` | `rect`, `hint` and `visible` of every piece of a hint, visible like the pieces of a link. |
| `characters` | `rect`, `first` and `last`, the code points of the text without markup that it draws, counted from 1, where paragraphs end with a line break, and `rightToLeft` of every character in reading order. |
| `lines` | `rect`, `baseline` and `rightToLeft` of every line. |

```lua
local text = require('haylen.text')

local laid = text.newRichText('[b]Bold[/b] and [url=more]a link[/url]'):frame()
for _, glyph in ipairs(laid.glyphs) do
    print(glyph.char, glyph.rect.x, glyph.syntheticBold)
end
print(#laid.links, laid.links[1].link)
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

Returns the next match of `query` as the table `{from, to}`, the offsets where it starts and ends, or `nil`. The table `options` is optional and takes `from`, the offset to search from, `0` by default, `backward`, which finds the last match that ends before `from`, `false` by default, `wrap`, which goes on from the other end of the text, `true` by default, `matchCase`, `false` by default, `wholeWord`, `false` by default, and `regex`, `false` by default. Without `matchCase`, letters compare by the case folding of Unicode, so `Ä` finds `ä`. With `wholeWord`, a match stands between characters that are no letters, digits or underscores. With `regex`, `query` is a regular expression in the syntax of Perl, which matches inside one line and finds no match of no characters. It knows the properties of Unicode, so without `matchCase` every letter compares by its case folding, and `\w`, `\d` and `\b` know the letters and digits of every script. A query that is no valid regular expression raises `The search "<query>" is not a valid regular expression.`. Each match of a line runs within a bound of steps, depth and memory, so a pattern that backtracks without end, such as `(a|aa)+$` over a long run of `a`, raises `The search "<query>" is a regular expression that needs more work than a search allows on line <line> of the text.` instead of holding the app.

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
local match = document:find('(\\w+) = (\\d+)', {regex = true})
print(document:expand('(\\w+) = (\\d+)', match.from, match.to, '$2 = $1', {regex = true}))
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
| `minWidth` | number | The narrowest the text wraps to without breaking inside a word: its widest word, where the parts of a path or a hyphenated name count apart, and so do the parts of a word between its places of the kind `'hyphenated'`, each with its hyphen. A `maxWidth` narrower than it breaks that word between its characters. |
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
| `A font family needs a regular face.` | The faces of `text.newFontFamily` lack `regular`. |
| `A font family fallback must be a font.` | A fallback of `text.newFontFamily` is not a font. |
| `A bitmap font needs one texture for each of its <count> pages.` | The pages of `text.newBitmapFont` have another count. |
| `A bitmap font page needs a texture.` | A page of `text.newBitmapFont` is not a texture. |
| `A bitmap font needs a positive size and line height.` | The BMFont file has no positive size or line height. |
| `A bitmap font character lies on page <page>, which the font does not have.` | A character of the BMFont file names a page it lacks. |
| `A BMFont file needs its "info" and "common" lines.` | The text file lacks these lines. |
| `A BMFont file needs its "info" and "common" blocks.` | The binary file lacks these blocks. |
| `A BMFont file must name the image of every page.` | A page of the file has no image. |
| `BMFont line <line> has a quote that never ends.` | A quoted value of the text file never closes. |
| `BMFont line <line> needs a whole number for "<key>".` | A value of the text file is not a whole number. |
| `BMFont line <line> needs a page count from 0 to 65535.` | The page count of the text file is out of range. |
| `BMFont line <line> names a page the "common" line does not count, or no file.` | A page line of the text file is wrong. |
| `BMFont line <line> needs a page from 0 to 65535.` | The page of a character of the text file is out of range. |
| `Only version 3 of the binary BMFont format is supported.` | The binary file has another version. |
| `The binary BMFont file ends in the middle of a block.` | The binary file is cut short. |
| `The binary BMFont file has a block of unknown type <type>.` | The binary file holds a block it should not. |
| `The "<block>" block of the binary BMFont file is shorter than its <size> bytes of fields.` | The `info` block of the binary file holds fewer than 14 bytes, or its `common` block fewer than 15. |
| `A grid font needs cells at least one pixel wide and tall.` | The cells of `text.newGridFont` are too small. |
| `A grid font cannot have a negative spacing or margin.` | A gap of `text.newGridFont` is negative. |
| `A grid font needs the characters of its cells.` | The `characters` of `text.newGridFont` are empty. |
| `The grid font image holds <cells> cells, fewer than its <count> characters.` | The image of `text.newGridFont` has too few cells. |
| `Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.` | A style of `font:measure`, `font:layout`, `family:measure` or `family:layout` has a value that is not finite. |
| `The font has no glyph with index <index>.` | The index of `font:glyphByIndex` is past the glyphs of a TrueType font. |
| `The glyph is larger than the largest font atlas the device can hold.` | A glyph cannot fit any atlas. |
| `The font let go of page <page>, which nothing drew for a while. Ask for its glyphs again to find the page that holds them now.` | `font:page` asks for a page that a TrueType font of many glyphs let go of. |
| `A bitmap font has no outlines. Use a TrueType or an OpenType font.` | A text of `font:outlines` or `family:outlines` takes a bitmap font. |
| `The tolerance of the outlines of a text must be a finite number of 0 or more.` | The `tolerance` of `font:outlines` or `family:outlines` is negative or not finite. |
| `Rich text needs a finite maximum width.` | The `maxWidth` of rich text is not finite. |
| `Rich text needs a positive size, scale and line spacing.` | A size, scale or line spacing of rich text is not positive. |
| `Rich text cannot reveal at a negative speed.` | The `revealSpeed` of rich text is negative. |
| `Rich text moves forward by a number of seconds that is finite and not negative.` | The `dt` of `richText:update` is wrong. |
| `The visible ratio of rich text must be a number.` | The property `richText.visibleRatio` got NaN. |
| `A text effect cannot change or lay out the rich text it runs on.` | An effect changed or measured its own text. |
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
