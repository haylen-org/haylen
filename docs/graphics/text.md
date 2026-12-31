# 🔤 Text

This guide explains how Haylen draws text. It is for app developers who show text in any language, from a score on the HUD to a dialogue in Arabic or a page of rich text. It covers fonts, font families and bitmap fonts, and how glyphs are made and drawn. It explains how text in every script is shaped, ordered in its direction and broken into lines. It goes on with the markup of rich text, its effects and typewriter reveal, and how 2D drawing and the UI show it, and it ends with the documents that editors work on, with their undo, highlighting and search. The [`haylen.graphics` reference](../lua-api/text.md#font) lists the font API, the [`haylen.graphics2d` reference](../lua-api/text.md#richtext) the rich text API, and the [`haylen.ui` reference](../lua-api/ui.md#uirichtextproperties) the `richText` component.

## Fonts

Haylen has two kinds of fonts, and every function that takes a font takes either kind: `graphics2d.drawText`, `text.measure`, the families of rich text and the text objects of Tiled maps.

- A TrueType or OpenType font draws through a signed distance field. That is a single-channel image that stores, for every pixel, how far it lies from the edge of a glyph. One atlas serves every text size, and the text shader draws outlines, bolder strokes, blurred shadows and glows from the same field.
- A bitmap font draws prepared images, pixel for pixel at its own size, as [bitmap fonts](#bitmap-fonts) explains.

A text size is the height of the em square of the font, the square its designer draws every glyph in. So faces and fallback fonts of one size line up whatever their proportions. A line is as tall as the ascent, descent and line gap of the font at that size. The functions `font:lineHeight`, `font:ascent` and `font:capHeight` report these heights, and `font:capHeight` tells how high the capital H reaches, which centers a word of capitals on a button.

The field reaches `spread` pixels past a glyph at the bake size, 8 by default, and that reach bounds every effect. Take a text size of 24 and the default bake size of 48. There an outline, a glow and a blur together reach at most 4 pixels, and a little less when small text smooths its edges over more of the field. Effects that would reach further shrink together, so the box of a glyph never shows. Load a font with a larger `spread` to reach further. Outlined text draws every outline first and every fill over them, so a wide outline never covers the letters beside it.

The bake size, the spread and the first `atlasSize` must be positive and at most the maximum texture size of the device, since no atlas could hold a larger glyph. The atlas grows as new glyphs are used, by doubling its page and then by starting [more pages](#pages-of-an-atlas). A page that grew is a new texture, so text drawn earlier in the same frame keeps the image it was measured on.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local title = assets.font('fonts/title.ttf', {bakeSize = 64, spread = 12})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(title, 'Island', 40, 40, {size = 96, outlineWidth = 6, outlineColor = '#FF402000'})
    end,
})
```

## How glyphs are drawn

Fonts live in `engine/include/haylen/text/`. Both kinds sit behind one interface, `text::Font`, which lays plain text out the same way for both: shaped glyphs at a native size, and texture pages that hold them.

The class `text::TrueTypeFont` shapes text with HarfBuzz and draws through the distance field, except the color glyphs that [color emoji](#color-emoji) describes:

- A glyph is made by its index in the font the first time a string uses it. HarfBuzz reads its outline: lines, quadratic curves and the cubic curves of CFF fonts.
- The engine turns the outline into its exact distance field: every pixel holds its distance to the nearest edge, which msdfgen measures. A pixel measures only the edges that can lie nearest to it, so a glyph of many strokes costs little more than a simple one. The field works at the `bakeSize` of the font, 48 by default, which is the size of the em square, with a distance `spread` of 8 pixels.
- The field comes from the whole outline. The quadratic curves of TrueType fonts and the cubic curves of the `CFF` outlines of many `.otf` files work alike, so both kinds draw cleanly at every size. Contours that overlap, as in the glyphs of many variable fonts, keep their shared inside whole.
- The fields are packed in shelves into a single-channel atlas of half floats that starts at `atlasSize` pixels square, 512 by default, rounded up to a power of two. Half floats keep the distances finer than a byte, which would put steps into the blended distance that the sharp edge of the text shader turns into visible differences between GPUs. The GPU blends the four texels around each point of a glyph in one lookup. A GPU tells 256 places between two texels apart, so the text shader moves each point to the nearest of them, counted from the corner of the glyph, and a page with sides of a power of two keeps that place exact. So one text draws the same pixels wherever its glyphs sit in the atlas, whichever text the font drew before it. A full page doubles its shorter side and keeps every glyph where it was, up to 2048 pixels on a side, and then the next page starts. A single glyph whose field could not fit even the largest atlas raises `The glyph is larger than the largest font atlas the device can hold.` before its field is computed.
- The atlas is a dynamic texture. The glyphs that the draws of a frame added and the exact fields that arrived reach the GPU together, once per frame before its passes, each region of the atlas on its own. Neighbors on a shelf share one region, and glyphs far apart never send the page between them. A page that grew becomes a new texture, so text drawn earlier in the frame keeps the image its coordinates were made for.

### Pages of an atlas

A text in English needs one page. A page of 2048 pixels holds about 960 Chinese, Japanese or Korean characters at the default bake size, so a font of a reader or a chat takes several. A page of that size takes 8 MB on the GPU and as much in the copy that the engine keeps, and one growth never copies or sends more than that.

All fonts share one bound of memory, which counts both copies and follows the device: a 64th of its memory, from 32 to 256 MB, or 64 MB where the device does not tell its memory. Past the bound, the page that drew longest ago goes, as another page starts or a few frames after the screen changed:

- A page that this frame or the one before it drew always stays. A screen that shows more characters than the bound holds takes the memory it needs and shows whole.
- A text whose page went is not laid out again. Its glyphs take new places as it draws, in the same frame, so a text that scrolls back shows at once.
- A page keeps its number for good, and no other page takes it later.

The buffers that draw new glyphs grow with the largest one. They go once no new glyph came for two seconds, so a screen with one huge title leaves nothing behind.

The glyphs of a text that lie on several pages, or in several fonts of a family, draw page by page. So a paragraph that mixes Chinese and Latin letters costs one draw call for each page, and not one each time the script changes.

The class `text::BitmapFont` draws BMFont files and grids of equal cells from their own RGBA pages, pixel for pixel at their native size, through the sprite program.

### New glyphs

A glyph has its measures and its place in the atlas as soon as a string uses it, so a layout is right at once and nothing moves later. Its field comes in the same frame, before the frame reaches the GPU, so no text ever shows a blank:

1. The first glyphs of the frame take their exact fields at once, on the threads of the task pool, with the frame thread among them. They follow the order of the text, and their work stays under a fixed bound, counted in pixels of the fields times the lines and curves of the outlines. The bound counts work and never time, so one text gives the same frames on every machine. The first glyph of a frame is always exact.
2. Each glyph past the bound takes a first picture, which the engine makes from the pixels that the outline covers. That costs a tenth of the exact field for a character of many strokes. Its edge lies about a tenth of a pixel of the atlas from the exact one, and it carries outlines, glows, weights and blurs like the exact field.
3. A task builds the exact field of each of those glyphs, which takes the pixels of the first picture a few frames later. These tasks keep at most half of the workers busy, so the sounds, images and paths that the app asks for meanwhile never wait behind a page of text. The glyph keeps its place, its size and its advance, and only its corners get sharper.

So a character that a person types is exact in its first frame, and a page of new text shows whole and gets its last sharpness while the person starts to read it.

Some draws never show a first picture:

- The first frames of an app stay incomplete until every glyph they draw is exact, so the splash screen covers them, as [splash screens](../tools/distribution.md#splash-screens) explain.
- An image that lasts longer than its frame takes the exact fields before it draws. That is a canvas of `graphics2d.beginTarget`, a capture of `graphics.beginCapture` and a read of the screen. A capture that every frame draws again, such as a live minimap, says so with [`everyFrame`](../lua-api/graphics.md#graphicsbegincapturetarget-options) and draws text the way the screen does.
- Text in the world of 3D takes the exact fields too, since its glyphs are images of their own.
- A `text::TrueTypeFont` that C++ code makes on its own, without the typesetter of the font library, builds every field in its call of `sync`.

A page runs its tasks on its one thread. The exact fields build there in the share of each frame that the event loop has, and the first pictures of a frame build one after another. A frame that shows 500 new Chinese characters spends about 100 ms on them in the browser of a fast computer, and several times that on a phone. An app that shows such a page of text measures it ahead, in parts, while a loading view shows. A measured text has its glyphs in the atlas:

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')
local timer = require('haylen.timer')

local chapter = {
    paragraphs = {'第一章', '山高月小，水落石出。'},
    load = function(self, context)
        for index, paragraph in ipairs(self.paragraphs) do
            text.measure(nil, paragraph, {size = 28, maxWidth = 800})
            context:progress(index / #self.paragraphs)
            timer.waitAsync(0):await()
        end
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, table.concat(self.paragraphs, '\n'), 60, 60, {size = 28, maxWidth = 800})
    end,
}

scene.replace(chapter, {duration = 0.4})
```

## Fonts from any package

A font file is data that anyone can make, and an app may download and launch another app with fonts of its own. So the engine reads every TrueType and OpenType file through HarfBuzz alone, which checks every table, offset and count of a file before it uses them. The private class `text::FontFile` opens a file with HarfBuzz for both places that read fonts: the distance fields of `text::TrueTypeFont`, and the faces of the system that a font family draws what it lacks with. The [font formats of plugins](#font-formats-of-plugins) add the files of other formats.

- A file that no format reads raises `The font "<path>" is damaged, or it is not a file of a font format that the engine or a plugin reads, which are .ttf, .otf, .ttc.` from `assets.font`.
- A TrueType or OpenType file must hold glyphs, a character map, outlines in a `glyf`, `CFF` or `CFF2` table, and an ascender above its descender. One that lacks a part of these raises `Font data is not a valid TrueType or OpenType font.`.
- A table that a file damages reads as missing. A glyph whose outline lies outside its table, or whose parts are made of the glyph itself, draws nothing, and a character map that counts more entries than it holds maps no character. A glyph that the character map or a substitution names past the glyphs of the file is the glyph of missing characters.
- A glyph whose box reaches more than 65536 font units from its origin, farther than any coordinate of a font file can reach, has no box and draws nothing. The box of a color glyph, which its layers and their transforms paint, is held to the same reach.

```lua
local assets = require('haylen.assets')

local loaded, font = pcall(assets.font, 'downloads/fonts/title.ttf')
if not loaded then
    print('The downloaded font could not be read: ' .. tostring(font))
end
```

The text program draws the glyphs of distance field fonts. It smooths the edge over how much the field changes across one pixel of the screen, which keeps edges crisp when text is scaled. It reads that change from the field half a pixel to each side of the point, or a quarter of a texel for letters so large that half a pixel is less. The point moves linearly across the glyph, so its own derivatives are exact on every GPU, while the derivatives of the field itself differ between GPUs that take them for each pixel and GPUs that take them once for each block of four pixels. A glyph without a visible outline and without softness, which is the fill of most text, is its fill alone, so the shader skips the work of the outline and the softness for it, and its quad ends one pixel past its box, where its edge has faded out, instead of covering the whole spread of the field, which only outlines, glows and shadows reach into. It reads four values of every glyph from its instance:

- The weight spreads the glyph along its baseline: the shader reads the field twice, moved left and moved right, and fills what either covers. This is how synthetic bold widens the strokes of a face that a family lacks, while the gaps above and below the strokes, such as the one between the dot of an i and its stem, stay as open as the font draws them.
- The outline is a second threshold of the same field, filled with the flash color. The fill covers it with premultiplied colors, so every edge blends its coverage once.
- The softness widens the edge into a blur, for soft shadows and glows.
- The skew leans the quad around the baseline in the vertex shader. This is how synthetic italic slants.

The outline, the weight, the softness and the smoothing of the edge on screen add up, since the weight moves the glyph toward the sides of its quad. Together they stop a sixteenth of the field short of the border of the quad of the glyph, where the field fades out. When they would reach further, they shrink together, so no size or scale shows the box of a glyph.

Text with effects draws in layers. A shadow draws every glyph once more before the outlines: moved by its offset, in the shadow color and softened by its blur. The shadow of a bitmap glyph is its silhouette. Every outline draws next, as glyphs whose fill is transparent, and every fill draws over them. So the outline of a letter never covers the letters beside it.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Game over', 960, 540, {size = 96, anchor = {0.5, 0.5}, outlineWidth = 4, outlineColor = '#FF000000', shadowOffset = {6, 6}, shadowColor = '#80000000', shadowBlur = 4})
    end,
})
```

## Font formats of plugins

The engine reads TrueType and OpenType fonts and collections, and a plugin adds any other format, such as a packed web font or a font of drawn emoji. The formats are the `text::FontFormats` of the font library, `getFormats()`, and every font file goes through them: the files of `assets.font`, those of families and themes, and the faces of the system. A file that a format of a plugin recognizes by its bytes reads through it before the engine, the format added last first, and a plugin can read `.ttf` files in its own way like this too.

A `text::FontFormat` gives a font one of two things:

- The bytes of an OpenType font that its file packs. The engine reads them like any font, with their shaping tables and their color glyphs.
- A `text::FontFace` of its own, for a file that is no OpenType font. The face gives its em square and the heights of its lines, finds the glyph of a character, measures it, and either draws its outline into a pen or paints it in its own colors at the size the engine asks for. Its outlines draw through the distance field, so they stay sharp at any size and take outlines, weights and shadows.

A face draws a glyph for each letter, and a [shaper](#shapers-of-plugins) joins letters and places marks for it. A format runs on the workers that load fonts, so it keeps no state of a file. Its extensions load as `font` once the plugin adds them with [`assets.addExtensions`](../lua-api/assets.md#assetsaddextensionstype-extensions-options) or `assets::Manager::addExtensions`. The fonts that a format opened stay when the format leaves.

<!-- example
struct PackedFontFormat : haylen::text::FontFormat {
    std::span<const std::string_view> getExtensions() const noexcept override;
    bool recognizes(std::span<const std::uint8_t> file) const override;
    Decoded decode(std::vector<std::uint8_t> file, unsigned int face) const override;
};
struct PackedFontsPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/text/FontLibrary.hpp"

void PackedFontsPlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::text::FontLibrary>().getFormats().add(std::make_shared<PackedFontFormat>(), getLifetime());
    engine.getAssets().addExtensions("font", {".woff2"}, getLifetime());
}
```

A plugin of any language adds its formats to the registry `haylen.text.FontFormats` of the [plugin contract](../tools/contract.md), whose interfaces `FontFormat` and `FontFace` hold the same functions.

## Gradient text

A gradient fills the glyphs of a text with colors that blend from stop to stop, the way a golden title or a fiery damage number looks. The style key `gradient` of plain text, the tag `[gradient]` of rich text and the property `gradient` of a [label](../lua-api/ui.md#uilabelproperties) take it. It runs across each line of the text, from the top of the line to its bottom unless it names another angle, so every line of a title shows the whole gradient. A gradient at an angle reaches its first and last colors at the two corners of the box of the line that lie furthest along its direction, like the [gradients of images](../lua-api/graphics.md#gradients).

The text program blends the colors in the shader, so the edge of every glyph stays as sharp as plain text, and the gradient turns and stretches with the text. A gradient holds 1 to 4 color stops, which the record after each glyph in the instance stream carries. The colors blend premultiplied by their alpha and multiply the color of the text, so the alpha of the text still fades a gradient. Outlines, shadows and glows keep their own colors and draw under the gradient. Bitmap fonts and color glyphs keep their colors, since only the distance field gives the text program a glyph to fill, and a draw with a gradient takes no material.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local gold = {stops = {{0, '#FFFFF4C2'}, {0.45, '#FFF6C26B'}, {0.55, '#FFC8861E'}, {1, '#FF7A4A10'}}}
local frost = text.newRichText('A [gradient=#FF7FE3FF,#FF2E5BFF]Frost[/gradient] bolt', {size = 48})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Treasure', 960, 300, {size = 120, anchor = {0.5, 0.5}, gradient = gold, outlineWidth = 6, outlineColor = '#FF2A1600'})
        graphics2d.drawText(nil, '-128', 960, 500, {size = 72, anchor = {0.5, 0.5}, rotation = 0.2, gradient = {colors = {'#FFFFE066', '#FFFF3B30'}, angle = 0}})
        graphics2d.drawRichText(frost, 760, 640)
    end,
})
```

## Sharp small text

Small text looks sharpest when its glyphs start on whole pixels, since a baseline between two pixel rows spreads every horizontal stroke over both. The style option `pixelSnap` moves every line of plain text so its left edge lands on a pixel column of the destination. This keeps centered and right-aligned lines as crisp as the others. It also puts the baseline on a pixel row. It works in whatever units the canvas uses and at any zoom, so text that moves steps from pixel to pixel instead of shimmering. Text that turns, or that draws in a canvas whose view turns, keeps its exact place, because no pixel row runs along its baselines. The option `pixelSnap` of [rich text](#markup) does the same for its lines, and the text of the UI always draws this way.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Ammo 12 / 30', 40.3, 1020.6, {size = 18, pixelSnap = true})
    end,
})
```

## Bitmap fonts

A bitmap font draws prepared images: the pages of a BMFont file, the text or binary font format that bitmap font tools write, or an image of equal cells. It draws pixel for pixel at its native size and scales at other sizes. It keeps the colors of its images, which the text color multiplies, and draws nothing for the characters it lacks. It has no distance field, so it takes no outline, glow or blur, and its shadow is the silhouette of its glyphs in the shadow color. Load BMFont files with nearest filtering for crisp pixel art.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local pixel = assets.font('fonts/pixel.fnt', {filter = 'nearest'})
local digits = assets.load('fonts/digits.png', 'gridFont', {characters = '0123456789', cellWidth = 12, cellHeight = 16, filter = 'nearest'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(pixel, 'PRESS START', 40, 200, {size = pixel.nativeSize * 2})
        graphics2d.drawText(digits, '1200', 40, 280, {size = 32, shadowOffset = {2, 2}, shadowColor = '#FF000000'})
    end,
})
```

## Default fonts

The engine embeds two fonts from `engine/fonts/`, each with its license. Roboto Medium is the default font, which `text.defaultFont()` and `text::FontLibrary::getDefaultFont()` return and which text without a font draws with, through the family `default`. Space Mono is the monospace font of the UI and the mono face of the default family, which draws the `[code]` of rich text.

An app or a plugin replaces either font with a family of its own under the name `default` or `monospace`. The family takes the place of the one of the engine everywhere while its owner lives: in text without a font, in the text objects of Tiled maps, in the themes of the UI that name it, in rich text, in the text components of nodes, and in the mono face of the default family when it is the monospace one. Then the font of the engine answers again.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

text.addFontFamily('default', assets.font('fonts/body.ttf'), {owner = self})
```

The families `engine` and `engineMonospace` always mean the fonts that the engine embeds, laid out by the engine alone without the shapers and the segmenters of plugins. The error screen, the statistics and the windows of the developer tools draw with them, so they show whatever an app adds. No family can be added under these two names.

The function `assets.font(path, options)` loads other fonts, TrueType or BMFont by the extension of the file. A larger `bakeSize` keeps corners sharper at large sizes, at the price of atlas space. Each font has its own atlas, so switching fonts between draws starts a new draw call. The [assets reference](../lua-api/assets.md#assetsfontpath-options) describes the options.

```lua
local text = require('haylen.text')

local font = text.defaultFont()
print(font.nativeSize, font:lineHeight(32))
```

## Font families

A family groups the faces of one typeface: regular, bold, italic, bold italic and mono. It adds fallback fonts for the characters its faces lack. A fallback can be an Arabic, Hebrew, Devanagari or Thai font, a CJK font for Chinese and Japanese, or a symbol font for arrows and stars.

Layout picks the font of each run from its style and from each character, where a character is a letter with its marks as one unit. A character that shows as an emoji, by default or through U+FE0F, takes the first of these fonts that draws it as a color glyph, and one that U+FE0E asks to show as text the first that draws it in the color of the text. Any other character takes the first font that has every code point of the character: the face, then each fallback in order, then the [fonts of the system](#fonts-of-the-system) that arrived. When none has every code point, the first font that has its base letter draws it. When none has it, the face draws its missing glyph box. Spaces, punctuation and digits keep the font of the text before them, so an Arabic sentence stays in the Arabic font up to its full stop. The fonts of the Noto family cover every script with a consistent look, and a fallback for each script the game shows is enough.

A style that the family has no face for is synthesized from the face it has:

- A distance field face spreads its strokes to the left and to the right by 3 percent of the text size and widens its advance to match. A heavy face whose letters have small holes spreads them less: at most a quarter of the width of the counter of its letter o, so the counters keep at least half their width and letters such as e, a and o stay open. The spread runs along the baseline only, so the dot of an i never joins its stem. It leans italic glyphs by one fifth of their height around the baseline in the vertex shader.
- A bitmap face draws a bold glyph a second time one native pixel to the right, and leans italic glyphs the same way.
- A fallback font synthesizes the bold and italic its run asks for.
- The tag `[code]` uses the mono face, or the regular faces when the family has none.

The functions `graphics2d.drawText` and `text.measure` take a family in place of a font, which draws text in every script its fonts cover.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')

local story = text.newFontFamily({
    regular = assets.font('fonts/serif.ttf'),
    bold = assets.font('fonts/serif-bold.ttf'),
    italic = assets.font('fonts/serif-italic.ttf'),
    mono = assets.font('fonts/mono.ttf'),
    fallbacks = {assets.font('fonts/cjk.ttf')},
})
local face = story:select({bold = true, italic = true})
print(face.syntheticBold, face.syntheticItalic)
```

A family can also live in a `.fontfamily` file of the package, which names each font by its path, as [font family files](../lua-api/text.md#font-family-files) describes. The function `assets.load` reads it, and its fonts load as the same assets that their files load as alone.

```lua
local story = assets.load('fonts/story.fontfamily')
```

The font library gives families names that every part of the app shares. It always holds `default`, the family of the default font with the monospace font as its mono face, and `monospace`, the family of the monospace font. The function `text.addFontFamily` adds a family under a name while its owner lives, and the family added last under a name answers, so a plugin or a scene covers a family and the one before it answers again once it ends. A `[font=name]` tag of rich text takes the family that its `fonts` option gives the name, and otherwise the family of the library, and drawn rich text lays itself out again when the family of a name changes. The [graphics reference](../lua-api/text.md#textaddfontfamilyname-family-options) lists the functions of the library.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

scene.push({
    enter = function(self)
        text.addFontFamily('story', story, {owner = self})
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText('[font=story]Once upon a time[/font] the [font=monospace]console[/font] woke up', 40, 40, {size = 28})
    end,
})
```

## Fonts of the system

A person types what an app never planned for, such as a name in Chinese in a game that ships only a Latin font. So a family draws what none of its fonts holds with the fonts of the system. Layout asks the system for the font of each character that no font of the family holds, by the first code point of the character, once for each code point. The engine looks the font up on the I/O pool, through the API of each platform, and reads the face it names there once, so a run of Chinese reads its font once. Until the face arrives, the character keeps an empty place as wide as the missing glyph box, and the text lays itself out again when it arrives, plain text at its next draw and rich text at its next update. The splash screen of an app stays until the characters of its first frame have their fonts. A character that no font of the system draws shows the box from then on and is never asked for again. A face that the system could not hand over, such as while memory is short, leaves the box too and is tried again after a second, and each further failure doubles the pause up to five minutes. The function `text.systemFonts()` lists the faces that arrived.

Every family that the engine and the app make uses the fonts of the system: the default family, the families of the `fontFiles` of the themes of the UI, the families of `text.newFontFamily`, the family that the path of a font becomes in a text component of a node, and the family that a font becomes when a call takes it as a `family`, such as rich text. A family made with `systemFonts = false` draws the box instead, which keeps the look of the text the same on every device. Text without a font draws with the family `default`, so it asks the system too.

A `Font` that a call takes as its `font` draws only what it holds, with no letter from the system, in 2D and in 3D alike: in `graphics2d.drawText(font, ...)`, `text.layout(font, ...)`, `graphics2d.setFont`, `graphics3d.setFont`, `world:addText` and `primitives.text`. Pass a family in its place for the fallbacks and the fonts of the system.

The families `engine` and `engineMonospace` ask the system for a letter that their fonts lack, such as those of an error message in Japanese, and nothing else of the app reaches them: no family added by name, no shaper and no language segmenter, in the faces of the system too. One face of the system draws the text of the app through the shapers of its plugins and the text of the error screen without them, since a family turns the shapers of plugins off with `Faces::pluginShapers`, as the families of the engine do.

| Platform | How the engine finds the font | What it reads |
| --- | --- | --- |
| macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS | The font cascade of CoreText, from the font of the interface of the system, in the languages the person prefers. The first face of the cascade that holds the character and whose outlines the engine reads answers, since the Chinese faces of recent versions of macOS keep their outlines in a table the engine does not read. | The tables of the face, which CoreText copies, since the files of system fonts may lie where an app cannot read them. |
| Windows | The font fallback of DirectWrite, from Segoe UI, in the locale of the person. | The file of the face in the fonts folder of Windows. |
| Android 10 and later | The font matcher of the NDK, from the font of the system, in the locales of the device. | The file of the face in the fonts folder of the system. Android 8.1 and 9 have no font matcher, so apps there find no font of the system. |
| Linux | fontconfig, which the engine loads at run time, with the languages of the environment and a configuration of its own, which it frees when the player ends. A system without fontconfig finds no font of the system, and the apps run as before. | The file of the face that fontconfig names. |
| Web | None. A page reads no file of the fonts of the system, and the API of the browser that lists local fonts asks the person for a permission first, so a page that needs a script ships a font for it. | Nothing. |
| Headless | None, unless a test gives the host a font. | Nothing. |

An emoji that a person types draws with the emoji font of the system where the engine finds one: the one of Windows, of Android 10 and later and of a Linux system with fontconfig. The emoji font of Apple platforms keeps its pictures in a format of the system and is never an answer, so an app there ships its emoji font. The engine reads every face of the system through HarfBuzz, like the fonts of the app, and refuses one whose tables it does not draw or that lacks the character it was named for, and it never reads a refused face again, and an app that shows emoji ships a font with [color glyphs](#color-emoji). The faces of the systems are large, often several megabytes for a CJK font, and a face stays in memory while the app runs. Ship the fonts of the scripts that an app shows on purpose, and let the fonts of the system cover what people type.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local family = text.newFontFamily({regular = text.defaultFont()})
local fixed = text.newFontFamily({regular = text.defaultFont(), systemFonts = false})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(family, 'Ana 安娜', 100, 100, {size = 48})
        graphics2d.drawText(fixed, 'Ana 安娜', 100, 180, {size = 48})
    end,
})
```

## Color emoji

A color font holds glyphs that paint themselves in colors: emoji, and the letters of display fonts drawn in several layers. Haylen draws the color glyphs of the `COLR` table of a TrueType or OpenType font, in both versions of the table:

- Version 0 stacks layers of outlines, each filled with a color of the `CPAL` palette of the font.
- Version 1 paints a graph of layers with solid colors, linear, radial and sweep gradients, transforms and blend modes, which is how current emoji fonts draw their shading.

A font may also hold its emoji as PNG pictures, in the `CBDT` table, as the emoji font of Android and of many Linux systems does, or in the `sbix` table. Haylen draws the largest picture that the font holds of the glyph, scaled to the size of the text. Such pictures blur when they draw larger than they are, so an app that ships an emoji font takes a `COLR` one.

Emoji come from a fallback font. Add a `COLR` emoji font, such as the `COLR` build of Noto Color Emoji, to the fallbacks of a family. Then every place that draws text with that family shows its emoji: `graphics2d.drawText`, rich text, and the labels, buttons and fields of the UI. The engine embeds no emoji font, since a full one takes megabytes, so an app adds the one it wants, and a subset of the emoji it shows keeps the package small.

A color glyph draws as a picture instead of a distance field:

- The class `text::TrueTypeFont` gives a color glyph a vector image, a `graphics::VectorImage`, and no room in its atlas. The image is the box of what the glyph paints, at the native size of the font.
- The rasterizer of HarfBuzz paints the image into RGBA pixels with the first palette of the font. It runs on any thread.
- Text draws each color glyph from the vector atlas of the renderer, the way [`graphics2d.drawVector`](../2d/graphics.md#vector-images) draws an SVG image. It takes the raster of the step that covers the pixels the glyph takes on the screen, so emoji stay sharp at every size, zoom and density. The first raster of a glyph is made at once on the frame thread, and other sizes are made on the task pool. A frame that draws what the frame before drew makes no raster and allocates nothing.
- A color glyph keeps its own colors. The color of the text does not tint it, but its alpha applies, so text that fades fades its emoji too.
- The shadow of a color glyph is its silhouette in the shadow color, without blur. Outlines, glows, synthetic bold and synthetic italic come from the distance field, so a color glyph draws without them.
- The parts that a glyph paints in the color of the text, the foreground of a `COLR` table, paint white.

An emoji sequence joins several emoji into one, such as a thumb with a skin tone or a family of three people joined by zero-width joiners. The whole sequence is one character for the caret, the selection and the typewriter. It draws as the one glyph of its ligature when the font has one, and as its emoji side by side when the font lacks it.

Many characters have a text form and an emoji form, and symbol fonts often have the same characters as emoji fonts. Unicode says which form each character shows by default. Wide pictographs, such as faces, hands and ⭐, show as emoji, and so do skin tones and the letters of flags. Narrow ones, such as ☀ and ❤, show as text. The layout takes the first font of the family that draws a character in the form it shows, a color glyph for an emoji and a glyph in the color of the text for text, and the usual order of the family when no font has that form. The variation selector U+FE0F after a character asks for its emoji form, and U+FE0E for its text form.

The method `font:hasColorGlyph(character)` tells whether a font draws a character in color. The `image` of `font:glyph(character)` is the vector image of a color glyph, which `graphics2d.drawVector` draws as a picture of any size.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')
local ui = require('haylen.ui')

local emoji = assets.font('fonts/noto-color-emoji-regular.ttf')
local chat = text.newFontFamily({regular = text.defaultFont(), fallbacks = {emoji}})
text.addFontFamily('chat', chat)
ui.addTheme({name = 'chat', fonts = {body = {font = 'chat'}}})
ui.setTheme('chat')
ui.mount(ui.column{ui.label{text = 'Party time \u{1F389}'}, ui.textField{value = 'Ship it \u{1F680}'}}, {placement = 'screen'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(chat, 'Level up \u{2B50}\u{FE0F}', 40, 400, {size = 48, color = '#C0FFFFFF'})
        graphics2d.drawVector(emoji:glyph('\u{1F525}').image, 40, 480, {width = 128, height = 128, pivotX = 0, pivotY = 0})
    end,
})
```

## Scripts and directions

HarfBuzz shapes every run of text before it is laid out. Runs of one font, one script, one direction and one style shape together, with the whole paragraph around them as context. Shaping applies the OpenType features of the font:

- Latin text takes its ligatures and kerning.
- Arabic, Persian and Urdu letters take the form their neighbors ask for and join, and lam and alef merge.
- Devanagari consonants form conjuncts and place their vowel signs before or above them.
- The marks of Thai, Hebrew and every other script sit on their letters.

The `language` of a style or of rich text is a BCP 47 tag such as `'ar'`, `'fa'`, `'ur'`, `'hi'` or `'sr'`. It picks the forms a language prefers where the font has them, such as the Urdu forms of some digits or the Serbian forms of some Cyrillic letters.

A character is a cluster: the code points that shaping keeps together, such as a letter with its marks, a conjunct with its vowel signs, or a ligature. Characters are what the typewriter reveal counts, what text fields move the caret over, and what hit tests and selections cover. So a reveal or a caret never stops inside a letter.

Every paragraph runs through the Unicode Bidirectional Algorithm of SheenBidi. Its direction is `'auto'` by default, taken from its first strong letter, so an Arabic or Hebrew paragraph reads right to left and an English one left to right. The values `direction = 'leftToRight'` and `'rightToLeft'` force it. After a paragraph is broken into lines, every line is ordered for display on its own. Runs that read right to left go from the right, numbers and Latin words inside them keep their own order, and brackets mirror so that `(USD)` reads correctly inside Arabic text. A paragraph that starts with a Latin word or a number but reads right to left needs a forced direction, or a right-to-left mark, U+200F, at its start.

Alignment names the sides of a paragraph by its direction:

- The alignment `'start'`, the default, lines text up where its lines begin: the left of left-to-right text and the right of right-to-left text. The alignment `'end'` is the other side.
- The alignments `'left'`, `'center'` and `'right'` name fixed sides.
- The alignment `'fill'` stretches every wrapped line to both edges and leaves the last line at its start.

In rich text, `[p dir=rightToLeft]` sets the direction of a block and `[p align=end]` its alignment. The indent and the drop cap stand on the side where the paragraph starts, and a list marker stands right before the start of its text, wherever the text aligns. A table reads in the direction of its first paragraph, so its first column stands at the right of a right-to-left table, unless the option `tableDirection` names another one, as the `richText` of the UI does with the direction of its node. Backgrounds, underlines, strikes and link areas cover the shaped text after it is ordered. They split where the direction changes and grow with the reveal from the side where their text starts.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local family = text.newFontFamily({
    regular = text.defaultFont(),
    fallbacks = {assets.font('fonts/noto-sans-arabic-regular.ttf'), assets.font('fonts/noto-sans-hebrew-regular.ttf'), assets.font('fonts/noto-sans-devanagari-regular.ttf'), assets.font('fonts/noto-sans-thai-regular.ttf')},
})
local story = text.newRichText('[p dir=rightToLeft align=start][b]الرحلة[/b] بدأت في [u]الصباح[/u] الباكر.[/p]', {family = family, size = 30, maxWidth = 500, language = 'ar', revealSpeed = 20})

scene.push({
    update = function(self, dt)
        story:update(dt)
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(family, 'السعر 42 دولارًا (USD)', 1000, 100, {size = 32, anchor = {1, 0}})
        graphics2d.drawText(family, 'Hebrew: שלום עולם', 100, 160, {size = 32})
        graphics2d.drawText(family, 'Order 7 السعر', 1000, 220, {size = 32, direction = 'rightToLeft', anchor = {1, 0}})
        graphics2d.drawRichText(story, 500, 300)
    end,
})
```

A bitmap font has no shaping tables, so it maps every code point to its own glyph and applies the kerning pairs of its file. It lays out and orders right-to-left text, with mirrored brackets, but it draws neither joined Arabic letters nor Indic conjuncts, which need a TrueType or OpenType font.

## Shapers of plugins

HarfBuzz shapes the text of every TrueType and OpenType font. A plugin puts a shaper of its own in front of it, such as one that uses the text system of the platform or one for a script with rules of its own. The shapers are the `text::Shapers` of the typesetter that all fonts of the font library share. Each run of text, a stretch in one font, script, language and direction, asks the shapers from the one added last. A shaper writes the glyphs of the run from left to right, each with the character it draws, its advance and its offset in font units, or returns `false` to leave the run to the shaper added before it, and in the end to HarfBuzz.

A shaper gets the bytes of the font file and an id of the font, so it opens the font once and keeps it under that id until `releaseFont` tells that the font ended or read another file. Text that is laid out already lays out again when a shaper comes or leaves. A glyph that belongs to no letter of its run raises an error that names the character, and a bitmap font asks no shaper.

<!-- example
struct NastaliqShaper : haylen::text::Shaper {
    bool shape(const Source& font, const haylen::text::Font::Run& run, std::vector<Glyph>& glyphs) override;
};
struct NastaliqPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Shapers.hpp"

void NastaliqPlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::text::FontLibrary>().getTypesetter()->getShapers().add(std::make_shared<NastaliqShaper>(), getLifetime());
}
```

A plugin of any language adds its shapers to the registry `haylen.text.Shapers` of the [plugin contract](../tools/contract.md). A shaper runs for every run of text that is laid out, so scripts have none.

## Ligatures

A ligature joins letters, such as f and i, or f, f and i, into one glyph where the font draws one. A book sets prose this way, so text takes ligatures by default. Code and identifiers must read as their letters, and a ligature turns the name `ffi` into one glyph that no keyboard can type. So text turns ligatures off where it shows code and names:

- The text style option `ligatures = false` and the rich text option of the same name keep a glyph for every letter.
- The text of `[code]` never takes ligatures.
- The `monospace` role of the [UI themes](../lua-api/ui.md#theme-fonts) turns them off, and any other role can turn them off for the names of functions, files and keys.

A run without ligatures turns off the standard and contextual ligatures of the font and its contextual alternates, which programming fonts draw their ligatures with. It keeps the required ligatures of scripts such as Arabic, whose text needs them.

## Line breaking

Lines break where the Unicode Line Breaking Algorithm of libunibreak allows: after spaces and hyphens, and between Chinese and Japanese characters. They never break before a closing punctuation mark or inside a number.

These characters end a paragraph: a line feed, a carriage return, CRLF, which counts as one, next line (U+0085), the paragraph separator U+2029 and the information separators U+001C to U+001E. A line separator (U+2028), a vertical tab or a form feed breaks the line inside its paragraph. Tabs and the other control characters draw nothing and take no room.

The language tailors the rules: the quotation marks of English, German, Spanish, French and Russian text, and the ambiguous punctuation of Chinese text. Thai writes no spaces between words, so a line of Thai breaks between the phrases that the Thai model of BudouX finds. That model is small and weighs the letters around every place of the text. Lao, Khmer and Burmese also write without spaces, and their lines break only at spaces and punctuation, because the engine has no model for them, which a [language segmenter](#language-segmenters) adds.

A slash joins the parts of a path or an address, and a hyphen-minus between two letters or digits joins the parts of one name, such as an identifier, a file name or a date. So a path such as `levels/forest/map.json` moves to the next line whole while it fits on one line, and a line breaks at its joints only when the whole name is wider than the line. Then it breaks after the last slash or hyphen that fits. A hyphen after a space may still end a line. A word without such a joint that is wider than a whole line breaks between its characters, never inside a cluster.

A soft hyphen (U+00AD) marks a place where a word may split. It draws nothing while its word stays whole. When the word does not fit in the rest of its line, the line takes the parts that fit and ends with a hyphen in the look of the word. A [language segmenter](#language-segmenters) that writes places of the kind `hyphenated` splits words the same way without a character in the text, such as by the syllables of a language. That hyphen belongs to the layout alone: the text keeps its characters, so the copied text, the caret and the count of characters never hold it. Code never takes a hyphen.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- The path stays whole, so the line breaks at the space before it.
        graphics2d.drawText(nil, 'Saved the game to saves/slot-03/2026-10-21.sav', 100, 100, {size = 32, maxWidth = 420})
    end,
})
```

### Code

Code breaks its lines only between its tokens. A string, from a quote to the same quote, stays on one line while it fits on one, whatever spaces and slashes it holds, and the indentation of a line of code never ends the line. A quote that follows a letter or a digit opens no string, so the apostrophe of a word in a comment, as in `player's`, leaves the comment free to wrap. A string wider than a whole line breaks at its spaces and slashes. Code also keeps a glyph for every letter, like text without [ligatures](#ligatures). Text lays out as code in these places:

- The text style option `code = true` and the rich text option of the same name.
- The text of `[code]`.
- The `monospace` role of the [UI themes](../lua-api/ui.md#theme-fonts), so labels and rich text in that role show code.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- The string stays whole on the second line.
        graphics2d.drawText(nil, "local map = assets.load('levels/forest/map.json')", 100, 100, {size = 28, maxWidth = 520, code = true})
    end,
})
```

### Language segmenters

The rules of Unicode leave some languages to a dictionary, such as where the words of Khmer, Lao or Burmese end. A language segmenter adds what they miss. It changes how the engine splits every text, in three functions, of which it brings the ones that it has rules for:

- The scripts of the runs of a text, which pick the rules of its shaping.
- The places where a character that a person sees starts, which a caret and a cut never split.
- The places where a line may break, in the language that the text was given, among them those inside a word that show a hyphen.

Each function gets what the engine and the segmenters added before found, and changes it. The model for Thai of the engine is the first segmenter. Text that is laid out already lays out again when a segmenter comes or leaves. A script adds one with [`text.addLanguageSegmenter`](../lua-api/text.md#textaddlanguagesegmentersegmenter-options), whose offsets count bytes of the UTF-8 text.

```lua
local text = require('haylen.text')

local words = require('khmer-words')

text.addLanguageSegmenter({
    segmentLines = function(self, value, language, found, write)
        if language ~= 'km' then
            return false
        end
        for _, offset in ipairs(words.ends(value)) do
            write({offset = offset, kind = 'allowed'})
        end
        return true
    end,
}, {owner = self})
```

In C++ a segmenter is a `text::LanguageSegmenter` that `text::LanguageSegmenters::add` of the typesetter of the font library takes, and a plugin of any language adds one to the registry `haylen.text.LanguageSegmenters` of the [plugin contract](../tools/contract.md).

### Balanced lines

A line that holds one word alone at the end of a paragraph looks like a mistake, so text keeps it from happening. The text style option `balance` and the rich text option of the same name choose how the wrapped lines of a paragraph share its words:

- `lastLine`, the default, fills every line as far as it goes. When the last line of a paragraph, or the last line before a line break, would hold one word alone, it takes the last word of the line before it. That happens only when the line before keeps a word of its own and both words fit on the last line. The count of lines never changes, so the height of the text stays the same.
- `allLines` gives every line about the same width. The layout takes the narrowest width that keeps the count of lines, which suits titles, captions and short centered messages.
- `none` fills every line as far as it goes. Text that grows while the player types needs it, so the lines before the caret keep their words, and the text fields of the UI use it.

Labels, rich text, the code card and the empty states of the UI keep the default, so their captions, descriptions and hints never end with a lone word. A word is a run of text between two places where a line may break. So in Chinese and Japanese, where a line may break between any two characters, the last line never holds one character alone.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- The two lines of the title have about the same width.
        graphics2d.drawText(nil, 'The lighthouse keeper and the storm', 960, 200, {size = 56, maxWidth = 900, align = 'center', anchor = {0.5, 0}, balance = 'allLines'})
    end,
})
```

## Layout

Plain text lays out in these steps:

1. Layout decodes the UTF-8 text and splits it into runs of one font, one script and one direction, and shapes every run.
2. It ends paragraphs at every paragraph separator, such as `\n`, `\r\n` or U+2029, and lines at mandatory breaks.
3. When `maxWidth` is set, it wraps lines by the Unicode line breaking rules.
4. It orders every line for display by the bidirectional algorithm.
5. It aligns lines to their start, end, left, center or right, or fills them.
6. It places the block by its `anchor`, with an optional rotation and scale.

Plain text is a document of one paragraph per line. The carriage return of CRLF stays at the end of its line and draws nothing, so the characters of the layout keep counting the code points of the text.

Every font and every family keeps its 512 most recent plain text layouts, and up to 4096 once a screen draws more texts than that in every frame, or fewer while they have room for more than 131072 glyphs together, so a long text that changes in every frame, such as a log, takes a bounded share of the memory. They are found by the text and by the style fields that change the layout: size, wrap width and whether it wraps, height and smallest scale of a fit, balance, line spacing, line height, alignment, direction, language, bold, italic, underline, strike, ligatures and code. The size, the wrap width, the height, the smallest scale and the line spacing must be finite numbers. So text that `graphics2d.drawText` draws every frame, and the labels of the UI, shape once and then only place their glyphs. Color, outline, shadow, anchor and rotation apply when the text draws and never lay it out again.

Laying out a short text that the cache does not hold allocates nothing once the cache is full, so a list that scrolls through thousands of new labels makes no garbage. Every layout of the cache starts with room for a text of 32 bytes, such as a label or a cell, and a longer text grows the layout it fills. The font or the family keeps the lists that layout works in, such as the code points, scripts, line breaks, bidirectional runs and shaped glyphs of a paragraph. Once the cache holds its 512 layouts, a new layout takes the place of the one used longest ago, with its key, and fills the lists of that layout when nothing outside the cache still holds it and they have room for no more than 1024 glyphs. New text is still new work in two places, since the cache allocates the entry of each new layout until it holds its 512 layouts, and the libraries that find the bidirectional runs and shape the glyphs allocate memory of their own for each new paragraph, while a frame that draws what the frame before drew allocates nothing.

Rich text lays each paragraph out into lines. Lines wrap where the [line breaking](#line-breaking) rules allow and around images, and inside a word only when the word alone is wider than a line. Every line stands on one baseline and is as tall as its tallest text and images, as [line heights](#line-heights) explains. Lines follow each other by their height times the line spacing, so a line with a larger size or an image makes room for it. Images are centered by default on the middle of the text of their style. The value `baseline` puts their bottom on the baseline, and `top` and `bottom` align them with the line.

The layout of rich text is cached by its width and scale, and a few widths stay cached. So a UI container that measures text at one width and draws it at another lays it out once for each, and `richText:size(maxWidth)` measures at another width the same way. Changing the markup or the options lays it out again, and effects and the reveal never do. An image that is still loading takes no room, and the layout is built again once it arrives.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local hint = text.newRichText('Hold [b]Space[/b] to run.', {size = 28})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        local width, height = hint:size(300)
        graphics2d.drawRect({100, 100, width, height}, '#C0000000')
        graphics2d.drawRichText(hint, 100, 100)
    end,
})
```

## Line heights

The height of a line is its ascent, the room above its baseline, plus its descent, the room below it. The option `lineHeight` of the text style and of rich text picks one of two ways to size the lines, and `lineSpacing` multiplies the height either way.

- `natural`, the default, gives each line its own height. A line takes the largest ascent and descent of the fonts it uses, each at its size, so a line with a larger size, a fallback font or an image makes room for it. A line also grows where the ink of a glyph reaches past those metrics: stacked marks of Burmese, Khmer, Thai, Tibetan and the scripts of India, the capitals of Vietnamese with two accents, fallback fonts of the system and emoji. So nothing collides with the next line or is cut off.
- `uniform` gives every line of the text the largest ascent and the largest descent of all its lines, the lines of tables included. The baselines then follow one steady step, which tables, code, columns and lists of numbers need.

The ink of a glyph is the box that its outline covers, or that the layers of a color glyph paint. HarfBuzz reads it once, the first time the font draws the glyph, and the font keeps it with the glyph, so no frame measures it again. A line grows only by what its ink passes the metrics of its font. Latin text in a font whose metrics hold its letters, accents and descenders lays out exactly by those metrics. A bitmap font keeps the line height its description gives, because its images are cells that the font made for its lines.

The caret, the selection and the hit testing of the text fields and text areas of the UI follow the box of each line, so a taller line takes a taller caret and selection.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local family = text.newFontFamily({
    regular = assets.font('fonts/fira-sans-regular.otf'),
    fallbacks = {assets.font('fonts/noto-sans-khmer-regular.ttf'), assets.font('fonts/noto-sans-thai-regular.ttf')},
})
local rows = 'Total 42\nខ្ញុំស្រឡាញ់\nที่นี่ 7'

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(family, rows, 40, 40, {size = 28})
        graphics2d.drawText(family, rows, 400, 40, {size = 28, lineHeight = 'uniform'})
    end,
})
```

## Fitting text in a box

A text style whose `minScale` is below 1 fits the text in its box, as [`graphics2d.drawText`](../lua-api/graphics2d.md#graphics2ddrawtextfont-text-x-y-style) describes. The layout takes the largest size, down to that share of `size`, where wrapped lines fit `maxHeight`, or where text that does not wrap, with `wrap = false`, fits `maxWidth` and `maxHeight`. The search halves the range of sizes a few times when the layout is first made. The fitted layout stays in the layout cache of its font, so text drawn every frame fits once. The same options fit the text of nodes, and labels of the UI fit their text into their bounds through their `minScale`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Captain Marigold of the Northern Sea', 960, 560, {size = 48, maxWidth = 360, wrap = false, minScale = 0.5, anchor = {0.5, 0.5}})
    end,
})
```

## Markup

Rich text is text with tags in square brackets:

- Inline tags open with `[name]` or `[name=value attribute=value]` and close with `[/name]`, in reverse order of opening.
- Values and attributes may be quoted to hold spaces, and the values of `[url]` and `[hint]` run to the closing bracket.
- The tags `[lb]` and `[rb]` write `[` and `]`.
- A newline ends a paragraph, whether the markup ends its lines with LF, CRLF or any other [paragraph separator](#line-breaking), and `[br]` breaks a line without ending the paragraph.
- Colors are names such as `red`, `gold` or `transparent`, `#RRGGBB` or `#AARRGGBB`, like the rest of the engine. Sizes are pixels at a scale of 1.

| Tag | Meaning |
| --- | --- |
| `[b]`, `[i]`, `[u]`, `[s]` | Bold, italic, underline and strike. |
| `[code]` | The mono face of the family, which in the default family of the engine is Space Mono, a monospace font. Code never takes ligatures, so every letter keeps its own glyph and column, and it breaks lines only between its tokens, as [code](#code) explains. |
| `[color=c]`, `[bgcolor=c]` | Text color and a background behind the text. |
| `[font=name]` | A font family that the host names: the `fonts` option in 2D and the font library of `text.addFontFamily` everywhere. |
| `[size=24]`, `[size=150%]` | An absolute size, or a size relative to the text around it. |
| `[outline=3 color=c]` | An outline 3 pixels wide, black by default. |
| `[shadow=2,3 color=c blur=2]` | A shadow at an offset, 2,2 and half transparent black by default, softened by the blur. |
| `[glow=6 color=c]` | A glow that fades out 6 pixels past the text, 4 pixels without a value, white by default. |
| `[gradient=c1,c2 offsets=0,1 angle=1.57]` | Fills the glyphs with 1 to 4 colors that blend across each line, spread evenly unless `offsets` gives one offset from 0 to 1 for each color in increasing order, and from the top down unless `angle` names a direction in radians, as [gradient text](#gradient-text) explains. |
| `[alpha=0.5]` | Multiplies the opacity of the text, images and icons inside. |
| `[url=payload]`, `[url]text[/url]` | A link, underlined unless the host turns that off, whose payload hit tests and the UI report. Without a payload the text is the payload, its `[dropcap]` included. |
| `[hint=text]` | A hint that the UI shows as a tooltip and `richText:hintAt` reports. |
| `[img=path width=24 height=24 region=x,y,w,h color=c valign=center]` | An inline image of the package content, which keeps the shape of its region when only one side is given. The image is a `texture` asset that lives while the layout of the text holds it, so rich text that draws every frame, such as `graphics2d.drawRichText`, loads each image once and keeps it while frames draw it. |
| `[icon=name width= height= color= valign=]` | An icon that `text.addIcon` added, as tall as its text unless sized. |
| `[pause=0.5]` | Holds the typewriter reveal for half a second before the next character. |
| `[speed=2]` | Reveals the text inside twice as fast. |
| `[p align=center dir=rightToLeft indent=1 hang=2]` | A paragraph block with an alignment (`start`, `end`, `left`, `center`, `right` or `fill`) and a direction (`auto`, `leftToRight` or `rightToLeft`). The indent counts levels of one and a half times the base size and stands on the side where the paragraph starts. The hanging indent, in the same levels, moves every line after the first further in, as wrapped code reads. |
| `[center]`, `[left]`, `[right]`, `[fill]` | Paragraph blocks with an alignment. Fill stretches the spaces of every wrapped line to both edges. |
| `[ul bullet=*]`, `[ol type=1 start=1]` | Lists, where every paragraph inside is an item with a bullet or a number, counted as `1`, `a`, `A`, `i` or `I` from `start`, 1 by default, where a Roman number past 3999 shows its digits, so a list that a paragraph interrupts goes on with its next number. A block without text, such as `[p][/p]`, holds one empty paragraph, so a list without text holds one empty item with its marker. Lists nest and indent one level each. |
| `[hr width=50% height=2 color=c]` | A horizontal rule, centered unless its block aligns it. |
| `[table=3]` with `[cell bg=c border=c padding=4]` | A table of 1 to 64 columns whose cells read row by row. Columns take the width their content wants. When the table is too wide, they shrink in proportion to the room of their widest word. A border thinner than a pixel of the screen draws a pixel thick, as every line of rich text does. |
| `[dropcap size=64 font=name color=c margin=4]W[/dropcap]` | A large first letter, three times the base size unless sized. Its capital lines up with the top of the capitals of the first line: the height of a capital H, or the ascent of a font without one. The lines whose capitals start above its foot flow around it, so a drop cap sized to span whole lines also stands on the baseline of the last of them. It must start its paragraph. |

Markup may come from other people, such as the messages of a chat, so every number in it has a bound: lengths, sizes and times reach 1000000 at most, and the factors of tags inside each other multiply to at most 1000. The functions that read, lay out and draw the text raise the error of a message that breaks one, so an app builds the text of others and its first frame under `pcall` and shows a message that fails as plain text. A [`richText`](../lua-api/ui.md#uirichtextproperties) of the UI does this by itself. A message that should hold no tags at all goes through `text.escapeRichText`, which writes its brackets as `[lb]` and `[rb]`.

```lua
local text = require('haylen.text')

local Chat = {}

function Chat.build(markup)
    local message = text.newRichText(markup, {size = 24, maxWidth = 480})
    message:frame()
    return message
end

function Chat.read(message)
    local read, built = pcall(Chat.build, message)
    if read then
        return built
    end

    return Chat.build(text.escapeRichText(message))
end
```

Block tags end the paragraph before them. A newline right after an opening block tag, or right before a closing one, belongs to the markup, so blocks read naturally on lines of their own. Empty lines inside a list take no number.

```lua
local text = require('haylen.text')

local markup = [[
[center][size=150%][b]The Old Lighthouse[/b][/size][/center]
[dropcap]T[/dropcap]he keeper left a note: [i]"Mind the [color=#FF6A6A]crabs[/color]."[/i]
[ul]
Collect [color=gold]12 wood[/color] [img=icons/wood.png height=24]
Press [icon=confirm] to light the [glow=6 color=#FF8000]beacon[/glow]
[/ul]
[table=2][cell]Wood[/cell][cell]12[/cell][cell]Stone[/cell][cell]4[/cell][/table]
[url=map]Open the map[/url]
]]
local page = text.newRichText(markup, {size = 28, maxWidth = 600})
```

Any other tag name runs a text effect of that name. Malformed markup raises an error that starts with its line and column, counted from 1, such as `Rich text markup at line 2, column 6: The tag "[/b]" closes "[i]", which is still open.`. The problem after the place is one of these:

| Problem | Cause |
| --- | --- |
| `The markup "[<text>]" is not a closing tag.` | A tag starts with `[/` but holds more than a name. |
| `The markup "[<text>]" has no tag name.` | The brackets hold no name. |
| `The markup "[<name>]" is neither a tag nor a registered text effect.` | The name is no tag and no effect. |
| `A tag has no closing bracket.` | A `[` never closes. |
| `The tag "[<name>]" has a quote that never ends.` | A quoted value never closes. |
| `The attribute "<key>" of "[<name>]" needs a value.` | An attribute has no `=value`. |
| `The tag "[<name>]" has no attribute named "<key>".` | The tag takes no such attribute. |
| `The tag "[<name>]" needs a value, as in "[<name>=...]".` | The tag needs a value. |
| `The tag "[<name>]" takes no value.` | The tag takes no value. |
| `The tag "[<name>]" is never closed.` | A tag stays open at the end. |
| `The tag "[/<name>]" closes nothing.` | A closing tag has no opening tag. |
| `The tag "[/<name>]" closes "[<other>]", which is still open.` | Tags close out of order. |
| `The value "<text>" is not a number for the <what> of "[<name>]".` | A number is expected. |
| `The value "<text>" is not a color. Use a name such as "red" or "#RRGGBB" or "#AARRGGBB".` | A color is expected. |
| `The value "<text>" is not a pair of numbers like "2,3" for "[<name>]".` | The offset of a shadow or the region of an image is wrong. |
| `The value "<text>" for the <what> of "[<name>]" reaches past 1000000.` | A length, a size, a time or a coordinate is past 1000000 on either side of 0. |
| `The size of "[<name>]" must be at least 0.001.` | A size is smaller, 0 or negative. |
| `The <what> of "[<name>]" cannot be negative.` | The width of an outline or a glow, the blur of a shadow or the padding of a cell is negative. |
| `The factor of "[<name>]" with those of the tags around it must be from 0.001 to 1000.` | The `%` of a `[size]` or the `[speed]`, multiplied by those of the tags around it, is out of range. |
| `The "valign" of "[<name>]" must be "top", "center", "baseline" or "bottom".` | An image or icon has another alignment. |
| `The alpha of "[alpha]" must be from 0 to 1.` | The alpha is out of range. |
| `The speed of "[speed]" must be positive.` | The speed is 0 or less. |
| `A "[pause]" cannot last a negative time.` | The pause is negative. |
| `The "align" of "[p]" must be "start", "end", "left", "center", "right" or "fill".` | A paragraph has another alignment. |
| `The "dir" of "[p]" must be "auto", "leftToRight" or "rightToLeft".` | A paragraph has another direction. |
| `The type of "[ol]" must be "1", "a", "A", "i" or "I".` | A numbered list has another type. |
| `The start of "[ol]" must be a whole number from 1 to 1000000.` | A numbered list starts from another number. |
| `The width of "[hr]" is a percentage such as "50%".` | A rule has another width. |
| `The region of "[img]" needs "x,y,width,height".` | An image region is wrong. |
| `The region of "[img]" needs a width and a height of at least 0.001.` | An image region has no size. |
| `A "[table]" needs a whole number of columns from 1 to 64.` | The column count is out of range. |
| `Tables cannot be nested.` | A table holds a table. |
| `A "[cell]" goes directly inside a "[table]".` | A cell is outside a table. |
| `Only "[cell]" tags go directly inside a "[table]", not "[<name>]".` | A table holds another tag. |
| `Text inside a "[table]" must be inside a "[cell]".` | A table holds loose text. |
| `A "[dropcap]" must start its paragraph.` | Text comes before the drop cap. |
| `A "[dropcap]" needs some text.` | The drop cap is empty. |
| `A "[dropcap]" holds plain text, not "[<name>]".` | The drop cap holds a tag. |
| `A "[dropcap]" cannot hold a line break.` | The drop cap holds a line break. |
| `A "[gradient]" holds at most 4 colors.` | A gradient lists more colors. |
| `The "offsets" of "[gradient]" give one offset for each color.` | A gradient lists another count of offsets. |
| `The "offsets" of "[gradient]" go from 0 to 1 in increasing order.` | An offset of a gradient is out of range or out of order. |
| `The "bullet" of "[ul]" is one line of at most 64 characters.` | The bullet of a list holds a line break or is longer. |
| `Rich text nests at most 256 tags inside each other.` | Tags open inside each other deeper than that. |

Markup that parses can still name what the host does not have, which raises an error when the text lays out: `The rich text uses the font "<name>", which no family of its "fonts" option or of the font library has. Add the family with "text.addFontFamily" or to the "fonts" option.` for a `[font]` that neither names, `The rich text uses the icon "<name>", which is not there. Add the icon with "text.addIcon".` for an `[icon]` that no one added or whose owner ended, and `The rich text has no image source for "[img=<path>]".` for an `[img]` where the host gives no images.

### Icons of plugins

The tag `[icon=name]` shows an icon by its name. A script adds one with [`text.addIcon`](../lua-api/text.md#textaddiconname-texture-options), C++ with `text::RichTextRegistry::addIcon`, and a plugin of any language with the service `haylen.text.Icons` of the [plugin contract](../reference/contract.md), which takes the path of an image or a texture of the plugin. The icon added last under a name answers, so a plugin replaces an icon of the app by adding one under its name, and the icon before it answers again once the owner of the new one ends.

<!-- example
void example(const haylen::text::IconsClient& icons, HaylenOwner owner)
-->
```cpp
#include "haylen/text/IconsClient.hpp"

// The first button of a sheet of buttons, 64 pixels wide and high, which is as tall as the text around it.
haylen::text::IconsClient::Icon confirm;
confirm.path = "@button-kit/images/buttons.png";
confirm.source = {0.0F, 0.0F, 64.0F, 64.0F};
const HaylenHandle added = icons.add("confirm", confirm, owner);
```

The image of a path is on the device before the call, since the call never waits for the network.

An icon that the plugin paints takes a texture of `haylen.graphics.Textures` in place of the path, such as a badge with a count. The icon keeps the texture, and what the plugin paints into it later shows in every text that holds the icon.

```cpp
haylen::text::IconsClient::Icon badge;
badge.texture = textures.create(owner, options);
const HaylenHandle added = icons.add("badge", badge, owner);
```

## Effects

Effects move and color the glyphs of their tag every frame: their offset, color and visibility. Rich text keeps the laid out glyphs and applies the effects to a copy. So the time alone decides where a glyph is, and the same time always gives the same picture. Effects nest, and the outer one runs first. These effects are built in:

| Effect | Attributes | Motion |
| --- | --- | --- |
| `[wave]` | `amp` (20), `freq` (5) | Glyphs bob up and down in a wave along the line. |
| `[shake]` | `rate` (20), `level` (5) | Glyphs jump to a new random offset `rate` times a second. |
| `[tornado]` | `radius` (10), `freq` (1) | Glyphs circle around their place. |
| `[fade]` | `start` (0), `length` (10) | Glyphs fade out over `length` characters from the character `start` of the tag. |
| `[rainbow]` | `freq` (1), `sat` (0.8), `val` (0.8), `speed` (1) | Glyphs cycle through the hues. |
| `[pulse]` | `freq` (1), `color` (`#40FFFFFF`), `ease` (-2) | Glyphs pulse toward their color multiplied by `color`. |

An attribute of the wrong kind raises an error when the effect runs, such as `The "amp" of "[wave]" must be a number, not "high".` or `The "color" of "[pulse]" must be a color such as "red" or "#RRGGBB", not "shiny".`. An `amp`, `level` or `radius` past 1000000 raises one too, such as `The "amp" of "[wave]" reaches past 1000000.`.

Apps add their own effects from Lua with `text.addEffect(name, effect, options)`, which ends with its owner like every callback. An effect runs once for each tag and frame over every glyph of the tag, never once for each glyph, so a long text costs one call. A function effect receives a run table and the attributes of the tag. The run holds `count`, `time` and one float buffer for each field of the glyphs, such as `offsetY` and `alpha`, which the effect reads and writes in a loop. The run, its buffers and the attributes table stay the same from frame to frame, so a frame of an effect allocates nothing once the buffers fit the longest tag. A table effect is keys over time that the engine plays without Lua. Each key gives a time, an offset, a color that multiplies the glyph and the easing to the next key, and each glyph starts later than the one before it by the `stagger`, so a bounce or a fade-in along a word costs no Lua at all.

From C++ apps use `text::RichTextRegistry::addEffect`, whose function receives a `text::Effect::Run` with the glyphs of the tag and the time, and the `text::Effect::Parameters` of the tag. The class `text::KeyframeEffect` plays keys the same way as the table effects of Lua. The connection of a registration removes the effect, and its optional `owner`, a `core::Lifetime`, ends it. A plugin of any language adds an effect with the service `haylen.text.Effects` of the plugin contract, as [effects of plugins](#effects-of-plugins) shows. The effect added last under a name answers it, and the one before it answers again once that one leaves, because its connection ends or is blocked or its owner ends. Text that already shows the tag follows from its next frame. While no effect answers the name, that text shows plain glyphs in the tag, and new markup cannot name it. An effect sees the index of each glyph inside its tag, which counts every character from the first one of the tag, spaces and images included. It also sees its character in the whole text, its pen position on the baseline and the time. Effects run while the text builds the picture of the moment, so an effect cannot change or lay out the text it runs on. Setting its markup, options, width or scale, updating it or measuring it from inside the effect raises `A text effect cannot change or lay out the rich text it runs on.`.

```lua
local text = require('haylen.text')

text.addEffect('ghost', function(run, attributes)
    local speed = attributes.speed or 2
    for glyph = 1, run.count do
        local alpha = 0.5 + 0.5 * math.sin(run.time * speed + run.index[glyph])
        run.alpha[glyph] = alpha
        run.offsetY[glyph] = run.offsetY[glyph] - alpha * 4
    end
end)

text.addEffect('hop', {
    stagger = 0.06,
    keys = {{time = 0, ease = 'sineOut'}, {time = 0.25, offsetY = -12, ease = 'sineIn'}, {time = 0.5}, {time = 1.5}},
})

local whisper = text.newRichText('Did you hear [ghost speed=3]that[/ghost]? [hop]Run![/hop]', {size = 32})
```

### Effects of plugins

A plugin of any language adds an effect with the service `haylen.text.Effects` of the [plugin contract](../reference/contract.md). The service takes the name of the tag, an object of the interface `haylen.text.Effect` and an owner. The engine calls `apply` once for each tag and frame with every glyph of the tag. The effect changes the `offset`, `color` and `visible` of each glyph in place, in storage that the engine reuses, so a frame allocates nothing. It reads the attributes of the tag through `haylen.text.EffectParameters`.

```cpp
#include <cmath>

#include "haylen/text/EffectProvider.hpp"

// Bobs each glyph of `[float height=6]` by the height of the tag, each one a little after the glyph before it.
class Float final : public haylen::text::EffectProvider {
  public:
    void apply(const haylen::text::EffectClient::Run& run, haylen::text::EffectParametersClient parameters) override {
        const float height = parameters.getNumber("height", 4.0F);
        for (HaylenTextEffectGlyph& glyph : run.glyphs) {
            glyph.offset.y -= std::sin(run.time * 3.0F + static_cast<float>(glyph.index) * 0.4F) * height;
        }
    }
};
```

The plugin keeps the object while it is added, such as in a member `Float floating`, and adds it as it starts with `effects.add("float", floating.getClient(), owner)`, where `effects` is the `haylen::text::EffectsClient` of the service. An attribute of the wrong kind fails the call with the same sentence as an effect of the engine. An effect that fails shows its sentence on the error screen, like an error of a Lua effect.

## Typewriter reveal

The typewriter reveal shows text one character at a time. Characters count in reading order: one per cluster, spaces included, and one per image or icon. A list marker shows with the first character of its item. Right-to-left text appears from the right, and a mixed line reveals every run in the order it is read, whatever its place on screen.

A reveal speed in characters per second, `revealSpeed` in the options of rich text or of `ui.richText`, shows the characters one by one as time passes. The tag `[pause=seconds]` holds the reveal before the next character, and `[speed=factor]` changes its pace inside the tag. Hidden characters keep their place, so the text never reflows while it appears, and backgrounds, underlines and strikes grow with the revealed text.

A link or a hint answers the pointer, clicks and the focus from the moment its first character shows. In a GUI, a request to focus a text waits for its first link to show, and showing the whole text makes every link answer in that same frame. Screen readers read the whole text from the start, and its links join as they show.

The properties `text.visibleCharacters` and `text.visibleRatio` read and set how much shows. Setting them moves the reveal there, and it goes on from there. A dialogue box skips to the end by setting `visibleCharacters` to -1 when the player presses a button while `text.revealing` is `true`.

Only another markup starts the reveal over. A change of the font, a color or any other option keeps the count that shows, and a text that shows whole stays whole. In a GUI, a text of the localization catalog that comes in another language keeps the share that shows.

A text that takes line after line starts each one with `visibleCharacters = 0`, right after its `markup`. Setting the markup that a text has already changes nothing, so without the `0` a character who says "No." twice shows the second one at once. The component `ui.richText` works the same way, with both properties in one `gui:set`.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local text = require('haylen.text')

local line = text.newRichText('Hello, traveler.[pause=0.6] [speed=0.5]The sea is calm today.[/speed]', {size = 32, maxWidth = 700, revealSpeed = 30})

scene.push({
    update = function(self, dt)
        line:update(dt)
        if input.keyPressed('space') and line.revealing then
            line.visibleCharacters = -1
        end
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText(line, 290, 820)
    end,
})
```

## Drawing in 2D

The function `text.newRichText(markup, options)` makes a `RichText` that an app keeps, updates and draws every frame. The function `graphics2d.drawRichText` draws markup once, which suits text that changes every frame. The options of a `RichText` are also properties, such as `text.color`, `text.bold` or `text.family`. Setting one lays the text out again and leaves its reveal where it stands. Both functions place the top-left corner of the block at the position.

Rich text, `text::RichText`, parses BBCode markup into a document. It lays the document out with a font family into glyphs, filled boxes, images and hit areas, and caches the layout by width and scale. Every frame, its effects and its typewriter reveal work on a copy in storage that the next frame reuses. The method `Renderer2D::drawRichText` hands that frame to the text painter, which turns it into instances in layers: backgrounds, glows, shadows, images, glyphs, and then underlines and strikes. Neighboring instances of one program and texture share a draw item. So a paragraph in one font is one draw call, and each fallback font, bitmap page or image adds its own.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local family = text.newFontFamily({regular = assets.font('fonts/serif.ttf'), bold = assets.font('fonts/serif-bold.ttf')})
local sign = text.newRichText('[center][b]Harbor[/b]\n[size=70%][wave amp=10]Ferries at noon[/wave][/size][/center]', {family = family, size = 40, maxWidth = 400})
local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        sign:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRichText(sign, -200, -300, {layer = 4})
    end,
})
```

A plain text that the app draws every frame can be shaped once. The function `text.layout(font, text, style)` of [`haylen.text`](../lua-api/text.md) returns a `TextLayout`, which `graphics2d.drawText(layout, x, y, style)` draws in the paint of the style of the draw, as the [2D graphics guide](../2d/graphics.md#text) shows.

## Rich text in the UI

A `ui.richText` node draws markup in the family of its theme font role. The function `text.addFontFamily(name, family)` adds a family to the font library under a name. When a theme role names it, the node gets real bold, italic and mono faces and fallbacks. The labels and other components of the role draw with the same faces and fallbacks. The node starts in the style of its role, bold or italic when the role asks for it. It draws at the size of the role, the size of its em square, like the labels of the role.

- Its links are items that take the focus. The pointer, the keyboard and gamepads move to them and activate them, each link is one stop even when it wraps, and the node reports `link` and `linkHover`.
- Its hints show as tooltips, and its images load through the UI like `ui.image`.
- Its paragraphs read in the direction of their first strong letter unless the markup sets `[p dir]`. Start and end follow the [direction of the node](../lua-api/ui.md#right-to-left-interfaces), and its text is shaped for the language of the node.

The UI draws the text of every component through the 2D renderer, from a callback of the draw list. The text draws at its place in its pane and inside the clip around it. Labels and buttons draw with `Renderer2D::drawText`, and `richText` nodes with `Renderer2D::drawRichText`.

```lua
local assets = require('haylen.assets')
local text = require('haylen.text')
local ui = require('haylen.ui')

text.addFontFamily('story', text.newFontFamily({regular = assets.font('fonts/serif.ttf'), bold = assets.font('fonts/serif-bold.ttf')}))
ui.mount(ui.card{padding = 24,
    ui.richText{id = 'quest', text = '[b]New quest:[/b] find the [url=map]lost map[/url].', revealSpeed = 40, onLink = function(event)
        print('open', event.link)
    end},
})
```

## Documents

An editor of long text, such as a code editor or a notes app, needs more than a string. The module [`haylen.text`](../lua-api/text.md#documents) holds the parts that every such editor shares, apart from any GUI.

- A document, `TextDocument`, is a text that never changes. It keeps its text in a tree of chunks that knows the bytes, characters, UTF-16 units and line feeds of every part. So the start of any line and a position in any unit are found at once, even in a text of many megabytes. An edit returns a new document that shares every chunk it did not touch, so an old document stays valid and costs almost nothing.
- A buffer, `TextBuffer`, is the text that an editor changes: a document, its selection and its undo history. Every change goes through it as one edit, with its changes, the selection after it, its kind and its time, and its `change` event tells every listener what changed.
- A highlighter, `RuleHighlighter`, colors the text of a buffer by the rules of its language and follows its edits.
- A range set, `RangeSet`, holds ranges with a number each, such as diagnostics or the matches of a search, and moves them with the edits of the text.
- Line heights, `LineHeights`, keep the height of every line of a view, so a view lays out only the lines it shows.

Offsets count bytes of UTF-8 from 0, and lines count from 1. A selection holds one or more ranges, each from its anchor to its head, where the caret stands, so an editor with several carets works the same way as one with a single caret.

```lua
local text = require('haylen.text')

local buffer = text.newBuffer('local x = 1\nprint(x)\n')
buffer:on('change', function(event)
    print('Changed by', event.source, 'from', event.before.size, 'bytes to', buffer.size)
end)

-- Two carets, one on each line, type at once as one step of undo.
buffer.selection = {ranges = {{anchor = 0, head = 0}, {anchor = 12, head = 12}}}
buffer:apply({changes = {{from = 0, text = '-- '}, {from = 12, text = '-- '}}, kind = 'typing'})
print(buffer.text)
buffer:undo()
```

### Undo and redo

Undo takes back a step, and a step is a group of edits. Typing, deleting and backspacing join the step before them when it is of the same kind and came within the `pause` of the buffer, half a second by default, so undo takes back a word or a phrase rather than one letter. A move of the caret, an edit of another kind and a pause start a new step. Pasting and commands always make steps of their own, and `buffer:beginGroup` and `buffer:endGroup` join every edit between them into one step, as a command that changes many places does. The buffer keeps the last `limit` steps, 200 by default, as long as they fit into its `memory`, 8 MiB by default, so a program that rewrites a long text again and again fills no memory. An app that wants more steps raises `limit`. The step that `buffer:markSaved` marks is the saved one, and `saved` tells whether the text is at it, so an editor shows a dot for unsaved changes that goes away when undo comes back to the saved text.

### Highlight rules

A highlighter reads the rules of a language as data, never as code. The engine has rules for Lua, JSON and the Haylen shader language, and an app gives the rules of any other language as a table in the same format. Each rule names a token, such as `keyword`, `string` or `comment`, and the app picks a color for each name. The highlighter keeps the state at the end of every line, such as a comment that is still open. After an edit, it highlights from the first line that changed until a line ends in the state it ended in before, and every later line keeps its tokens. Its `highlighter:update` takes a budget of time, so a text of any length never holds a frame up.

| Key | Meaning |
| --- | --- |
| `name` | The name of the language. It is required. |
| `keywords` | An object that maps each token to its list of words, such as `{"keyword": ["if", "then"], "constant": ["nil"]}`. |
| `identifiers` | The characters that may start an identifier, `start`, and continue one, `part`, besides letters and digits, `_` by default. Every character outside ASCII counts as a letter. |
| `numbers` | The token of numbers, which start with a digit or a point before a digit and take the letters, digits and points after them, with a sign after an exponent. |
| `calls` | The token of an identifier that a `(` follows, which marks the calls of functions. |
| `operators` | An object with the `token` of operators and their `list`, where the longest operator wins. |
| `punctuation` | An object with the `token` of punctuation and its `characters`. |
| `regions` | The list of regions, such as strings and comments, that the next table describes. A region opens at its `begin`, and the first region of the list whose `begin` matches wins, so a longer delimiter comes before a shorter one. |

| Key of a region | Meaning |
| --- | --- |
| `name` | The name of the region, which `contains` names. |
| `token` | The token of the whole region with its delimiters. |
| `begin` | The text that opens the region. |
| `end` | The text that closes the region. Without it, the region ends with its line, as a comment of one line does. |
| `level` | A character that stands for a run of itself in `begin` and `end`, whose length the end must repeat, such as the `=` of the long brackets of Lua, `[==[` and `]==]`. |
| `escape` | The character that keeps the character after it inside the region, such as `\` in a string. |
| `escapeToken` | The token of an escape and the character after it. |
| `multiline` | Whether the region goes on past the end of its line, `true` by default. A string of one line sets it to `false`, so an unfinished string ends with its line. |
| `root` | Whether the region opens outside other regions, `true` by default. |
| `contains` | The names of the regions that may open inside this one, such as a comment that nests. |
| `followedBy` | An object with a `text` and a `token`, which the region takes when that text follows it on its line, as the keys of JSON take the token `property` before their `:`. |

```lua
local text = require('haylen.text')

local rules = {
    name = 'ini',
    keywords = {constant = {'true', 'false'}},
    numbers = 'number',
    punctuation = {token = 'punctuation', characters = '[]='},
    regions = {
        {name = 'comment', token = 'comment', begin = ';'},
        {name = 'string', token = 'string', begin = '"', ['end'] = '"', escape = '\\', multiline = false},
    },
}

local buffer = text.newBuffer('[window]\nwidth = 1280 ; pixels\n')
local highlighter = text.newHighlighter(rules, buffer)
highlighter:update(0.01)
for _, token in ipairs(highlighter:tokens(2)) do
    print(token.token, buffer.document:text(token.from, token.to))
end
```

### Search

The method `document:find` finds the next match of a text from an offset, or the previous one, and wraps around the end, and `document:findAll` lists every match of a range, which never overlap. Without `matchCase`, letters compare by the case folding of Unicode in every script that has case, and `wholeWord` takes only matches that stand between characters that are no letters, digits or underscores. A search of a plain text reads the chunks of the document once, so its time grows with the text and not with the length of what it looks for.

With `regex`, the search takes a regular expression in the syntax of Perl, whose `\w` and `\b` know the letters of every script. Each match runs within a bound of work, so a pattern that a person types and that never ends raises an error instead of holding the app. The method `document:expand` writes the text that replaces a match, with `$1` for its first group, which is what a replace command puts into the buffer. The [reference](../lua-api/text.md#documentfindquery-options) lists the options.

```lua
local text = require('haylen.text')

local buffer = text.newBuffer('width = 10\nheight = 20\n')
local query, options = '(\\w+) = (\\d+)', {regex = true}
local matches = buffer.document:findAll(query, options)

-- The last match changes first, so the offsets of the others stay right.
for index = #matches, 1, -1 do
    local from, to = matches[index].from, matches[index].to
    buffer:replace(from, to, buffer.document:expand(query, from, to, '$1: $2', options))
end
print(buffer.text)
```

### Comparing two texts

The method `document:compareLines` finds the lines that differ between two documents, such as a file on disk and the text of an editor. It returns the hunks that turn the first document into the second, the fewest lines removed and added, so an editor marks the changed lines beside their numbers. The [`ui.codeEditor`](../lua-api/ui.md#uicodeeditorproperties) shows a comparison this way.

```lua
local text = require('haylen.text')

local saved = text.newDocument('speed = 4\ncolor = red\n')
local edited = text.newDocument('speed = 6\ncolor = red\n')
for _, hunk in ipairs(saved:compareLines(edited)) do
    print('Line ' .. hunk.afterFirst .. ', ' .. hunk.beforeCount .. ' lines removed and ' .. hunk.afterCount .. ' added')
end
```

### Line heights of a view

A view of a long text lays out only the lines it shows. `LineHeights` keep a measured height for every line that a view laid out and an estimate for the others, in chunks under a tree of sums, so `heights:lineAt` finds the first line to show at the scroll offset and `heights:top` places a line, both at once. When an edit joins or splits lines, `heights:splice` replaces the lines it touched with estimated ones.

## Performance

A document shares the chunks that an edit leaves alone, so an edit costs the depth of its tree and never a copy of the text. Line lookups walk the same tree, the highlighter starts again only from the line an edit changed and stops once a line ends in the state it ended in before, and line heights find a line by its top through a tree of sums. The command `haylen engine bench --suite text` measures these on a Lua file of 100 thousand lines:

```sh
haylen engine bench --suite text
```

These are the numbers of a Linux x86-64 cloud machine with 32 cores in Release. Absolute values vary from machine to machine and from run to run:

| Scene | Average ms |
| --- | --- |
| Load a document of 100 thousand lines | 3.149 |
| Type a character in the middle | 0.001 |
| Find 10 thousand lines and the lines of their offsets | 4.631 |
| Highlight 100 thousand lines of Lua | 244.449 |
| Highlight again after typing in the middle | 0.069 |
| Find every whole word in 100 thousand lines | 32.344 |
| Find 10 thousand lines of a view by their tops | 1.886 |
| Insert and remove 100 lines in a view | 0.001 |

The first highlight of a whole file is the one cost that grows with the file, which `highlighter:update` spreads over frames, and every later edit highlights only the lines it changed.

## C++

The text types live in `haylen::text` under `engine/include/haylen/text/`:

- The class `text::Font` is the interface of both kinds of font, with `text::TrueTypeFont` and `text::BitmapFont` behind it. The methods `BitmapFont::parse` and `BitmapFont::describeGrid` read BMFont files and grids.
- The method `Font::shape` shapes one run into `Font::ShapedGlyph` values, and a `Font::Run` whose `pluginShapers` is `false` passes by the shapers that apps and plugins add. The methods `Font::layout` and `FontFamily::layout` lay plain text out into a cached `text::Layout` of glyphs, characters and lines.
- The class `text::FontLibrary`, the service `haylen.text.FontLibrary` of the text plugin, is the one owner of the fonts that an app names. It holds the default font and the monospace font that the engine embeds, the families `default` and `monospace` made of them, the fonts of the system, the `text::FontFormats` of font files, the `text::Typesetter` with the shapers and the language segmenters, the families of the engine alone, whose family of the error screen `getEngineFamily` returns, and the families that the app and its plugins add by name with `addFamily`, which answer while their owner lives, the one added last first, those under `default` and `monospace` included. A plugin of any language adds families of the font assets it names through the service `haylen.text.FontFamilies` of the plugin contract. A `[font]` tag of rich text that the options of the text do not name takes the family of the library, and `getRevision` grows whenever a name answers with another family, so what keeps families by name takes them again.
- The class `text::FontFamily` selects faces and resolves fallbacks. Its `Faces::systemFonts` takes the `text::SystemFonts` of `text::FontLibrary::getSystemFonts`, which the engine fills with the fonts of the system that the families ask for. The text plugin finds and reads them through the service `haylen.platform.SystemFonts` of the plugin contract, which the runtime of each platform provides, so a plugin can provide the fonts of the system of a platform too.
- The class `text::Gradient` holds the 1 to 4 color stops and the angle of the `gradient` of a `text::Style`, of a run of rich text and of a `text::Layout::Look`.
- The types `text::Direction` and `text::Alignment` set the direction and alignment of a `text::Style`. Their names, which Lua, markup and GUIs share, come from `core::EnumNames<text::Alignment>` and `core::EnumNames<text::Direction>` in the headers that declare them.
- The method `text::RichText::parse` reads markup into a `text::RichTextDocument` of paragraphs, runs, objects, links, hints and effects. A `text::RichText` made from markup, `text::RichTextOptions` and the `text::RichTextRegistry` of effects and icons, which plugins of any language add to through the services `haylen.text.Effects` and `haylen.text.Icons`, lays it out into a `text::Layout` and animates it. The method `text::RichText::escape` returns the markup that shows a text as it is.
- The method `graphics2d::Renderer2D::drawText` draws plain text with a font or a family, or a `text::Layout` that `Font::layout` or `FontFamily::layout` made, which draws every frame without shaping it again, and `graphics2d::Renderer2D::drawRichText` draws the frame of this moment.
- The class `text::Document` is the document that never changes, with `text::ChangeSet` for the changes of an edit, which map positions, compose and invert, `text::Selection` for the ranges of carets and selections, and `text::Transaction` for one edit. The class `text::Buffer` applies edits to a document with its selection and its `text::History` of undo, and its signal `changed` tells what each edit did. The class `text::RuleHighlighter` highlights a buffer by the `text::HighlightRules` of its language, `text::RangeSet` keeps ranges that follow edits, `text::LineHeights` keeps the heights of the lines of a view, and `text::Search` finds text in a document.
- The font library and the registry of an engine belong to `text::TextPlugin`, which also adds the `font`, `bitmapFont`, `gridFont` and `fontFamily` asset types. The images of the `[img]` tags of rich text from Lua load as `texture` assets, which live while the layouts of the text hold them. Its `getDrawnText` keeps the rich text of every markup and options that `graphics2d.drawRichText` and `text.measureRichText` use, while frames keep using it.

<!-- example
void example(haylen::core::Engine& engine, std::shared_ptr<haylen::text::Font> arabicFont, std::shared_ptr<haylen::text::Font> devanagariFont, float deltaSeconds)
-->
```cpp
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/KeyframeEffect.hpp"
#include "haylen/text/RichText.hpp"

const std::shared_ptr<haylen::text::RichTextRegistry>& registry = engine.getService<haylen::text::TextPlugin>().getRegistry();
registry->addEffect("blink", [](const haylen::text::Effect::Run& run, const haylen::text::Effect::Parameters& parameters) {
    const bool shown = static_cast<int>(run.time * parameters.getNumber("rate", 2.0F)) % 2 == 0;
    for (haylen::text::Effect::Glyph& glyph : run.glyphs) {
        glyph.visible = shown;
    }
});
const haylen::text::KeyframeEffect hop({.keys = {{.time = 0.0F}, {.time = 0.25F, .offset = {0.0F, -12.0F}}, {.time = 0.5F}, {.time = 1.5F}}, .stagger = 0.06F});
registry->addEffect("hop", [hop](const haylen::text::Effect::Run& run, const haylen::text::Effect::Parameters& parameters) { hop.apply(run, parameters); });
haylen::text::FontLibrary& fonts = engine.getService<haylen::text::FontLibrary>();
haylen::text::RichText banner("[b]Night 3[/b] [blink]begins[/blink]", {.family = fonts.getDefaultFamily(), .size = 48.0F}, registry);
banner.update(deltaSeconds);
engine.getService<haylen::graphics2d::Renderer2D>().drawRichText(banner, {48.0F, 48.0F});

haylen::text::FontFamily world({.regular = fonts.getDefaultFont(), .fallbacks = {arabicFont, devanagariFont}});
const haylen::text::Style arabic{.size = 32.0F, .maxWidth = 600.0F, .direction = haylen::text::Direction::RightToLeft, .language = "ar"};
const std::shared_ptr<const haylen::text::Layout> laid = world.layout("مرحبا 42 (Harbor)", arabic);
engine.getService<haylen::graphics2d::Renderer2D>().drawText(world, "مرحبا 42 (Harbor)", {48.0F, 160.0F}, arabic);
```

## Limits

- Bitmap fonts draw one glyph per code point, so Arabic, Indic and other scripts that join or combine their letters need a TrueType or OpenType font.
- The fonts of the system reach only families, the web has none, Android has them from Android 10 on and Linux through fontconfig, as [fonts of the system](#fonts-of-the-system) explains.
- Lao, Khmer and Burmese lines break only at spaces and punctuation, since the engine has a phrase model for Thai alone, unless a [language segmenter](#language-segmenters) brings the words of the language.
- Every line is shaped as part of its paragraph and never shaped again after it wraps. So a letter at the end of a wrapped line keeps the joining form it had before the break.
- Color glyphs come from the `COLR` table and from the PNG pictures of the tables `CBDT` and `sbix`. The engine builds HarfBuzz without the reader of the `SVG` table, so a font that holds its emoji only as SVG documents draws them from their outlines, which the emoji of such fonts lack. Pictures blur when they scale up and take far more room than the curves of `COLR`, which suit text drawn at any size, so ship the `COLR` build of such a font.
- Vertical text and the ruby annotations of Japanese are not laid out.
- Text has no tab stops, so a tab takes no room, and columns of text belong in a `[table]` or in separate draws.
- A regular expression of a search matches inside one line and never across a line feed.
- A highlighter reads its rules line by line, so a token never spans two lines unless a region with an `end` holds it.
