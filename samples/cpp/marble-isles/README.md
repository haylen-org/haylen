# 🔮 Haylen Marble

Haylen Marble is a small finished 3D game in C++ alone. A glass marble rolls over islands that float in the sky, across bridges, through gutters and on decks that move, past mushrooms that throw it back and fans that blow it off course. Each of the four courses ends at a gate of light.

The game uses only the public C++ API of the engine and runs no Lua, so its package holds `haylen.json` and `content/`. It doubles as a worked example of 3D in C++: scenes, a world of physics and one of rendering, surface shaders, a sky shader, particles, a camera that keeps out of walls, menus on the navigation of the UI, saved progress, sounds and plugins of the app.

## Run

The commands run from the root of the repository:

| Where | Command |
| --- | --- |
| This machine, `macos`, `windows` or `linux` | `haylen app run samples/cpp/marble-isles` |
| iPhone and iPad simulator | `haylen app run samples/cpp/marble-isles --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/cpp/marble-isles --target tvos-simulator` |
| Android device or emulator | `haylen app run samples/cpp/marble-isles --target android --device <serial>` |
| Browser | `haylen app run samples/cpp/marble-isles --target web` |

These launch arguments open a run at one moment, for a capture or a UI test:

| Argument | What it does |
| --- | --- |
| `--course <name>` | Starts a run on `meadow`, `ridge`, `garden` or `frost` without the menu, also on a course that is still closed. |
| `--checkpoint <number>` | Starts that run at one of its checkpoints, counted from 1. Such a run earns no stars and no best time. |

## Controls

| Action | Keyboard | Mouse | Gamepad | Touch | TV remote |
| --- | --- | --- | --- | --- | --- |
| Roll | WASD or arrow keys | Hold the left button and move | Left stick or directional pad | Floating stick on the left | Directions |
| Hop | Space or Enter | Right button | South button or right trigger | Hop button | Select |
| Look to the side | None | None | Right stick | None | None |
| Pause | Escape or P | Pause button | Start or east button | Pause button | Play and pause or back |

The camera turns to where the way leads by itself, so one stick is enough. The clock starts as the marble does.

## Rules

| Part | What it does |
| --- | --- |
| Stars | A finished course earns one star, every coin of it a second one and a run under its time a third one. Stars stay, so they may come from different runs. |
| Courses | A course opens once the one before it was finished. |
| Checkpoints | A flag rises as the marble passes. A marble that falls comes back there while the clock runs on, and a pause during the fall brings it back at once, so the pause always shows the course. |
| Decks | They wait at each island long enough to roll on and off. |
| Mushrooms | They throw the marble back, whatever its speed. |
| Fans | They blow in gusts of 2.4 seconds with a calm of 1.8 seconds between them. |
| Ice | The marble slides on it more than it rolls. |

## How it is built

| Part | Where | What it shows |
| --- | --- | --- |
| The app | `src/app/MarbleApp.cpp` | `Application::create`, the plugins of the app, the actions and the theme. |
| Services of the app | `src/app/Progress.cpp`, `src/app/Sounds.cpp` | Plugins that every scene finds with `Engine::getService`, one over the preferences and one over the mixer. |
| The loads | `content/preload.json`, `PlayScene::load`, `MenuScene::load` | Groups of assets that a scene loads in the background before it enters, while the white of the transition covers the screen. The menu asks only for its own sounds, and the music streams from its file. |
| The courses | `src/course/Courses.cpp` | A type of asset of the app. A worker reads the JSON of a course through `core::JsonReader`, whose errors name the key, and builds the shapes that the marble touches. |
| The world | `src/world/CourseWorld.cpp`, `src/world/Stage.cpp` | A world of nodes with its render world and its physics world, moved in fixed steps and drawn between them. |
| The marble | `src/world/Marble.cpp` | Steering spins the ball, and the friction of the ground turns the spin into speed. |
| What moves by itself | `src/world/MovingDeck.cpp`, `Bumper.cpp`, `Fan.cpp`, `Windmill.cpp` | One small class for each, behind the interface `Fixture`: a kinematic body, a contact, a force field and a part of a model that turns. |
| Many things in one draw | `src/world/Scenery.cpp`, `Clouds.cpp`, `Coins.cpp` | Batches of copies for the plants, the clouds and the coins. |
| The camera | `src/play/ChaseCamera.cpp` | A follow control whose arm feels its way with a shape cast. |
| The run | `src/scenes/PlayScene.cpp`, `src/play/Run.cpp` | The scene that hears what happened in the world and turns it into sounds, news and the result. |
| The menus | `src/scenes/MenuScene.cpp`, `src/ui/` | Pages on a navigation stack and in dialogs, over a course that the camera flies along. |

The shaders of `content/shaders/` paint what no texture holds:

| Shader | What it paints |
| --- | --- |
| `ground.glsl` | The turf, the path and the layers under them. A small picture says how far each point lies from the path, so an island of a few hundred triangles has a path with a sharp edge. |
| `marble.glsl` | The ribbons inside the glass. The view bends into the ball and marches through them. |
| `isles-sky.glsl` | The sky, the banks of clouds on the horizon and the sea of clouds below. |
| `plant.glsl` | The trees and the grass in the wind. |
| `portal.glsl` | The light in the gate. |

## Art

The sample takes the family style of [Haylen Island](../../games/tiny-island/README.md#art) into 3D.

| Part | Rule |
| --- | --- |
| Look | Toys at their real size in meters: rounded shapes with soft bevels and few details that read from far away. The marble is 90 centimeters wide, so a tree is as tall as five of them. |
| Color | Clean flat areas, light on top and dark below. No noise and no photographic texture. |
| Places | Meadow Isles is a fresh morning in green, Windy Ridge a golden afternoon, Toadstool Garden a pink dusk over teal grass and Frost Crown a moonlit night of snow and ice. |
| Signals | Gold is what the marble takes, blue what it rides or rolls through and red what throws it or marks a passed checkpoint. |
| Interface | Indigo panels `#2F3352`, royal blue `#2F86F6` primary buttons, white letters and a yellow `#FFC93C` focus ring, with the navy outline `#1E1B33` of the family. |

Every model is low-poly by design and has a budget of triangles in its script, which stops at a model over it. The look comes from the outline, the colors that run over a shape and the normals that lean toward its edges, so the light rounds a corner that costs nothing.

| Model | Triangles at most |
| --- | --- |
| Marble | 1,000 |
| Island | 800 |
| Bridge, or 14 meters of a gutter | 400 |
| Cottage, windmill, balloon and gate | 300 |
| Tree | 250 |
| Conifer and the mushroom that throws the marble | 220 |
| Cloud and mushrooms | 210 |
| Bush | 160 |
| Rock and flowers | 130 |
| Coin | 60 |
| Tuft of grass | 24 |

A whole course with everything on it and its shadows stays under 130,000 triangles. The build adds a coarser level of detail to the models of `content/models/still/` through the `models` section of `haylen.json`. It leaves the surfaces that the marble touches, the files `content/courses/*-solid.glb`, as they are, so the marble rolls on their finest shape alone.

Scripts write everything but the paintings, and the same run always writes the same files:

| Command | What it writes |
| --- | --- |
| `uv run samples/cpp/marble-isles/tools/write-courses.py` | The courses from the plans of `tools/course_plans.py`: the model, the surfaces that the marble touches and the data of each one. |
| `uv run samples/cpp/marble-isles/tools/write-props.py` | The models of the plants, the buildings and everything that the marble meets. |
| `uv run samples/cpp/marble-isles/tools/write-particles.py` | The pictures of the particles. |
| `uv run --with numpy --with soundfile samples/cpp/marble-isles/tools/write-sounds.py` | The sounds and the music. |
| `uv run samples/cpp/marble-isles/tools/pack-art.py <folder of the paintings>` | The logo and the icons, cut from the paintings of the `codex` command line. |

## Credits

The models, the pictures, the sounds and the music are made for the game. The font keeps its license in `content/fonts/lilita-one-license.txt`.
