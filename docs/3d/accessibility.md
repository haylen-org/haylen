# ♿ Accessibility in 3D

This page explains how 3D views respect the settings of the person who plays: less motion, light that does not flash, colors that every eye tells apart, and text that is large and clear enough to read. It also says what the engine does by itself and what an app offers. The settings of the system themselves are in [`haylen.accessibility`](../lua-api/accessibility.md).

## What follows the system

The engine reads the settings of the system and follows them in every 3D view.

| Setting | What the engine does |
| --- | --- |
| Reduced motion | Camera shakes and the bob of a walk hold still, the motion blur, the radial blur and the afterimage leave the view, the grain of film and the faults of a glitch hold still, outlines stop pulsing, and captions move at once. |
| Reduced motion with the effect `'flashReduction'` | Light that comes up too fast over a large part of the view is dimmed. |
| Text size | Texts with `screenSize`, captions and the GUIs of panels grow. |
| High contrast | Texts take an outline that stands out from their color, and the GUIs of panels take their high contrast theme. |
| Screen reader | The GUIs of panels join the tree that it reads. |

Every one of these is a default. An app turns each off, or on for a player whose system does not ask for it, such as from a settings screen of its own.

## Less motion

A camera that moves by itself makes some people sick. While the person asks the system for less motion, [`shake:apply`](../lua-api/graphics3d.md#shakeapplycamera-dt-options) leaves the camera where its control placed it. The `trauma` of the shake, the strength that every hit adds to, fades all the same, so the game still reads it for a sound or the rumble of a gamepad.

The motion that the person asks for stays: a camera still turns with the mouse and follows the character. The option `reducedMotion` of the shake and of the [input of a control](../lua-api/graphics3d.md#cameracontrol3d) takes the place of the setting of the system, so an app offers its own switch:

```lua
local accessibility = require('haylen.accessibility')
local graphics3d = require('haylen.graphics3d')

local settings = {calmCamera = accessibility.settings().reducedMotion}
local shake = graphics3d.newCameraShake()

local function update(dt)
    orbit:update(dt)
    shake:apply(camera, dt, {reducedMotion = settings.calmCamera})
end
```

## Flashes

Light that flashes over a large part of the screen can cause a seizure. The guidelines for accessible content ask for at most three general flashes in any second. Lightning, explosions, strobes and muzzle flashes pass that limit easily.

The effect `'flashReduction'` keeps a view under it. It measures how bright each part of the view is, in a coarse grid. A part may become darker at once, and it may become brighter only by the share `maxRise` of the white of the display in each second. So a light that flickers never reaches its brightness, and a light that stays on comes up softly and stays. The colors of a part that is dimmed keep their hue.

Name the effect in the `effects` of the camera. It works while the person asks the system for less motion, and costs nothing otherwise:

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({post = {effects = {'bloom', 'flashReduction'}}})
```

The option `always` turns it on for a player whose system does not ask for it, and the `post` of the camera takes it under the name of the effect:

```lua
camera.post = {effects = {'bloom', 'flashReduction'}, flashReduction = {always = settings.reduceFlashes, maxRise = 0.2}}
```

The first frame of a view and a cut of its camera show their light at once, so a scene never fades in by itself. An app that cuts between a dark and a bright place many times in a second still flashes, and only the app can change that.

The effect works on one view. A flash that the app draws in 2D over the view, such as `camera:flash` of a 2D camera or a white panel, does not pass through it. Check [`accessibility.settings().reducedMotion`](../lua-api/accessibility.md) before you draw one.

## Color vision

About one man in twelve does not tell some colors apart. A deficiency is one of three kinds:

| Name | What the eye lacks |
| --- | --- |
| `'protanopia'` | Red. Red looks dark, and red and green look alike. |
| `'deuteranopia'` | Green. Red and green look alike. |
| `'tritanopia'` | Blue. Blue and green look alike, and so do yellow and pink. |

The effect `'colorVision'` shows a view through such an eye, so you see whether your game still reads. With `correct`, it moves the differences that the eye cannot see into colors that it can, which an app offers as a setting:

```lua
camera.post = {effects = {'colorVision'}, colorVision = {vision = 'deuteranopia', correct = true}}
```

Name it last among the effects, so it sees the colors that the others leave. The 2D canvases take the same vision through the options `colorVision` and `correctColorVision` of [`graphics2d.beginWorld`](../lua-api/graphics2d.md#graphics2dbeginworldcamera-options). No filter replaces a design that carries its meaning by more than color, such as a shape, an icon or a word next to the color.

## Text and GUIs of the world

A [`Text3D`](billboards.md#text-in-the-world) with `screenSize`, such as the name over a character, grows with the text size of the system. A text in meters, such as a sign on a wall, keeps its size, since it is part of the world and the person walks closer to read it.

While the system asks for more contrast, every letter takes an outline of black or white, whichever stands out from its color. A text whose own outline already stands out keeps its color. Only fonts with a distance field draw outlines, as every TrueType and OpenType font does.

```lua
-- The name follows the person, and the score of the arcade machine keeps its look.
local name = world:addText({text = 'Ada', style = {size = 22}, billboard = 'spherical', screenSize = true})
local score = world:addText({text = '0420', style = {size = 60}, followsContrast = false})
```

The GUIs of [panels](world-guis.md) are GUIs like those of the screen. They follow the text size, the high contrast theme and the opaque surfaces of the system without a line of code. Their area stays the same while their text grows, so give a panel layouts that wrap or scroll. [Captions](world-guis.md#captions) grow with the text size too.

## Screen readers

The elements of the GUIs of panels join the tree that screen readers read, at the place of the screen where the panel shows them, as [keys and screen readers](world-guis.md#keys-and-screen-readers) explains. The rest of the world is a picture that no screen reader describes. Tell what happens in it with [`accessibility.announce`](../lua-api/accessibility.md), or with labels of a GUI over it, such as the [anchors](anchors.md) that follow points of the world.

## From C++

The effects are `haylen::graphics3d::FlashReduction3D` and `haylen::graphics3d::ColorVision3D`, whose options a camera takes as `PostSettings3D`. The shake takes whether it holds still, which an app reads from the settings of the engine:

<!-- example
void example(haylen::core::Engine& engine, haylen::graphics3d::Camera3D& camera, haylen::graphics3d::CameraShake3D& shake, float deltaTime)
-->
```cpp
#include "haylen/3d/graphics/CameraShake3D.hpp"
#include "haylen/3d/graphics/FlashReduction3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/Accessibility.hpp"

using namespace haylen::graphics3d;

camera.post.effects = {{.name = "flashReduction", .settings = PostSettings3D::of(FlashReduction3D::Options{.maxRise = 0.2F})}};
shake.apply(camera, deltaTime, engine.getAccessibility().getSettings().reducedMotion);
```

An effect of a plugin reads `reducedMotion` from the `PostEffect3D::Frame` that it draws, and `seconds` for the time since the frame before.
