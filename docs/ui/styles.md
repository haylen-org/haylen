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

- Box values paint the box of the node or of a part: the background layers, the border with its sides, the corner radii and the corner shape, or the [polygon](#polygons) that takes their place, the shadows, the elevation and the outline. Padding, margin and sizes take room in the layout. Everything a node holds lies inside its padding: its children, its text, its pictures and the parts of a control, such as the track of a slider. The background of the node, the surface of a control, such as the field of a text field or the pill of a chip, and the press of a control take its whole box, so a button with a padding presses anywhere on it.
- Text values are `color`, `font`, `size`, `bold` and `italic`. They pass to every node inside, as the text of nested elements does.
- Effects are `opacity`, `tint`, `transform`, `filter`, `backdrop`, `blendMode`, `mask` and `clip`, which apply to the node and everything it draws, as [effects](#effects) explains.
- Motion is `transition` and `transitions`, which move the other values when the style changes, as [motion](#motion) explains.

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

## Style properties

A kind of the app or of a plugin can declare values of its own style, such as the color of the needle of a gauge or the width of the needle. Each one is a style property with a name and an initial value, a color or a number. A style sets them under `properties`, for the node and for each part, in every state and condition, like the values of every node. So the style of the kind, its variants, the component styles of the theme, the classes and the style of the node all reach them. A style property takes the value that the last layer sets, or its initial value when no layer sets one.

```lua
local ui = require('haylen.ui')

ui.addComponent('gauge', {
    properties = {level = 0.5},
    parts = {'track'},
    styleProperties = {needle = 'accent', needleWidth = 3},
    style = {track = {background = 'panel', radius = 4}, hovered = {properties = {needleWidth = 5}}},
    variants = {warning = {properties = {needle = 'warning'}}},
    paint = function(gauge, bounds, list, style)
        list[#list + 1] = {draw = 'box', part = 'track', bounds = bounds}
        local x = bounds.width * gauge.level
        list[#list + 1] = {draw = 'line', points = {x, 0, x, bounds.height}, width = style.needleWidth, color = style.needle}
    end,
})

ui.mount(ui.column{gap = 12,
    ui.gauge{level = 0.3},
    ui.gauge{level = 0.9, variant = 'warning', style = {properties = {needleWidth = 4}}},
})
```

A color of a style property may name a color role of the theme, such as `accent`, so it follows the theme. A style property moves through the transitions of the style like every other value, as [motion](#motion) explains, and a change of its value paints the node again, so the function `paint` of a kind of a script runs again in every frame of the motion and receives the value of that frame. A name that the kind does not declare, or a value of the other type, is an error, and no style property takes the name of a value that every style moves, such as `background`, since the transitions of a style name both. A class styles every kind that holds it, so a value of a class whose type differs from the style property of the same name of a kind sets nothing there, as a part of a class that a kind lacks styles nothing.

A kind of Lua declares its style properties with `styleProperties` of [`ui.addComponent`](../lua-api/ui.md#uiaddcomponentkind-definition-options) and reads them in the fourth argument of its function `paint`. A kind of a plugin declares them in the field `styleProperties` of the description of [`haylen.ui.ComponentKinds`](../reference/contract.md) and reads them through `getStyleColor` and `getStyleNumber` of its painter, which also draws the box of a part with `drawBox` and gives its text color with `getTextColor`. A kind of C++ declares them with `KindBuilder::styleProperty` and reads them in the `properties` of the resolved style of the node or of a part, at the place that `KindDescriptor::findStyleProperty` gives.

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

## Polygons

The value `polygon` gives a box the form of a rounded polygon in place of its rectangle: a star, a hexagon, a circle, a pill or any polygon of your own. Its options are those of [`graphics2d.newPolygon`](../lua-api/graphics2d.md#graphics2dnewpolygonoptions). The polygon fills the box that the layout gives the node, and the kinds `'regular'`, `'star'` and `'circle'` lie centered in the largest square of it.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{gap = 24,
    ui.button{text = 'Play', width = 120, height = 120, style = {
        polygon = {kind = 'circle'},
        transition = {spring = 'motion.bouncy'},
        hovered = {polygon = {kind = 'star', points = 8, innerRadius = 0.8, rounding = 0.3}},
        pressed = {polygon = {kind = 'regular', points = 6, rounding = 0.3}},
    }},
    ui.image{image = 'images/photo.png', width = 120, height = 120, fit = 'cover', style = {
        clip = 'shape', polygon = {kind = 'star', points = 7, innerRadius = 0.75, rounding = 0.5},
    }},
})
```

Everything of the box follows the form: the background, the border, which takes the width and the color of its top side all around, the shadows, the outline, the blurred `backdrop` and the focus ring, whose line runs around the polygon even in a theme that draws its ring with an image. The node takes the pointer only inside the polygon, so a press between two points of a star reaches what lies below. With `clip = 'shape'` the polygon also cuts a picture and the nodes inside, for the eye and for the pointer.

A change from one polygon to another morphs with the transition of `radius`, from the form on the screen, so a hover that ends halfway turns back from there. A box that takes a polygon in place of its corners switches halfway, and the kind `'rectangle'` with a `rounding` gives a rectangle that morphs. For a form that an app moves by itself, such as a mark that shows that something loads, give the [`polygon` of the transform](../lua-api/ui.md#uitransform) of the node a morph and tween its `progress`.

Three things keep their form. A polygon is not mirrored in a right-to-left layout, the children of a node lay out in its rectangle, so its padding keeps them inside a star, and a native view that a node shows keeps the corners of its style, since the system rounds it.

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
- The colors of the system, `dark` or `light`, and its settings `highContrast`, `reducedMotion`, `reducedTransparency`, `screenReader` and `forcedColors`.
- The direction of the node, `rtl`.
- The pointer of the device: `finePointer` and `hoverCapable` on desktops and browsers, and `coarsePointer` on phones, tablets, watches, cars and headsets.
- The platform: `ios`, `ipados`, `tvos`, `visionos`, `macos`, `android`, `androidTv`, `web`, `windows` and `linux`.
- The device: `watch` on a watch of Wear OS, `car` in a car with Android Automotive OS and `headset` on Apple Vision Pro and on a headset with Android. They hold beside the platform, `android` or `visionos`, and their blocks apply after its blocks.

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
            "variants": {"primary": {"background": {"gradient": "linear", "angle": 1.5707964, "stops": ["accent", "accentStrong"]}}}
        }
    },
    "classes": {
        "quiet": {"background": "panel", "border": 0}
    }
}
```

```lua
local ui = require('haylen.ui')

ui.loadTheme('themes/rounded.json')
ui.setTheme('rounded')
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

## Motion

A style moves from one look to the next through its `transition` instead of jumping. A hover, a press, a check, a change of class and a new style all move the values that the transition covers, and every other value changes at once.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 12,
    ui.button{text = 'Curve', style = {
        transition = {duration = 'motion.short', easing = 'motion.emphasized'},
        hovered = {background = 'accentHover', transform = {scale = 1.04}},
        pressed = {transform = {scale = 0.96}},
    }},
    ui.card{style = {
        transition = {spring = 'motion.bouncy', properties = {'transform', 'shadows'}},
        transitions = {background = 0.12},
        hovered = {transform = {translateY = -4}, elevation = 3, background = 'raised'},
    }, ui.label{text = 'Lifts on hover'}},
})
```

A transition is a curve or a spring. A curve takes a duration and an easing, the tokens of the theme or a cubic Bézier curve of your own. A spring takes a stiffness, a damping and a mass, or the springs `motion.snappy` and `motion.bouncy` of the theme, and has no duration: it settles when its values come to rest. A spring keeps its speed when its target changes, so a card that the pointer leaves halfway through its lift turns back smoothly. Every motion starts from the look on the screen, so a curve that changes direction never jumps either.

Values move in the way that keeps them natural. Colors blend in Oklab with premultiplied alpha, so blue never passes through gray on its way to yellow and a color that fades keeps its hue. Gradients move stop by stop over the stops of both, a list of shadows that grows takes the new shadow out of a transparent copy of itself, lengths move side by side and corner by corner, a corner that changes its shape passes through superellipses, and one [polygon](#polygons) morphs into another. Values that have no numbers between them, such as the style of a border, switch halfway.

The style properties of a kind move the same way. The `transition` of a style moves them with every other value, a `transition` with `properties` moves the style properties it names, and `transitions` gives a style property a transition of its own by its name. A color blends in Oklab and a number moves straight, from the value on the screen, by a curve or a spring, and the paint of the kind receives the value of each frame: the function `paint` of a kind of a script, `getStyleColor` and `getStyleNumber` of the painter of a kind of a plugin and the resolved style that `Component::getStyle` gives a kind of C++.

```lua
local ui = require('haylen.ui')

ui.addComponent('gauge', {
    properties = {level = 0.5},
    styleProperties = {needle = 'accent', needleWidth = 3},
    style = {
        transitions = {needle = 'motion.short', needleWidth = {spring = 'motion.snappy'}},
        hovered = {properties = {needleWidth = 6}},
    },
    variants = {warning = {properties = {needle = 'warning'}}},
    paint = function(gauge, bounds, list, style)
        local x = bounds.width * gauge.level
        list[#list + 1] = {draw = 'line', points = {x, 0, x, bounds.height}, width = style.needleWidth, color = style.needle}
    end,
})
```

The `transform` value moves and scales a node around its center only on the screen. Its input stays where its layout puts it, which suits a press that shrinks a button or a card that lifts.

### Appearing and disappearing

The keys `appear` and `disappear` hold the look that a node comes from when it shows for the first time and the look it goes to when it leaves its GUI. The node moves between them and its style by its transitions. The time of the frame that built the node does not count, so it appears from the start even when it comes with a heavy screen. A node that disappears stays on the screen until its motion ends, without input or focus and hidden from screen readers, while its `unmount` event arrives at once.

```lua
local ui = require('haylen.ui')

local toast = {
    transition = {duration = 'motion.medium', easing = 'motion.decelerate'},
    appear = {opacity = 0, transform = {translateY = 16}},
    disappear = {opacity = 0, transform = {scale = 0.9}},
}

local gui = ui.mount(ui.column{id = 'toasts', gap = 8})
gui:replaceChildren('toasts', {ui.card{id = 'saved', style = toast, ui.label{text = 'Saved'}}})
```

### Layout motion

A container with `animateLayout` slides its children from where they drew to where a new layout puts them, such as the items of a list that come, leave or change places. The layout runs once, and the children draw at their old places through the transforms of their paint while the difference moves away. Give the children an `id`, so a child that changes places is the same child after `gui:replaceChildren`.

```lua
local ui = require('haylen.ui')

local gui = ui.mount(ui.column{id = 'list', gap = 8, animateLayout = {spring = 'motion.snappy'}})
gui:replaceChildren('list', {ui.label{id = 'b', text = 'Bread'}, ui.label{id = 'a', text = 'Apples'}})
```

### Reduced motion

When the system asks for reduced motion, a transition whose `motion` is `'decorative'`, the default, ends at once. An `'essential'` transition, one that tells the person what changed, becomes a short cross-fade of its colors, its opacity and the style properties of the kind, while its sizes, places and corners change at once. Layout motion follows the same rule, and an essential slide fades the child in at its new place. A style can also give looks of its own under the `reducedMotion` condition.

```lua
local ui = require('haylen.ui')

ui.mount(ui.card{id = 'saved', style = {
    -- The card tells the person that the save worked, so its motion is essential and fades under reduced motion.
    transition = {duration = 'motion.medium', easing = 'motion.decelerate', motion = 'essential'},
    appear = {opacity = 0, transform = {translateY = 16}},
}, ui.label{text = 'Saved'}})
```

### Cost

Each GUI keeps one pool of motion, and a node takes a slot of it only while it moves. A motion that runs allocates nothing after its first frame and asks for the next frame until it settles, so an app whose `window.redraw` is `onChange` draws exactly the frames the motion needs. A color, a shadow or a radius that moves records the box of the node again, the opacity, the tint and the transform replay its paint as it is, and a padding, a margin or a size that moves lays the node out in each frame of its motion.

## Effects

The effects of a style change how the node and every node inside it draw together. A plain `opacity` or `tint` multiplies the colors of each draw, which costs nothing. The other effects draw the node and its subtree as one group, an image that the 2D renderer then draws as one, through the [groups of the renderer](../2d/graphics.md#filters-and-masks-of-groups).

- `opacity` fades the node. While nothing the node draws lies over something else it draws, such as labels side by side, the opacity multiplies each draw. A node that paints a box under its content, or whose children overlap or overlap themselves, fades as one group, so the box never shows through the text above it. A node with more than eight visible children fades as one group without comparing them.
- `tint` multiplies the colors of the node and everything inside it, which is the same for each draw and for a group.
- `filter` is a list of filter functions that apply in their order, such as `{{saturate = 0}, {blur = 2}}`: `blur`, `brightness`, `contrast`, `saturate`, `grayscale`, `sepia`, `invert`, `hueRotate`, `colorMatrix` and one `dropShadow`, whose shadow follows the shape of everything the node draws. The [`haylen.graphics2d` reference](../lua-api/graphics2d.md#filters) explains each function.
- `backdrop` blurs what lies behind the box of the node, within its corners, under everything the node paints. It is `'glass'` for the glass of the theme, a table of the values of a glass, or a list of filter functions without a drop shadow, such as `{{blur = 16}, {saturate = 1.4}}`.
- The `blur` of a `filter` and of a `backdrop` takes a number or a [progressive blur](../graphics/effects.md#progressive-blur) over the box of the node, such as `{{blur = {stops = {{0, 24}, {1, 0}}}}}` for a header that melts into the page under it.
- `blendMode` mixes the image of the node with what lies below, such as `'multiply'`, `'screen'` or `'overlay'`, as a layer of a drawing program does.
- `mask` cuts the node by a gradient or a picture over its box, such as a gradient from white to transparent that fades a list out at its bottom. A mask whose picture is still loading shows nothing of the node.
- `clip` keeps the content of the node and the nodes inside it within its box: `'bounds'` clips to its rectangle and `'shape'` to its corners and corner shapes or to its [polygon](#polygons). The shadows and the outline of the box stay whole, and a clip alone draws no group.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 16, padding = 24,
    ui.panel{style = {radius = 16, clip = 'shape', filter = {{sepia = 0.4}, {dropShadow = {y = 8, blur = 16}}}},
        ui.image{image = 'images/photo.png', width = 320, height = 200},
        ui.label{text = 'Old photograph'},
    },
    ui.panel{style = {backdrop = {{blur = 20}, {saturate = 1.6}}, background = '#33FFFFFF', radius = 12},
        ui.label{text = 'Frosted'},
    },
    ui.scroll{height = 300, style = {mask = {gradient = 'linear', angle = math.pi / 2, stops = {'#FFFFFFFF', {color = '#FFFFFFFF', at = 0.8}, '#00FFFFFF'}}},
        ui.column{ui.label{text = 'Row 1'}, ui.label{text = 'Row 2'}, ui.label{text = 'Row 3'}},
    },
})
```

A group costs the image of the node in a pass of its own, and a blur or a blurred shadow renders that image again into smaller images over the area the node covers. So effects suit cards, photographs and panels, and a list of many rows fades with one `mask` on the list, never one on each row. Groups and their images live as long as the node draws, so a node that draws the same effects every frame allocates nothing.

## Theme roles in a style

A style also takes the sections of a theme file, `colors`, `metrics`, `fonts`, `surfaces` and `sounds`. They replace the roles of the theme for the node and every node inside it, as a theme of its own would, so the look of each kind follows them.

Every [layer](#layers) of a style can set them: the style of a kind and of its variants, the component styles and the classes of a theme, and the own style of the node. The roles apply in the order of the layers, each over the one before, so a class sets roles over the component style of the theme, and the own style of the node wins over its classes. A role that no layer sets comes from the nodes around the node, or from the theme.

```lua
local ui = require('haylen.ui')

ui.mount(ui.row{style = {colors = {accent = '#FF2E9E62'}, metrics = {controlRadius = 40}},
    ui.button{text = 'Greener and rounder', variant = 'primary'},
})
```

A class of a theme gives the same roles to every area that names it:

```json
{
    "name": "shop",
    "classes": {
        "sale": {"colors": {"accent": "#FFD64545"}, "metrics": {"controlHeight": 72}}
    }
}
```

```lua
local ui = require('haylen.ui')

ui.loadTheme('themes/shop.json', {base = 'light'})
ui.setTheme('shop')
ui.mount(ui.column{gap = 16,
    ui.row{class = 'sale', ui.button{text = 'Red and tall', variant = 'primary'}},
    ui.row{class = 'sale', style = {metrics = {controlHeight = 48}}, ui.button{text = 'Red and low', variant = 'primary'}},
})
```

## Tokens and themes

A theme holds tokens besides its roles: named values that styles and components read by name. A style that names a token takes its value from the theme on screen each time it resolves, so a switch of the theme moves every node that names it, and a theme file can change a whole design by changing a few tokens.

| Token | Names | Value |
| --- | --- | --- |
| Palette | `palette.<name>`, such as `palette.brand` or `palette.blue.500` | A color of the `palette` section, which the colors of the theme and every color of a style can name. |
| Space | `space.none`, `space.extraSmall`, `space.small`, `space.medium`, `space.large`, `space.extraLarge` | A length in UI units, for a padding, a margin or a size. |
| Radius | `radius.none`, `radius.small`, `radius.medium`, `radius.large`, `radius.extraLarge`, `radius.full` | A radius in UI units, for the corners. |
| Elevation | `elevation.0` to `elevation.5` | A key shadow, an ambient shadow and the share of the color `surfaceTint` that a surface at that level takes. |
| Motion | `motion.short`, `motion.medium`, `motion.long`, `motion.standard`, `motion.emphasized`, `motion.decelerate`, `motion.accelerate`, `motion.snappy`, `motion.bouncy` | Durations in seconds, easings as cubic Bézier curves and springs, for transitions. |
| Type | `type.displayLarge` to `type.captionSmall`, in the steps `display`, `headline`, `title`, `body`, `label` and `caption`, each `Large`, `Medium` and `Small` | A font, a size, a weight from 100 to 900 and a slant, which the `font` of a style names. |
| Density | `compact`, `standard`, `comfortable` | A scale of the heights and the spaces of controls, rows and chips. |

The section `tokens` of a theme file sets them, and the theme that the file starts from gives every token that it leaves out. A level of elevation that no theme sets casts the shadow that the metrics `shadowSize` and `shadowOffset` give, so the built-in themes look as they always do.

```json
{
    "name": "brand",
    "palette": {"brand": "#FF2F6FDE", "brandSoft": "#FF1B3A6B"},
    "colors": {"accent": "palette.brand", "accentBackground": "palette.brandSoft"},
    "tokens": {
        "density": "compact",
        "space": {"medium": 12},
        "radius": {"large": 20},
        "elevation": {"2": {"key": {"y": 6, "blur": 14, "opacity": 0.4}, "ambient": {"blur": 4, "opacity": 0.2}, "tint": 0.08}},
        "motion": {"durations": {"medium": 0.25}, "easings": {"emphasized": [0.05, 0.7, 0.1, 1]}},
        "type": {"titleLarge": {"font": "rounded", "size": 44, "weight": 700}}
    }
}
```

A style names the tokens in the values they fit: a space or a radius in `padding`, `margin`, the sizes and `radius`, a level in `elevation`, a color of the palette in every color and a step of the type scale in `font`. This card needs the theme `brand` above, whose palette holds `brandSoft`, and a name that the theme on screen lacks raises an error that names it:

```lua
local ui = require('haylen.ui')

ui.mount(ui.card{style = {padding = 'space.medium', radius = 'radius.large', elevation = 'elevation.2', background = 'palette.brandSoft'},
    ui.label{text = 'Weekly report', style = {font = 'type.titleLarge'}},
})
local gap = ui.themeToken('space.medium')
```

### Switching themes

The function `ui.setTheme(name, {transition = ...})` switches at once, or moves every value of the theme to the new one over a duration and an easing, which name tokens of motion or give seconds and the four numbers of a Bézier curve. Colors move in the Oklab space, so a move between two colors of the same lightness keeps it, and the values that cannot move, such as fonts, images and the styles of components and classes, switch at the middle of the transition. A color of the palette that only one of the two themes holds keeps its value through the whole transition, so a style that names a color of the new theme draws from the first frame. The last frame shows the new theme exactly. Reduced motion of the system makes every transition instant.

A switch draws again only the kinds of nodes that read a value that changed: each kind of component learns which roles and tokens its nodes read, and a switch that changes the color `danger` alone records the paint of the nodes that read it and nothing else. A token that takes room, such as a space, a metric or a size of the type scale, lays the GUIs out again. A theme added again under its name, such as from its file in development, takes the place of the theme on screen the same way, so the focus, the scroll and the selection stay.

```lua
local ui = require('haylen.ui')

ui.setTheme('light', {transition = {duration = 'motion.medium', easing = 'motion.emphasized'}})
```

### Forced colors

While the system forces its own colors, the UI draws every color role in one of the eight colors of the system, `canvas`, `canvasText`, `linkText`, `grayText`, `highlight`, `highlightText`, `buttonFace` and `buttonText`, by the meaning of the role, and a style block of the condition `forcedColors` changes a node in that mode. The section `forcedColors` of a theme file maps a role to another color of the system, with an alpha for a role that only tints, such as `hover`.

```json
{"name": "brand", "forcedColors": {"accent": "linkText", "hover": {"color": "highlight", "alpha": 0.2}}}
```

### Text scale

The text grows along the curve of the system: the text of each family of the type scale grows by the factor the system gives text of its size, so small text grows more than large text on iOS and Android, and the browser, Windows and Linux grow every size by one factor. A node bounds the growth of its text and of the text inside it with `maxTextScale`, such as `maxTextScale = 1.5` on a title, and the function `accessibility.scaleText(points, family)` returns the size that the system gives text of a family.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 8,
    ui.label{text = 'Harbor', font = 'title', maxTextScale = 1.5},
    ui.label{text = 'The boats come back at dawn.'},
})
ui.setTextScale(1.3)
```
