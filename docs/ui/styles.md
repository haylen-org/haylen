# 🎨 Styles

This guide explains how a node of a GUI gets its look: the parts of each kind, how a background paints its colors and surfaces, the layers that a style resolves through, the blocks of states and conditions, how text values pass to the nodes inside, and what a change of a style costs. The [`haylen.ui` reference](../lua-api/ui.md#styles) lists every key, value and error.

## What a style is

A style is a table of style values, such as `background`, `border`, `radius`, `shadows`, `padding` or `color`. Every node takes one in its common property `style`. The values that a style leaves out come from the layers under it, so a style lists only what it changes.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{
    ui.button{text = 'Plain'},
    ui.button{text = 'Rounder', style = {radius = 20, border = {width = 2, color = 'accent'}}},
})
```

The values fall into three groups:

- Box values paint the box of the node or of a part: the background layers, the border with its sides, the corner radii and the corner shape, the shadows, the elevation and the outline. Padding, margin and sizes take room in the layout. Everything a node holds lies inside its padding: its children, its text, its pictures and the parts of a control, such as the track of a slider. The background of the node, the surface of a control, such as the field of a text field or the pill of a chip, and the press of a control take its whole box, so a button with a padding presses anywhere on it.
- Text values are `color`, `font`, `size`, `bold` and `italic`. They pass to every node inside, as the text of nested elements does.
- Effects are `opacity` and `tint`, which apply to the node and everything it draws.

A color is a color of its own, such as `'#FF2E9E62'` or `'oklch(0.7 0.15 250)'`, or the name of a theme color role, such as `'accent'`. A role takes its color from the theme each frame, so a style follows `ui.setTheme`, higher contrast and reduced transparency without being built again.

## Parts

A kind draws more than one box. A slider has a track, a fill and a knob, and a toggle has a track and a knob. Each kind names its parts, and a style keeps the values of each part in a table under its name. The values at the top of the style paint the box of the node itself.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 16,
    ui.slider{value = 0.5, style = {track = {radius = 2}, fill = {background = 'success'}, knob = {radius = 4, shadows = {{y = 2, blur = 6, color = 'shadow'}}}}},
    ui.toggle{text = 'Square', style = {track = {radius = 4}, knob = {radius = 3}}},
})
```

A part that the kind does not name is an error that lists the parts of the kind. Every kind has the part `focusRing`, whose `outline` draws the focus ring.

## Backgrounds

A background is a list of layers from the bottom one up. Colors blend in that order, and a surface layer such as `{surface = 'button'}` frames the box with the image that the theme gives that surface. The first surface layer splits the colors in two groups. The colors under it fill a box that has no image, and they tint the image when the theme marks it with `colorize`. The colors over it paint over the image, rounded like the corners of the box, so a mark such as a selection shows on any image. A theme without the image paints only the colors under the surface layers.

```lua
local ui = require('haylen.ui')

ui.mount(ui.button{text = 'Bold', variant = 'toolbar', style = {
    background = {'raised', {surface = 'button'}},
    checked = {background = {'selection', {surface = 'button'}, 'selection'}},
}})
```

The built-in kinds write their fills under their surfaces in this way. A checked toolbar or icon button also paints the `selection` color over its image.

## States and conditions

A style changes with the states of the node and the conditions of its GUI and of the system. A key made of state and condition names joined with dots holds a block of values, which applies while every name of its key holds.

```lua
local ui = require('haylen.ui')

ui.mount(ui.button{text = 'Bold', variant = 'toolbar', checked = true, style = {
    background = 'raised',
    hovered = {background = 'hover'},
    checked = {background = 'selection'},
    ['checked.hovered'] = {background = 'accentHover'},
    compact = {padding = 6},
    dark = {border = {width = 1, color = 'border'}},
}})
```

The states are those that [`gui:states(id)`](../lua-api/ui.md#guistatesid) reports, such as `hovered`, `pressed`, `focusVisible`, `checked` and `disabled`.

The conditions are:

- The width class of the area of the GUI, `compact` below 600 points and `regular` otherwise, and its orientation, `portrait` or `landscape`.
- The colors of the system, `dark` or `light`, and its settings `highContrast`, `reducedMotion`, `reducedTransparency` and `screenReader`.
- The direction of the node, `rtl`.
- The pointer of the device: `finePointer` and `hoverCapable` on desktops and browsers, and `coarsePointer` on phones and tablets.
- The platform: `ios`, `ipados`, `tvos`, `macos`, `android`, `androidTv`, `web`, `windows` and `linux`.

Blocks apply in a fixed order, whatever the order of the table: blocks of fewer names before blocks of more names, conditions before states, and states in the order of their names above, so a press shows over a hover. A block with `disabled` applies last.

## Layers

A node resolves its style through the layers of the design, each over the one before:

1. The look of its kind, which the theme gives through its colors, metrics and surfaces.
2. The component style of the theme for the kind, and then the style of its variant, such as `primary`.
3. The classes of the theme that the node names in `class`, in their order.
4. The own `style` of the node.

So the own background of a hovered node shows over the hover of the theme, and a class shows over the theme. A theme file styles kinds and classes in its sections `components` and `classes`:

```json
{
    "name": "rounded",
    "components": {
        "button": {
            "radius": 999,
            "hovered": {"elevation": 1},
            "variants": {"primary": {"background": {"gradient": "linear", "angle": 90, "stops": ["accent", "accentStrong"]}}}
        }
    },
    "classes": {
        "quiet": {"background": "panel", "border": 0}
    }
}
```

```lua
local ui = require('haylen.ui')

ui.setTheme(ui.loadTheme('themes/rounded.json', 'dark'))
ui.mount(ui.row{gap = 12,
    ui.button{text = 'Go', variant = 'primary'},
    ui.button{text = 'Later', class = 'quiet'},
})
```

A variant that the kind does not draw takes the default look, which the theme can style under its name.

## Changing a style

The method `gui:setStyle(id, style)` replaces the style of a node, as setting its property `style` does, and `nil` gives the node back the look of its layers. From C++, `ui::Gui::setStyle` takes a `ui::ComponentStyle` or a JSON table.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.card{id = 'card', ui.label{text = 'Notes'}})
gui:setStyle('card', {elevation = 2, padding = {16, 24}})
```

A change costs only what it touches. A color, a shadow or a radius paints the node again. A value that takes room, such as a padding, a margin, a size, the width of a border or a text size, lays the node out again too. Each node keeps the styles of the states it showed in a small cache, so a hover that comes back resolves nothing and allocates nothing.

## Theme roles in a style

A style also takes the sections of a theme file, `colors`, `metrics`, `fonts`, `surfaces` and `sounds`. They replace the roles of the theme for the node and every node inside it, as a theme of its own would, so the look of each kind follows them.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{style = {colors = {accent = '#FF2E9E62'}, metrics = {controlRadius = 40}},
    ui.button{text = 'Greener and rounder', variant = 'primary'},
})
```
