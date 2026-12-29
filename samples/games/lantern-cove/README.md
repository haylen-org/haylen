# 🏮 Haylen Lanterns

Haylen Lanterns is a complete 3D game in Lua on top of Haylen. A lamplighter lives on an island in a cove with four cold beacons, one on the hill and one on each islet. The player carries barrels of oil to them, over land and by boat. Every night crabs dig themselves out of the sand and go after the player, and only the light of a burning beacon keeps them away. The voyage ends when all four beacons burn, and the voyage of the fewest days is the record.

The game uses only the public Lua API, so it doubles as a worked example of a third-person 3D game: terrain, water with a boat that floats, a cycle of day and night, animated characters with foot placement, enemies on a navigation mesh, physics of objects, particles, sounds in space and a UI for every device.

## Run

The commands run from the root of the repository:

| Where | Command |
| --- | --- |
| Desktop player with hot reload | `haylen app run samples/games/lantern-cove` |
| macOS app | `haylen app run samples/games/lantern-cove --target macos` |
| Mac Catalyst | `haylen app run samples/games/lantern-cove --target catalyst` |
| iPhone and iPad simulator | `haylen app run samples/games/lantern-cove --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/games/lantern-cove --target tvos-simulator` |
| Android device or emulator | `haylen app run samples/games/lantern-cove --target android --device <serial>` |
| Browser | `haylen app run samples/games/lantern-cove --target web` |

These launch arguments open a voyage at one moment, for a capture or a UI test:

| Argument | What it does |
| --- | --- |
| `--play` | Starts the voyage without the title. |
| `--phase <phase>` | Starts it in `dawn`, `day`, `dusk` or `night`. |
| `--place <place>` | Starts it at the `camp`, at the `dock` or at the `beacon` on the hill. |

On the headless player the game plays itself. The file `source/tour.lua` drives the actions of the player: it lights the beacon on the hill, sails to an islet and lights the next one, strikes a crab at night and quits. A step that takes too long fails the run.

## Controls

| Action | Keyboard and mouse | Gamepad | Touch | TV remote |
| --- | --- | --- | --- | --- |
| Walk, swim or steer | WASD or arrow keys | Left stick or directional pad | Floating stick on the left | Directions |
| Look around | The mouse | Right stick | A drag beside the controls | A walk to the side turns the view |
| Jump | Space | South button | Arrow button | Select, while no prompt shows |
| Strike | Left click or F | West button | Pole button | Play and pause |
| Lift, stow, board, land or light | E or Enter | North button | Hand button | Select, while a prompt shows |
| Pause | Escape or P | Start | Pause button | Menu |

A line at the bottom names what the action button does at that moment. The view also turns by itself while nobody moves it: with a walk to the side, and behind the boat. A walk ahead or along a diagonal stays straight, and a push of the stick that is nearly straight counts as straight. The game pauses when the app leaves the foreground.

## Rules

| Part | What it does |
| --- | --- |
| Barrels | Four barrels wait at the camp, one for each beacon. The player carries one in the hands and stows up to three in the boat, and every landing brings one ashore. A barrel rolls, floats and comes back to the camp when it drifts out of the cove, or a day later when a crab buried it, where a mark over its empty place names the day. |
| Beacons | A barrel lights a beacon for the rest of the voyage. Its light covers 15 meters. |
| Day and night | A dawn of 20 seconds, a day of 150, a dusk of 22 and a night of 95. |
| Crabs | They come at night, more of them on later nights and more often with every beacon that burns. A crab lifts its claws before it strikes, which leaves the time to step back. Two strikes beat one. They stay out of the water, off the dock and out of the light, and dig themselves in at dawn. When the player runs into the light, one crab a night goes for the nearest barrel that lies loose outside of it and drags it under the sand, where it stays until the dawn after the next, unless the player beats the crab first. |
| Hearts | Each hit takes one of five hearts, and a quiet while gives one back. A player without hearts wakes up at the camp on the next morning, and the lit beacons keep burning. |

## How it is built

| Part | Where | What it shows |
| --- | --- | --- |
| Ground | `source/world/shape.lua`, `source/world/island.lua` | One function gives the height of every point. The terrain, its paint, its grass, the plants and the navigation mesh all read it. |
| Sea | `source/world/sea.lua` | A buoyancy field with waves, and a surface that shows the same waves. The hold of the boat stays dry through an exclusion box. |
| Sky | `source/world/sky.lua`, `content/shaders/island-sky.glsl` | One sun and one moon that take turns, and a painted dome in the colors of the hour. |
| Player | `source/entities/lamplighter.lua` | A character of the physics, clips with layers over them, feet placed on slopes and a pole that follows the hand. |
| Crabs | `source/entities/crab.lua`, `source/systems/raid.lua` | A crowd on the navigation mesh, which leaves out the water. |
| Boat | `source/entities/boat.lua` | A body of several boxes with an engine and a rudder. |
| Camera | `source/systems/view.lua` | A follow control whose arm stops at walls, at the ground and at the sea. |
| Screens | `source/scenes/`, `source/ui/` | One scene owns the cove and shows the title, the voyage and the ending over it, so a new voyage loads nothing. |

The setting Picture has two values. The value Rich draws at the full resolution with three shadow cascades, ambient occlusion and bloom. The value Fast draws at three quarters of the resolution, with two cascades whose shadows keep an edge of one width, a ground that repeats its tiles, fewer tufts of grass and a coarser sea. Phones, tablets, televisions and browsers start with Fast, and computers with Rich.

## Art

The game takes the family style of [Haylen Island](../tiny-island/README.md#art) into 3D. No file is painted by hand: scripts write the models and the sounds, code draws the textures of the ground, and the icons are SVG.

| Part | Rule |
| --- | --- |
| Look | Chunky, rounded and cute shapes at their real size in meters, with soft bevels and few details that read from far away. |
| Color | Vertex colors in clean flat areas, lighter at the top and darker at the bottom, as if the light came from above. No noise and no photographic texture. |
| Palette | Grass `#7BC74D`, sand `#F3D58D`, water `#2FB3C4`, warm wood browns, stone in cool violet gray and red crabs. The flame yellow `#FFC93C` belongs to what the player uses: the oil, the lanterns and the fires. |
| Outline | The models have none. The interface keeps the dark navy `#1E1B33` around every icon, letter and button. |
| Light | A warm sun and a cool sky by day, orange and violet at dawn and dusk, and blue moonlight at night, in which only the fires and the lanterns are warm. |
| Characters | The head is about 40 percent of the height. The lamplighter is 1.48 meters tall and a crab 1.4 meters wide. |
| Interface | Indigo panels `#2F3352`, royal blue `#2F86F6` primary buttons, red `#F0473E` destructive buttons, white text and a yellow `#FFC93C` focus ring. Icons are 64 units wide with an outline of 4. |

| Model | Size | Triangles |
| --- | --- | --- |
| Lamplighter | 1.48 m tall | 11,552 |
| Crab | 1.4 m wide | 10,224 |
| Boat | 3.8 m long | 11,360 |
| Beacon | 3.4 m to its bowl | 10,908 |
| Cottage | 3.6 m wide | 9,480 |
| Dock | 8 m long | 6,896 |
| Palm | One plant | 3,804 |
| Barrel | 0.8 m tall | 3,256 |
| Tuft of grass | One tuft | 288 |

The scripts write the same files in every run:

| Command | What it writes |
| --- | --- |
| `uv run samples/games/lantern-cove/tools/write-lamplighter.py` | The player with the skeleton and the clips. |
| `uv run samples/games/lantern-cove/tools/write-crab.py` | The crab with the skeleton and the clips. |
| `uv run samples/games/lantern-cove/tools/write-props.py` | Everything that stands or floats in the cove. |
| `uv run --with numpy --with soundfile samples/games/lantern-cove/tools/write-sounds.py` | The effects, the loops, the jingles and the music. |

## Credits

The models, the icons, the sounds and the music are made for the game. The font keeps its license in `content/fonts/lilita-one-license.txt`.
