# 🏝️ Haylen Atoll

Haylen Atoll is a small living island on a table. The person raises and lowers its land, makes it rain, plants seeds and moves the sun, and the water, the plants and the animals answer. In a headset they do it with their bare hands or with controllers, at a table on a terrace or on the real table of their room. On a flat screen the mouse, a finger, the keyboard, a gamepad and a TV remote do the same.

The sample uses only the public Lua API and lists no plugin, so it doubles as a worked example of an app of XR that also runs without a headset: hands, controllers, anchors, a teleport, GUIs in the world, surface shaders that read the numbers of a simulation, batches that grow by themselves and a day with its lights.

## Run

```sh
haylen app run samples/xr/tabletop-island
```

The app starts on the flat screen on every platform. Two buttons lead into XR, and each one shows only where a runtime grants its mode or asks for it.

| Way to visit | Where it runs |
| --- | --- |
| Flat screen | Every platform. |
| Enter in VR | A headset through OpenXR on Windows, Linux and Android, through WebXR in a browser and in an immersive space of visionOS. A development run without a headset takes the [runtime simulator](../../../docs/xr/xr.md#the-runtime-simulator), which the keyboard and the mouse drive inside the window. |
| Put it on my table | A device that shows the room around the person: a headset with passthrough, a phone in a browser with augmented reality or a phone with a plugin that brings its runtime. |

These launch arguments open one moment, for a capture or a UI test:

| Argument | What it does |
| --- | --- |
| `--hour <hour>` | Starts at an hour of the day, from 0 to 24. |
| `--after <seconds>` | Lets the island live for some seconds before it shows. |

## What a person does

| Act | Bare hand | Controller | Mouse and finger | Keyboard | Gamepad | TV remote |
| --- | --- | --- | --- | --- | --- | --- |
| Raise and lower | Pinch the land, then move the hand up or down | Hold the trigger on the land, then move up or down | Pick `Raise` or `Lower`, then hold the land | Move the ring with the arrows, hold Space | Move the ring with the left stick, hold the right or the left trigger | Move the ring, hold Select |
| Rain | Hold the cloud | Hold the trigger on the cloud | Pick `Rain` and hold the land, or drag the cloud | `Rain` and Space | `Rain` and the south button | `Rain` and Select |
| Plant | Take a seed from the bowl and let it go | The trigger on the bowl | Pick `Plant` and press the land, or drag a seed out of the bowl | `Plant` and Space | `Plant` and the south button | `Plant` and Select |
| Move the hour | Hold the sun or the moon and take it along the arch | The trigger on the sun | Drag the sun, or pick `Time` and drag | `Time` and Space | `Time` and the south button | `Time` and Select |
| Pick up an animal | Pinch it | The trigger on it | Drag it | Hold `F` with the ring beside it | Hold the north button with the ring beside it | None |
| Look around | Walk, the sticks | The sticks, or the trigger held on the floor to step there | A drag beside the island, two fingers, the wheel | `Z` and `X` to go away and come nearer | The right stick, and a press of either stick to go away or come nearer | None |
| Next tool | None | None | The bar | `E` and `Q` | The shoulders | Play and pause |

In a headset the right stick turns in steps of 30 degrees or smoothly, and the edges of the views darken while the person walks or turns smoothly. A wooden sign on the table shows who lives on the island and holds the turning, a switch for people who sit and the way out. In the room of the person the island follows their gaze over the surfaces that the device finds until they put it down, and an anchor keeps it there.

## The rules of life

| Part | Rule |
| --- | --- |
| Water | Rain runs to the lowest neighbor, fills hollows into ponds and ends in the sea. A bay that a hand digs down to the rim fills with the sea. |
| Snow | Land higher than 9.8 centimeters keeps snow, whose melt feeds a stream. So a new mountain brings its own river. |
| Soil | Fresh water wets the ground around it. Wet ground turns green within seconds, and dry ground fades over minutes. |
| Plants | A seed becomes what its place allows: a palm at the beach, a pine up high, a tree or flowers in wet soil, a lily on a pond, a cactus on dry land and a coral under the sea. Plants seed themselves where the soil is green, and leave when their place drowns. |
| Animals | Each kind comes by itself once the island gives what it needs: a crab for a beach, sheep for a meadow, gulls for trees, a family of ducks for a pond and a whale for wide deep sea. |
| Cottages | People build where many trees and a pond are near. Their windows light at night. |

## How it is built

| Part | Where | What it shows |
| --- | --- | --- |
| The life | `source/life/` | A simulation in Lua without a word about drawing: 64 by 64 cells, twelve steps a second, each step cut into five parts that the frames share. The same acts at the same steps always make the same land with the same plants and cottages, while the animals move with the frames. |
| The fields | `source/view/block.lua`, `content/shaders/library/fields.glsl` | The heights, the water and the soil reach the shaders as textures whose texels hold the bytes of a float, so a hand that shapes the land rebuilds no mesh. The scripts and the shaders read a point through the same smooth curve. |
| The grass | `content/shaders/grass.glsl` | One batch of 2,600 tufts that never changes. Each tuft reads the soil under it and grows by itself. |
| Plants and animals | `source/view/garden.lua`, `source/view/menagerie.lua` | A batch for each kind. The models carry how their legs, wings and tails move in their texture coordinates, so no animal needs a skeleton. |
| The light | `source/view/light.lua` | One light that casts shadows from where the sun or the moon hangs on the arch, and a sky in the colors of the hour. The brass of the arch mirrors the terrace, which the app captures once as it loads. |
| The rays | `source/view/touch-sheet.lua` | Coarse sheets on a layer that no camera sees, so the beam of a controller ends on the land and the arc of a step on the floor. |
| The hands | `source/hands/` | One `Grip` for every kind of hand. A pinch and the ring of the keys hand it a point, and a controller, the mouse and a finger hand it a ray. |

## Art

The sample takes the family style of [Haylen Island](../../games/tiny-island/README.md#art) into a diorama.

| Part | Rule |
| --- | --- |
| Look | A toy that stands on a table: rounded low shapes, clean silhouettes and few details that read from a meter away. |
| Color | Vertex colors in clean flat areas, light on top and dark below. No noise and no photographic texture. |
| Palette | Grass `#86CB4C`, sand `#F6DB9A`, water `#5FD6D6` to `#1B86AE`, soil `#8A5638`, clay `#C9854F`, stone `#7F7896`, warm wood and brass. |
| The cut | The block shows its layers like a cake: turf, dark soil, clay and stone, with the sea as colored glass. |
| Light | A warm sun and a cool sky by day, orange and violet at dusk, and blue moonlight at night, in which only windows, lanterns and fireflies are warm. |
| Interface | Indigo panels `#2F3352`, blue `#2F86F6` for what is picked, white text and a yellow `#FFC93C` focus ring. The icons keep the navy outline `#1E1B33` of the family. |

| Thing | Size |
| --- | --- |
| The block | 80 cm wide, the peaks up to 15 cm over the sea |
| A tree, a palm, a pine | 4.6, 5.2 and 5.4 cm tall |
| A cottage | 4 cm wide |
| A sheep | 2.7 cm long |
| The arch of the sun | 1 m wide |
| The table | 1.3 m wide and 75 cm tall |

Blender writes the models from the scripts of `tools/`, the painted icons come from one sheet of the `codex` command line, and a script synthesizes the sounds:

| Command | What it writes |
| --- | --- |
| `PYTHONPATH=tools:samples/xr/tabletop-island/tools /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-use-system-env --python samples/xr/tabletop-island/tools/write-plants.py` | The plants. The scripts `write-residents.py` and `write-things.py` run the same way and write the animals and everything else. |
| `uv run samples/xr/tabletop-island/tools/pack-icons.py <sheet.png>` | The icons, cut from the painted sheet. With a name after a picture of one icon, such as `sound-off`, it writes that icon alone. |
| `uv run --with numpy --with soundfile samples/xr/tabletop-island/tools/write-sounds.py` | The loops and the sounds. |

## Verify

The headless player runs the app with a tour by itself: it raises land with the mouse, lets it rain until the soil turns green, plants a seed, brings the night, waits for the animals, logs every step and quits. A step that takes too long fails the run.

The UI tests press the island and the tools on a phone and read the line over the bar:

```sh
haylen app test samples/xr/tabletop-island --target ios-simulator
```
