# 🗿 Haylen Gallery

Haylen Gallery is an XR sample of a small gallery: four sculptures that move stand in a sunny hall of plaster and oak, and the person visits them in a headset, brings them into their own room or walks through the hall on a flat screen. Every piece is made up and built from the primitives of the engine, so the sample carries no model file.

## Run

```sh
haylen app run samples/xr/sculpture-gallery
```

The app starts on the flat screen on every platform. The bar at the bottom holds a button for each way into XR, and each one shows only where a runtime grants its mode or asks for it.

| Way to visit | Where it runs |
| --- | --- |
| Flat screen | Every platform, with the mouse, a finger, the keyboard, a gamepad or a TV remote. |
| Enter the hall in VR | A headset through OpenXR on Windows, Linux and Android, through WebXR in a browser and in an immersive space of visionOS. A development run without a headset takes the [runtime simulator](../../../docs/xr/xr.md#the-runtime-simulator), which the keyboard and the mouse drive inside the window. |
| View in your room | A device that shows the room around the person: a headset with passthrough, a phone in a browser with augmented reality or a phone with a plugin that brings its runtime. |

The sample lists no plugin. It asks for the feature `handTracking`, so bare hands work wherever the runtime tracks them, and an app that wants hands or passthrough on another device adds the plugin that brings them, without a change to its Lua.

| Part | What it shows |
| --- | --- |
| The hall | A render world lit by a sun that falls through a skylight and by a soft bounce. The metals mirror the hall itself, which the app captures once as it loads. |
| The pieces | Slow Tide, Three Orbits, One Line and River Stones, each moved by its own time, so a piece that stops goes on from its pose. A trigger, a pinch, a click or a tap on a piece starts or stops it. |
| The labels | A board beside each piece, a panel of the world that holds a GUI: its name, its words, three finishes and the switch of its motion. A ray, a finger, the mouse and the bar all change the same piece, and every one of them shows the change. |
| Teleport | In a headset, a trigger or a pinch held on the floor throws an arc with a ring where the person would stand, and letting go takes them there. The arc lands only on the navigation mesh of the floor, never on a plinth or behind a wall. |
| Turning | The right stick turns in steps of 30 degrees. The guide switches to smooth turning, and the edges of the views darken while the person walks or turns smoothly. |
| The guide | A second board that follows the person from piece to piece in XR, with the way to every piece, the turning, a switch for people who sit and the way out. |
| In your room | One piece at a time on the floor of the person, at its real size and with its shadow, and the guide to pick the next one. |

## Input

| Device | Walk or go | Look or turn | Act |
| --- | --- | --- | --- |
| Mouse | A click on the floor | A drag | A click on a piece, a label or the bar |
| Finger | A tap on the floor | A drag | A tap on a piece, a label or the bar |
| Keyboard | `W`, `A`, `S` and `D` | A drag of the mouse | The bar with Tab, the arrows and Enter |
| Gamepad | The left stick | The right stick | The bar |
| TV remote | Previous and Next of the bar | Each piece turns the view to it | The bar |
| Controllers | The left stick, or the trigger held on the floor | The right stick | The trigger on a piece or a board |
| Hands | A pinch held on the floor | The head, or a piece of the guide | A pinch on a piece or a board |

## Look

The hall is quiet, so the pieces and the walls behind them carry the color. The text takes the default font of the engine.

| Role | Color |
| --- | --- |
| Plaster, the walls and the window | `#F3EFE8` |
| Surface of the boards and the bar | `#FCFAF6` |
| Ink, the text | `#23262B` |
| Muted text | `#6E6A64` |
| Pine, the accent | `#2F6B5E` |
| Oak, the floor | `#CDB08A` |
| Brass, the rings and the posts | `#C99A4B` |

- Sizes. The hall is 15 meters long, 8 meters deep and 4 meters high. The pieces stand 3.4 meters apart on plinths 45 centimeters tall, and a brass ring in the floor marks the best place to look at each one. A button of a board is 11 centimeters tall, easy to hit with a ray from two meters away.
- Light. A sun that falls through the skylight from the side of the windows casts the shadows, and the beams of the skylight draw stripes on the floor. The exposure and the neutral tone mapping show the walls in the colors of the table.
- Shapes. Rounded boxes, tori, a knot and stones with smooth normals, with bevelled edges on the plinths, the boards and the panels of color.

## Verify

The headless player of the SDK runs the app with a tour by itself: it goes from piece to piece, changes finishes, stops a piece with a tap in the middle of the view, checks that the bar names the piece beside the person, logs every step and quits.

```sh
build/sdk/desktop-release/macos-arm64/bin/haylen-headless samples/xr/sculpture-gallery
```
