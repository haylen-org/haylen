# ⚡ Haylen Bolts

Haylen Bolts is a complete open world game in 3D, in Lua on top of Haylen. A storm drove the service robots of a small seaside city wild. The player is the mechanic of the city, with a yellow van and four weapons that no robot likes. In each of the four districts somebody needs help, and every finished task lets the player repair one relay. The fourth relay ends the storm.

The game uses only the public Lua API, so it doubles as a worked example of an open world: districts that load while the player drives, cars with an engine and springs, traffic with lights, people and robots on one navigation mesh, robots that see and hear, a cycle of day and weather, missions, a map and a saved game.

## Run

The commands run from the root of the repository:

| Where | Command |
| --- | --- |
| Desktop player with hot reload | `haylen app run samples/games/bolt-city` |
| macOS app | `haylen app run samples/games/bolt-city --target macos` |
| Mac Catalyst | `haylen app run samples/games/bolt-city --target catalyst` |
| iPhone and iPad simulator | `haylen app run samples/games/bolt-city --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/games/bolt-city --target tvos-simulator` |
| Android device or emulator | `haylen app run samples/games/bolt-city --target android --device <serial>` |
| Browser | `haylen app run samples/games/bolt-city --target web` |

These launch arguments open a game at one moment, for a capture or a UI test:

| Argument | What it does |
| --- | --- |
| `--play` | Starts the game without the title. |
| `--hour <hour>` | Starts it at an hour from 0 up to 24, such as `21.5`. |
| `--storm` | Starts it in a full storm. |
| `--place <place>` | Starts a new game at the `kiosk`, in the `harbor`, on the `quay`, `downtown`, in the `park`, on the `hill` toward the city or on the `coast`, the same hill toward the sea. |
| `--drive` | Starts a new game at the wheel of the van, beside the kiosk. |

On the headless player the game plays itself. The file `source/tour.lua` drives the actions of the player: it talks to the baker, delivers four parcels with the van in the traffic, repairs the relay, checks the saved game, uses each weapon on a robot and quits. A step that takes too long fails the run.

## Controls

| Action | Keyboard and mouse | Gamepad | Touch | TV remote |
| --- | --- | --- | --- | --- |
| Walk, swim or steer | WASD or arrow keys | Left stick or directional pad | Floating stick on the left | Directions |
| Look around | The mouse | Right stick | A drag beside the controls | A walk to the side turns the view |
| Sprint | Left Shift | Left stick button | None | None |
| Jump | Space | South button | Arrow button | Select, while no prompt shows |
| Use the weapon, or hold for a charged bolt or a longer breath of frost | Left click or F | Right trigger or right bumper | Bolt button | Play and pause |
| Change the weapon | 1 to 4, Q for the next one and Z for the one before | Left bumper | Weapon button | From the pause menu |
| Aim | Right click | Left trigger | The weapon aims with each shot | The weapon aims with each shot |
| Gas and brake | W and S | Right trigger or south button, and left trigger | Two pedals | Select or up, and down |
| Hand brake | Space | Right bumper | Small button above the pedals | Play and pause, while the car drives |
| Talk, repair, get in or get out | E, or Enter on foot | North button | Hand button | Select, while a prompt shows, and play and pause to get out of a car that stands |
| Horn | H | Right stick button | None | None |
| Map | M | Back | From the pause menu | From the pause menu |
| Pause | Escape or P | Start | Pause button | Menu |

A line at the bottom names what the action button does at that moment. The game pauses when the app leaves the foreground.

## Rules

| Part | What it does |
| --- | --- |
| Old town | The baker needs four parcels at their doors within 110 seconds. |
| Harbor | Six robots hold the square. |
| Downtown | A robot stole a truck. Three hits of bolts or bumpers within 170 seconds stop it. |
| Park | Eight robots come to the relay on the hill, in a storm. |
| Relays | A finished task opens the relay of its district. Holding the action for five seconds repairs it, and the robots of the district leave for good. |
| Aiming | With a finger, a gamepad or a remote the crosshair moves to the target that the game helps to aim at. |
| Bolt launcher | A quick bolt hits at once and costs one of ten charges. A charged bolt costs four, flies and bursts, throws what is loose and breaks crates. |
| Bubble horn | A bubble lifts the first robot it meets into the air for six seconds, helpless until the bubble pops and it falls. It carries loose things up too. The horn holds five bubbles. |
| Frost blower | A cold breath for as long as the trigger is held, up to four seconds. A robot that stands in it for a second or so turns to ice for five, and the next hit on it counts three times. |
| Firework tube | A rocket finds its way to the robot or the stolen truck nearest to the line of the shot and bursts into stars. The tube holds three. |
| Ammunition | Every weapon fills again by itself after a short rest, the stronger the slower. The bar under each weapon shows what is left. |
| Robots | The sweeper is slow and close to the ground, the lifter strong and tough, and the courier fast and a coward. They look into noises and chase whom they see. The sign of a chase stays at the edge of the picture, and a robot that comes near outside of it waits once, for up to 2.5 seconds, to be seen before it strikes. |
| Hearts | The blow of a robot takes one of five hearts and throws the mechanic back, that of a lifter the farthest. The mechanic glows red and takes no other blow for 2.2 seconds after one. A quiet while gives one back. A mechanic without hearts wakes up at the kiosk of the district, and the task starts again. |
| Cars | The van, two small cars and a truck wait at the curb. A car that falls into the sea comes back to its place. |
| Day and weather | A day lasts twelve minutes. Showers come and go, weaker with every relay that works. |
| Saved game | The game saves itself at each step of the story, every 45 seconds and with the pause menu: the story, the place, the cars, the hour, the robots that the player beat and what the player moved in the districts. |

## How it is built

| Part | Where | What it shows |
| --- | --- | --- |
| Plan of the city | `tools/city_plan.py`, `content/data/city.json` | One plan with one seed places every street, building and tree. The script writes the districts, their skylines, the lanes, the sidewalks and the picture of the map from it, so they always agree. |
| Districts | `source/world/districts.lua` | Four cells of the world cells of `haylen.nodes3d`. A district loads as the player comes near, shows a light skyline from afar and keeps what the player moved. |
| Paths | `source/systems/paths.lua` | One navigation mesh of the whole city, baked from the plan as the game loads, where walkers keep off the lanes of the cars. |
| Cars | `source/entities/car.lua` | A vehicle of the physics with springs, an engine and skid marks, whose wheels turn as the physics has them. |
| Traffic | `source/entities/driver.lua`, `source/systems/traffic.lua` | Cars that follow the lanes, wait at red lights and brake for what stands before them. One that waits for long goes back a little and drives around a car left on the lane. |
| Robots | `source/entities/robot.lua` | A behavior tree over sight and hearing. |
| Sky | `content/shaders/city-sky.glsl`, `source/world/sky.lua` | A sky shader that paints the gradient, the sun, the moon, the stars and the clouds, with the colors of the hour and the storm. The cars and the sea reflect it. |
| Air | `source/world/sky.lua`, `source/world/rain.lua`, `content/shaders/rain.glsl` | The haze is the fog of the world, which thickens in a storm and which each surface works out by itself, so the city draws once. The far rain falls on three rings of wall around the eye, which houses, trees and the ground hide as they hide everything else. The drops close to the eye are particles. |
| Weapons | `source/weapons/`, `source/systems/arsenal.lua` | One base for ammunition and bodies in the air, and four weapons over it: rays and marks on the walls, bodies whose gravity turns around in a bubble, a cone of cold and a rocket that steers. |
| Camera | `source/systems/view.lua` | A follow control on foot, over the shoulder and behind a car, whose arm stops at walls and at the sea. As it moves over the shoulder it turns, so what stood in the middle of the picture stays there, free beside the mechanic. |
| Trees | `source/world/crowns.lua` | Crowns with the alpha mode `hashed` that thin out while they stand between the camera and the player and leave the picture while the camera is in or right before them. |
| Map | `source/ui/chart.lua` | One picture for the round map and the full one. |
| Screens | `source/scenes/`, `source/ui/` | One scene owns the city and shows the title, the game and the ending over it. |

The setting Picture has two values. The value Rich draws at the full resolution with three shadow cascades, ambient occlusion and bloom, 22 street lamps, 14 cars and 26 people. The value Fast draws at three quarters of the resolution with two cascades, 8 lamps, 8 cars and 14 people. Phones, tablets, televisions and browsers start with Fast, and computers with Rich.

The goal is 60 frames per second on foot and at the wheel with the picture that each device starts with, and no frame over 33 milliseconds while a district loads.

## Art

The game takes the family style of [Haylen Island](../tiny-island/README.md#art) into 3D. No file is painted by hand: scripts write the models, the city, the map and the sounds, code draws the textures of the particles and the marks, and the icons are SVG.

| Part | Rule |
| --- | --- |
| Look | Chunky, rounded and cute shapes at their real size in meters, with soft bevels and few details that read from far away. |
| Color | Vertex colors in clean flat areas, lighter at the top and darker at the bottom. No noise and no photographic texture. |
| Palette | Cream, coral, peach, mint and sky blue walls, navy iron, warm wood and sea teal. The yellow `#FFC93C` belongs to the mechanic: the van, the marks and the lights of a goal. Turquoise `#5BE7D8` is the energy of the bolts and of a relay that works, pink `#FF9FD6` the soap of the bubbles, ice blue `#A8E4FF` the frost and coral with gold the fireworks. |
| Districts | The old town has terraces, awnings and a clock tower. The harbor has brick, containers and cranes. Downtown has towers and a cinema. The park has hills, a pond and a greenhouse. |
| Outline | The models have none. The interface keeps the dark navy `#1E1B33` around every icon, letter and button. |
| Light | A warm sun and a cool sky by day, orange and violet at dawn and dusk, blue moonlight with warm windows and lamps at night, and a gray green storm with white lightning. |
| Characters | The head is about 40 percent of the height. The mechanic is 1.44 meters tall. The robots have one round eye whose light tells their mood from afar: sky blue on patrol, yellow as they search, red in a chase and violet as they flee. |
| Interface | Indigo panels `#2F3352`, royal blue `#2F86F6` primary buttons, red `#F0473E` destructive buttons, white text and a yellow `#FFC93C` focus ring. Icons are 64 units wide with an outline of 4. |

| Model | Size | Triangles |
| --- | --- | --- |
| Mechanic | 1.44 m tall | 18,632 |
| Lifter | 2.1 m tall | 21,480 |
| Courier | 1.45 m tall | 11,196 |
| Sweeper | 1.1 m wide | 5,516 |
| Van | 4.3 m long | 30,784 |
| Terrace | 20 m wide | 17,844 |
| Tower | 47 m tall | 12,292 |
| Relay | 15 m tall | 4,680 |
| Ground of a district | 304 to 322 m wide | 10,822 to 14,844 |
| Skyline of a district | 300 to 318 m wide | 8,436 to 15,310 |

The scripts write the same files in every run:

| Command | What it writes |
| --- | --- |
| `uv run samples/games/bolt-city/tools/write-mechanic.py` | The mechanic with the skeleton and the clips. |
| `uv run samples/games/bolt-city/tools/write-residents.py` | The people with their clips. |
| `uv run samples/games/bolt-city/tools/write-robots.py` | The three robots with their clips. |
| `uv run samples/games/bolt-city/tools/write-cars.py` | The van, the small car and the truck. |
| `uv run samples/games/bolt-city/tools/write-buildings.py` | The buildings and the relay. |
| `uv run samples/games/bolt-city/tools/write-props.py` | What stands on the streets, the weapons and the parts of the robots. |
| `uv run samples/games/bolt-city/tools/write-city.py` | The districts, the skylines, the prefabs, the data of the game and the picture of the map. |
| `uv run --with numpy --with soundfile samples/games/bolt-city/tools/write-sounds.py` | The effects, the loops, the jingles and the music. |

## Credits

The models, the icons, the sounds and the music are made for the game. The font keeps its license in `content/fonts/lilita-one-license.txt`.
