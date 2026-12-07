# 📖 `haylen.text`

The module `haylen.text` holds text as data, apart from any GUI. It lays text out once, so a text that an app draws every frame never shapes again.

```lua
local text = require('haylen.text')
```

| Function | Returns | Section |
| --- | --- | --- |
| [`text.layout(font, text, style)`](#textlayoutfont-text-style) | A text shaped once | [TextLayout](#textlayout) |

## Layouts

A layout is a text shaped and placed once with a font and a style: its glyphs, its lines and its size. [`graphics2d.drawText(layout, x, y, style)`](graphics2d.md#graphics2ddrawtextlayout-x-y-style) draws it every frame without shaping it again, in any color. The [text guide](../graphics/text.md) explains fonts, shaping and layout.

### text.layout(font, text, style)

Lays the UTF-8 `text` out with `font`, a `Font` or a `FontFamily` of [`haylen.graphics`](graphics.md), or with the default font of the engine when `font` is `nil`, and returns a `TextLayout`. The table `style` is optional and takes the [text style](graphics2d.md#text-style), whose size, wrap, alignment, direction and other keys of layout shape the text. The layout keeps its font alive for as long as Lua holds it. A key that no text style has raises `Unknown option "<key>".`.

```lua
local text = require('haylen.text')

local message = text.layout(nil, 'A long message that wraps inside its panel.', {size = 32, maxWidth = 400})
print(message.lineCount, message.width, message.height)
```

## TextLayout

A `TextLayout` is the result of [`text.layout`](#textlayoutfont-text-style). It never changes, so it is safe to keep and draw for as long as the text stays the same.

| Property | Type | Meaning |
| --- | --- | --- |
| `size` | Vec2 | The width and height of the block of text, in the units of the style. |
| `width` | number | The width of the block. |
| `height` | number | The height of the block. |
| `lineCount` | integer | The lines of the text. |
| `characterCount` | integer | The characters that the layout places, where a letter with its marks or the letters that a ligature joins count once and a line feed counts none. |
| `waitingForFonts` | boolean | Whether a character that no font of the text holds waited for a font of the system, so laying the text out again once the font arrives draws it. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local title = text.layout(nil, 'Tiny Island', {size = 64})

scene.push({
    renderUi = function(self)
        graphics2d.beginScreen()
        -- The title is centered on the screen by its width.
        graphics2d.drawText(title, 960 - title.width / 2, 80, {color = '#FFFFD166'})
    end,
})
```
