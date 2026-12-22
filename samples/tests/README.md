# 🧪 Haylen Tests

Haylen Tests is the test project of the engine: one app with a test of every engine feature, from sprites to native plugins, grouped in categories. Every test has a code, such as `PHY-004`, which the menu, the header of the test and every log line of the test show, so a failing test is reported by its code. Codes never change and are never reused, and a new test takes the next number of its category.

## Running

- Desktop: `haylen app run samples/tests` runs the project in the player of the desktop SDK with hot reload, once `haylen sdk build --target player` built that SDK.
- A target: `haylen app run samples/tests --target ios-simulator`, and the same with `tvos-simulator`, `android`, `web`, `macos`, `windows` or `linux`, once `haylen sdk build --target <target>` built the SDK of the target.
- Automatic: the headless player of the desktop SDK runs every test that the headless platform supports, one after the other for 2 seconds each, lists the tests that raised an error, failed a check of their results or whose scene failed to load, and exits with the status 1 when any test failed. The command `app build --target player` builds the native libraries and the engine part of the plugins of the project, which the headless player takes with `--native` and `--plugins` from the `auxiliary` of the product in the result:

```sh
haylen --json app build samples/tests --target player > build/test-project.json
"$sdk/bin/haylen-headless" --native "$native" --plugins "$plugins" "$package" --frames 60000
```

- Shards: the variable `HAYLEN_TESTS_SHARD` of the headless player names one part of the automatic run, such as `2/4`, so several machines run the project side by side, as the jobs `test-project` of the workflow `desktop-devices.yml` do. Whole categories go to the shards, the category with the most tests first, each to the shard with the fewest tests so far, so the shards take about the same time and together run every test once:

```sh
HAYLEN_TESTS_SHARD=2/4 "$sdk/bin/haylen-headless" --native "$native" --plugins "$plugins" "$package" --frames 60000
```

- UI tests: `haylen app test samples/tests --target ios-simulator --device "iPad Pro 13-inch (M5)"` taps a category of the menu, and on an iPad tiles the window to each half, resizes it there and resizes it in Stage Manager, checking at each size that the framebuffer follows the window. The same command with `--target visionos-simulator` taps the menu with a look and a pinch. The tests of the plugins answer the prompts, tap the notifications, press the remote and the back button and read the checks of PLG-008, PLG-009, PLG-015, PLG-016, PLG-017, PLG-019, PLG-023, PLG-024, PLG-025 and PLG-030 on the simulators, on the devices of `--target ios`, `tvos` and `android`, and on the phones of AWS Device Farm with `--device-farm`, as [the UI tests](../../docs/tools/testing.md#the-ui-tests) describe. On the Android emulator, the test of GUI-040 sets the font scale of the system and compares the sizes that the labels of the test draw at with the sizes that the system gives text of each size. On the iOS simulator, it sets the content size category of the system from the smallest to the largest size of accessibility and compares the same sizes with the sizes that `UIFontMetrics` gives text of each size in the text style of its family. The accessibility tree holds only the cards of checks that show, so on a small screen, such as a phone held in landscape, the Android tests drag the list of checks toward each end until the check they read shows, as a person does.
- Automatic in a window: the launch argument `--run-all` starts the same run in the window of any platform without a person, such as a machine of the cloud, and quits once every test ran, with the status 1 when any test failed, which the desktop player exits with. So `haylen --dev samples/tests --graphics-api vulkan -- --run-all` runs every test that the platform supports on one graphics API.
- One test: the launch arguments `--test <code>` open the test with that code over its list, such as `haylen --dev samples/tests -- --test PLG-016`, which the UI tests use to start on the test they check. A test opened this way is not the one that `Continue with` offers next time, since no person picked it. A code of no test stops the project with the code.
- One dimension: the launch arguments `--dimension <filter>`, with the filter `all`, `2d` or `3d`, open the menu with that filter picked, such as `haylen --dev samples/tests -- --dimension 3d`, and the page of the web takes them as `?argument=--dimension&argument=3d`, the way it takes `--test <code>`. With `--run-all`, and on the headless player, the automatic run takes only the tests of the filter, so `haylen-headless samples/tests -- --dimension 3d` runs the tests of 3D alone. A name of no filter stops the project with the name, and so does a test of `--test` that the filter hides.
- Sections: the launch arguments `--section <id>`, one pair for each section, make the automatic run take only the tests of those sections, with the ids `graphics-2d`, `graphics-3d`, `gameplay-2d`, `gameplay-3d`, `2d-and-3d`, `interface`, `system` and `stress` of the sections of the menu. So `haylen samples/tests --graphics-api metal -- --run-all --section graphics-2d --section graphics-3d` runs the tests of graphics on Metal, as the job `macos-gpu` of the workflow `desktop-devices.yml` does with the sections of graphics and of 3D. An id of no section stops the project with the id, and so does a test of `--test` outside the sections.

## Using the project

The menu lists the categories by section with their prefixes and the number of their tests. The sections read the dimensions apart: Graphics 2D, Graphics 3D, Gameplay 2D, Gameplay 3D, 2D and 3D for the tests that mix both renderers, Interface, System and Stress. The filter at the top of the menu, a segmented control with All, 2D and 3D, shows only the categories that hold tests of the dimension it picks and, in each category, only those tests, and the search, `Continue with` and `Run all` take only those tests too. A test of both dimensions shows under 2D and under 3D. The filter moves with left and right on the keyboard, a gamepad and a TV remote, and with a click or a tap, and it stays picked while the project runs. Every test of 3D carries the mark `3D` in the row of its list and in its header, every test of both dimensions the mark `2D and 3D`, and a test of 2D carries the mark `2D` only in a category that also holds tests of 3D, so no list leaves a dimension to be guessed from a missing mark. The search field finds tests by code or title, and Enter in it opens the first match. `Continue with` opens the test opened last, which the project remembers between launches in the preference `tests.last`, `Run all` runs every test of the platform one after the other with the screen kept on and lists the failures with their codes, and `Quit` closes the project where `haylen.canQuit()` says that quitting closes the app.

- Mouse, touch, keyboard, gamepads and TV remotes reach every screen. A test goes back to its list with Escape, the east gamepad button, the Menu button of a TV remote, the back button of Android or the Back button in the safe area, and the list goes back to the menu the same way.
- A test that reads the keyboard, gamepads or remotes as game input gives its play area the first focus, so the arrows, WASD, the d-pad, the sticks, Space and Enter move the game while the controls of the test stay out of the way. Tab walks the controls and the play area, and the View button of gamepads, the pause key and the Play/Pause button of TV remotes move the focus between the play area and the controls. A click or a tap on a control gives it the focus, and one on the play area gives the focus back to the game.
- A test that a platform cannot run opens a page with the exact reason instead of the test, the platforms where it runs and its code, and the list marks it. The page reads the code from the `code` of the class of the test, which the frame of the test also shows when the test passes no other, and the automatic run fails a test that some platform cannot run and that keeps no code on its class.
- Every test shows, in a card under its play area or its content, a few lines of the Lua that does what it shows, with the real calls and options of the API, in the monospace font with the colors of the theme for keywords, strings, numbers, comments and the functions it calls. The card keeps the height of six lines in every test and scrolls longer code, and a line of code that wraps never breaks inside a string and continues indented under its start.
- The region of a test, its play area or its content, fills the room between the header and the code card, so nothing of a test runs under the card. Content taller than the region scrolls in it, while content that scrolls by itself, such as a collection of a hundred thousand rows, fills the region with `fixed = true`, the touch controls of a test anchor to the corners of its play area with `anchorTo = 'parent'` and show only where touch is the input, but in the tests of the touch controls themselves, and a GUI that a test mounts on its own stays inside the region with `Test:keepInRegion`. The text size of the system grows the text of the frame around the region, the header, the code card, the status line and the hints, by at most one and a half times, as the bars of the apps of a system stop growing at the largest sizes, so the region keeps its room on a phone held in landscape while the test inside it grows its text fully.
- The panel of controls stretches its controls to its width and scrolls when they do not fit, the status line takes no room while it is empty and always shows the last status, and the footer shows the hint of the test with the keys that move around the frame. The status shows live values a few times per second, and at once after the player changes or clicks a control or the test changes a control with `set`, so it never disagrees with the control beside it.
- The screen behind the frame takes the theme color `background`, and so do the rounded corners of the play area, so a test that switches to a light theme gets a light page with matching corners.
- The pointer of `harness/pointer.lua` draws its ring only once the player moves it or presses with it, so the ring never covers what a test shows where the pointer starts.
- An error in a test shows the error screen of the engine. `Back to the app` on it, or Escape, the east button and the back button, returns to the list of the test without restarting the project, and the log keeps the error with the code of the test.

## The 3D stage

Every test of 3D whose subject is an object or an effect seen on a ground shows it on one shared stage, `harness/stage3d.lua`, so the scenes of every category look and move the same way. A test whose subject is the world itself, such as the sea of `G3D-027`, the meadow of `G3D-028` or the terrain of `G3D-030`, builds its own world in the same art style instead, and its manifest marks it with `world = true`.

- **The look.** The subject stands on a plinth whose top lies at height 0, with a line every meter and a darker line every 5 meters, drawn by the surface shader `content/shaders/stage-ground.glsl`, in front of a studio backdrop that darkens from top to bottom, which each camera of the stage paints as the background image of its view, so glows, trails and flares add their light over it as they do over the world. One sun lights it from the front left of the starting camera and casts its shadows to the right and away from the camera, a neutral sky over a warm ground fills the shadows, and ambient occlusion darkens where things touch. The camera tone maps with the neutral curve. The table `Stage3D.palette` gives the materials of every scene, such as `body`, `scenery`, `accent`, `glass` and `wood`, so a color means the same in every test and in the legend.
- **The framing.** A test names the box of its subject with `look`, and the stage frames it whole in the part of the view that the overlays of the test leave free, filling 65 to 85 percent of that part, so the subject fills most of the view and the plinth is the ground under it. The camera orbits around the subject and frames it again with F, a press of the right stick or a double tap on empty space. While the automatic run plays a test, the stage checks the framing and writes the result `stageFraming`, so a run fails a test whose subject leaves the view or sits under an overlay.
- **Labels and the legend.** A label names a part of the scene, a node or a handle beside it, joined to it by a leader line. Every label of a 3D test goes through one layout, `harness/labels3d.lua`: in each frame the labels of a pane take, one after the other, the place with the shortest leader around what they name, on their own side first, then the other sides, farther out and stacked along a side, inside the free part of the view and clear of every other label and of every point that another label names, and a label keeps its place while it stays clear, so it never jumps while the camera turns. So a label never covers what it names or another label, on a wide window and on the short view of a phone alike. While the automatic run plays a test, the stage writes the result `stageLabels`, which fails when a label finds no clear place. What a test says about many parts goes into the legend, a band over the view with a swatch of each color that the scene uses. Panes that compare settings side by side carry their titles in the same band.
- **The handles.** A handle is a small marker that glows in its color and keeps its size on the screen at any distance, with a thin dark outline that sets it apart from what lies behind it and shows it through what hides it, a line down to the ground under it and its name in a label beside it. A press on a marker, or the stepper `Move`, C and the shoulder buttons, selects the handle, which shows a bright outline and the move gizmo of the engine while it is selected, and a tap on empty space lets it go. The arrows and squares of the gizmo drag the handle along the axes of the world, `x` and `z` for a handle on the ground and every axis for a handle on a wall, while the marker itself drags it freely across its ground or wall. While the gizmo shows, the name of the handle moves to the side of the marker that the arrows reach least, clear of every arrow, and the automatic run fails a test whose name covers an arrow.
- **The mouse and touch.** A press on a handle selects and drags it, a press elsewhere turns the camera, a right or middle drag and a drag of two fingers move it, the wheel and a pinch move it closer, and a tap acts where it lands.
- **Keyboard, gamepads and TV remotes.** The arrows, WASD, the left stick, the directional pad and the swipes of a remote move what the stepper `Move` picks: the aim cursor, the camera or a handle. The right stick turns the camera, Z and X and the triggers move it closer, C and the shoulder buttons pick the next handle, and Space, Enter, the south button and select act at the aim cursor, a ring that shows only while the last device is a keyboard, a gamepad or a remote.
- **Back.** Back, Escape, the east button of a gamepad and the menu button of a remote first let go of what the person drags, grabs or holds on the stage, then of the selected handle, and leave the test only when nothing is held or selected.
- **The tour of the handles.** While the automatic run plays a test, the stage presses every handle and drags it with the path of a press, then moves it with the path of the stick, and writes for each handle the result `stageTour-<id>`, which fails when the press does not take the handle, the drag does not move it, or the drag and the stick hand it a point that is not finite or lies outside its box. The press must also select the handle. Then the stage drags an arrow of the gizmo of the handle toward the middle of its box, pressing the arrow at the first point along it that the marker of no other handle covers, since a press on a marker takes its handle, and writes the result `stageArrow-<id>`, which fails when the press does not take the arrow or the drag moves the handle off its axis. Before that press, the result `stageArrowBesideMarker-<id>` lays the gizmo for one press where the marker of another handle covers the first point of the arrow and fails when the press of the run does not take the arrow there. The drag of the last handle ends with Back, and the result `stageBack-<id>` fails when Back leaves the test with the handle still held, then one more Back must let go of the selection and keep the test, which the result `stageDeselect` checks. The run keeps a test past its seconds until the tour took every handle and the test played the steps of its own that its hook `hasPendingSteps` reports, such as the vehicle of `P3D-005` that drives to the far end and back by itself, and fails a test whose tour or steps do not end within 20 seconds.
- **Cameras of a test.** A test whose idea is a camera of its own, such as the controls of `G3D-023`, the split screen of `G3D-037` or the group camera of `G3D-039`, shows the world of the stage through cameras that `OrbitView.newEye` makes with the field of view, the exposure, the tone mapping and the ambient occlusion of the stage, each with the backdrop behind its world, in its hook `drawViews`. Several panes take the layout that shows the subject largest, side by side, one above the other or, for four panes, two rows of two, as the four filters of `G3D-033` do.
- **Names that belong to the stage.** The devices live in objects that the test holds, `orbit` and `input`, so a test names its own methods and fields freely, apart from the methods that `Stage3D.owned` and `PhysicsView3D.owned` list and the fields whose names start with `stage` or `subject`. A test that defines one of those methods stops as it starts with a sentence that names the method.
- **Bodies.** The physics tests show every collision shape with the mesh of its exact geometry through `harness/shape-mesh.lua`, so a capsule shows its round ends and a hull its faces. The floor of each world shows in the `ground` material with the grid of the plinth, so the bodies stand on the lit ground of the stage, while its walls, ramps and steps take `scenery`. A press on a body grabs it and carries it on the plane through the grab point that faces the camera, and the action throws a ball along the arc that lands on the point under the aim.

## Layout

| Path | Contents |
| --- | --- |
| `haylen.json` | The project in landscape at a design size of 1920 by 1080, the autoload of the Events tests, the native test libraries and the plugins the tests use. |
| `source/main.lua` | Loads the catalog, makes the app recoverable, picks the filter that the launch arguments `--dimension <filter>` name and opens the menu, or the test that the launch arguments `--test <code>` name, or starts the automatic run on the headless platform and with the launch argument `--run-all`, over the sections that the launch arguments `--section <id>` name. |
| `source/harness/` | What every test shares: the catalog of the manifests, the menu, the test list, the base class `Test` with its frame and play area, the unsupported page, the automatic run with its shards, rows of checks, a log of lines, a pointer for every device and the way between the screens. |
| `source/categories/<category>/` | One folder per category with `manifest.lua`, one file per test and the modules its tests share. |
| `content/<category>/` | The assets of each category, with the open-license fonts that several categories share in `content/text/fonts/`, each next to its license. |
| `plugins/` | `native-demo`, the plugin that exercises every capability of native plugins, `native-base`, the plugin that `native-demo` depends on, `platform-handlers` with the platform handlers of the Native tests, and `native-test`, which answers the test library in the browser and holds the CMake project of that library in `native/`. |
| `ui-tests/apple/`, `ui-tests/android/` | The UI tests of the menu, of typing with the software keyboard of the iPhone and the iPad, with the keyboard of Android and with the keyboard of the Apple TV, of the sizes of the windows of iPadOS, of the 3D view of P3D-004 that comes back from the background after the device turned, of the Android activity that relaunches while the app starts, of the text sizes of GUI-040 against the font scale of Android and the content sizes of iOS, of the elements that screen readers read on Apple platforms, a tree asked for after the app started, frames that follow a scroll and the items of a list as its children on macOS, and of the tests of the plugins on the simulators, the emulator and the devices, which `haylen app test` runs. |
| `tools/` | The scripts that make the art and the data of the categories, each a class that runs with `uv run` from the repository and cuts and keys the paintings with the package `haylen_art` of `tools/haylen_art`: the packers of the fighter with its training dummy and of the cutout puppet with its skeleton of the Animation category, the packer of the tank and its prefab of the Nodes category, the builder of the walker sheet of the Sprites category, the packers of the icons and creatures of the Events category and of the devices and the platform of the Input category, the builder of the frames of the Nine-slice category, the packer of the props and the painter of the pixel art of the Camera category, the packer of the fantasy theme of the Interface category, the packer of the particle atlases and the writer of the effect library, the generator of the bitmap fonts of the Text category, the generators of the sounds of the Audio category and of the theme sounds of the Interface category, of the maps and tilesets of the Tiled category and of the clip of the Video category, which runs the walker over the scenery strips of the Camera category, and the joiner of the ends of a painted strip of scenery. |

A manifest returns the `prefix`, the `title` and the `description` of its category and its `tests`. Each test has a `code`, its `dimension`, a `title`, a `description` and the `module` of its file, and a test that does not run everywhere lists the `platforms` it runs on and, in `unsupported`, the reason for each other platform, from `macos`, `windows`, `linux`, `ios`, `tvos`, `android`, `web` and `headless`. The `dimension` is `2d` for a test that uses no module of 3D, `3d` for a test that uses one, such as `haylen.graphics3d`, `haylen.physics3d` or the 3D stage `harness/stage3d.lua`, and `both` for a test that draws with the 2D and the 3D renderers together. A test of 3D whose subject is the world itself, such as a sea, a meadow or a terrain, adds `world = true` and builds its own world, while every other test of 3D shows its scene on the 3D stage. The catalog checks every manifest when the project starts.

## Settings of `haylen.json`

Some settings that `haylen.json` gives the whole project change at run time, so the tests that need other values set them on entry and restore them on exit:

- The orientation tests unlock the orientation with `window.lockOrientationAsync('any')` and lock it to landscape again, and the fold test restores the fold simulation it found.
- The design resolution test changes the design size and the scaling with `viewport.setDesignSize` and `viewport.setScaling` and restores 1920 by 1080 with `expand`.
- The safe area tests simulate the safe areas of devices with `viewport.setSafeAreaSimulation` and restore the simulation they found.
- The screen reader test turns on the tree of accessible elements with `accessibility.setTreeEnabled` and restores the value it found.
- The window, lifecycle and preferences tests restore the fullscreen mode, the lifecycle options, the bus volumes, the language and the theme they change.
- The UI scale and image theme tests restore the scale of the UI and the theme they change.

No test needs a setting that only `haylen.json` can give.

## Art of the fantasy theme

The image theme of `GUI-015` in `content/interface/themes/fantasy/` is painted for the project with the `codex` command line and its `$imagegen` skill, as the project rules describe, in the style of [Haylen Island](../games/tiny-island/README.md#art), whose art is the standard of the repository. The tool `tools/interface/pack-fantasy-theme.py` packs the pieces into the atlas, writes the theme file and cuts the sheet of icons into icons of 128 pixels. Every prompt carries the key words of this guide.

| Part | Rule |
| --- | --- |
| Look | Polished casual fantasy interface in high definition, chunky cute rounded shapes and simple bold forms that read at a small size, seen straight from the front without perspective. |
| Outline | A bold clean outline of even thickness in very dark navy `#15172A` around every piece, and `#1E1B33` around the icons, with nothing outside it but transparency. |
| Shading | Soft cel shading with two tones per material and one soft glossy highlight, light from the top left, clean flat areas without noise or texture, and plain middles so every piece stretches as a nine-slice. |
| Palette | Slate indigo panels `#2F3352` with slate bevels `#3A4066`, dark navy insets `#1E2138` for fields, boxes and grooves, slate lavender `#5D6596` default buttons and tabs, royal blue `#2F86F6` primary pieces, red `#F0473E` destructive buttons, green `#4CD45A` checks, a warm yellow `#FFC93C` rim for the selection and the focus, and near white `#F2F3FF` pieces that the theme colors with `colorize`. |
| Sizes | Buttons 360 by 120 pixels, the panel 320 by 320, the title bar 480 by 112, the ribbon 720 by 140, fields 240 by 96, tabs 240 by 96, the selection plate 256 by 88, the tooltip 192 by 112, check boxes, radio marks, the knob and the close button 96 by 96, the groove 200 by 56, the fill 192 by 32, the badge 128 by 72, the scroll bar pieces 72 by 72 and icons 128 by 128. States of one piece, such as pressed, focused, checked or selected, are painted as edits of the first piece, so they keep its shape and size. |

The theme loads its pictures and surfaces with the `linear` filter, because the art is painted in high definition and the screen scales it.

## Art of the categories

The pictures of the categories are painted for the project with the `codex` command line and its `$imagegen` skill in the style of [Haylen Island](../games/tiny-island/README.md#art), whose art is the standard of the repository, as the project rules describe, a sheet of pieces at a time, then cut, scaled and placed locally. Every prompt carries the key words of this guide, and the states and frames of one piece are painted in one sheet or as edits of the first piece, so they keep its shape and size. The pictures load with the `linear` filter, because they are painted in high definition and the screen scales them.

| Part | Rule |
| --- | --- |
| Look | Polished casual fantasy in high definition, chunky cute shapes and simple bold forms that read at a small size. Characters are super deformed, with a head about 40 percent of their height, seen from the side in a slight three-quarter view and facing right. |
| Outline | A bold clean outline of even thickness in very dark navy `#1E1B33` around every character, prop and item, and `#15172A` around the interface pieces. Tiles, terrain and backdrops have none, so they join without seams. |
| Shading | Soft cel shading with two tones per material and one soft highlight, light from the top left, clean flat areas without noise or texture. |
| Palette | Bright saturated colors: fresh greens `#7BC74D`, golden sand `#F3D58D`, tropical water `#2FB3C4`, warm wood browns, royal blue `#2F86F6` and warm yellow `#FFC93C`, and near white `#F2F3FF` interface pieces that the theme colors with `colorize`. |
| Sprites | `content/sprites/`: the robot knight of 192 pixels, the bunny of 64 by 80, the rock of 96 by 64 and the tree of 128 by 192, each standing on its bottom edge and drawn at about half its size, the adventurer whose hat, shirt, trousers and boots the part mask marks in red, green, blue and yellow, a walker of 18 frames in cells of 256 with a run cycle of eight frames, built by `tools/sprites/pack-walker.py` from three painted sheets, the gem atlas with trimmed frames of 96 and the slime atlas with its speech bubble in cells of 96, a nine-slice whose straight edges stretch while its tail stays in the bottom-left corner, the crystal turret of the bullet test in two cells of 256, its stone base and its floating crystal, the four orbs of 64 that the algorithms and audio tests send moving, and a rope that tiles along a stroke. The glows of the bullets and the skies are gradients that the tests paint at run time, and the meadows behind the sprites are the painted strips of `content/camera-2d/`. |
| Scenery | `content/camera-2d/`: the props of the island of the camera tests, a shrine, a cottage, a well, a signpost, a stump, a log, mushrooms, a flowering bush, reeds, lily pads, a barrel and a campfire, painted in one sheet and packed by `tools/camera-2d/pack-props.py`, which the tests set on the painted terrain of `content/tiled/` with its trees, rocks and bushes, and seamless strips of mountains, hills, clouds, the ground and grass about 1024 pixels wide, cut where the painted strip repeats, or for the hills and the ground joined into a loop by `tools/tile-strip.py` of this folder, which overlaps the two ends of a painting and switches from one to the other along the path where they differ least. The island and the knight of 16 pixels of the pixel snap tests stay pixel art of a small palette, drawn by `tools/camera-2d/draw-pixel-art.py`, because those tests show pixel art. |
| Effects | `content/effects/`: the sun of 512 pixels and the moon of 256 of the sky of the effect tests, without an outline like the other backdrops, the unlit campfire of 256 by 160 and the torch of 96 by 256, whose flames are particles, and the oak of 758 by 820 and the chestnut of 755 by 891 that the character walks behind in the test of the trees, painted in one sheet and cut apart, each standing on its bottom edge. |
| Tiled | `content/tiled/`: tiles painted at four times the grid of the maps, 128 pixels for a cell of 32, with the shores of the water, the sand, the paths, the lava in its crust of scorched rock and the edge of the grass over the sand blended by the corner sets of `transitions.png`, which `tools/tiled/transitions.py` draws from the painted textures so every pair of tiles that share corners joins without a seam, and maps of real places laid out by `tools/tiled/nature.py`, whose lakes, roads and beaches lie on the corners of the cells and whose props stand on open ground, cut from seamless painted ground, water and lava textures whose animation frames ripple the same texture in place, with the props, the coin, the slime, the torch and the other objects painted in one sheet, the corner Wang set of the shore drawn from the field of its corners over the painted water and sand, isometric and hexagonal tiles cut from the same textures, sheared so neighbouring cells continue them, the hero of the y sorting test of 128 by 192 drawn at 32 by 48, the props of the island of the Camera tests that the scenery tileset names as an image collection, the roofs of the group layers test seen from straight above, painted for it and packed by `tools/tiled/pack-roofs.py`, the sea under that island, a frame of the painted water, and the backdrops of the parallax map, whose sky is a gradient of a clear day that `tools/tiled/images.py` draws, whose clouds are the strip of the Camera tests and whose ground is a strip seen from the side, with its grass in front of the foot of the near hills. Each tile sits in a gutter of its own edge pixels, the tilesets draw their tiles at the size of the grid with their collision shapes, and every Tiled test loads its map with the `linear` filter, since none of them shows pixel art. The tilesets and maps keep their layout and tile ids. |
| Nine-slice | `content/nine-slice/`: one atlas of near white pieces, the button, its pressed state, the panel, the knob, the ribbon, the groove and the fill, painted at twice the size they draw at, and the frames that `tools/nine-slice/build-art.py` builds from one painted sheet of a wooden frame and a near white frame: the wooden frame of 256 pixels around a middle of diagonal stripes whose period divides it, so the middle tiles without a seam while stretching widens the stripes, the same frame around plain parchment, at 384 pixels around the same stripes and cut into nine pieces apart, at 96 pixels on a trimmed atlas frame next to a checkered frame, and the near white frame, which takes any tint. The straight sides of each frame blend with themselves shifted by half their length, so they repeat without a seam. |
| Interface | `content/interface/`: five item icons of 128 pixels next to the eight of the fantasy theme, and SVG icons drawn in the same style, a magnifier, wind, a floppy disk and a white flag that takes any tint, two avatars of 128, one landscape that tints into dusk and night, a map of an island of 1024 by 640 seen from above with a boat of 256 seen from above, which the minimap, the fold, the color vision and the device simulation tests show, the wooden sign with its hover and pressed states, and in `states/` the SVG marks of the states of checks, which the cards of the checks tint. |
| Safe area | `content/safe-area/`: a sea at sunset of 1920 by 1080 without an outline, like the other backdrops, and a sailboat of 512 seen from the side, standing on the bottom of its hull. The phones, tablets and TVs of the safe area and orientation tests are drawn with shapes by `categories/safe-area/device.lua`. |
| Village | `content/lighting-2d/scenery.png`: the cottage of 664 by 488 and the stone house of 475 by 618, whose windows are open so the lit glass that the lighting tests draw behind them shows through, the sun and the moon of about 290 pixels, the neon sign of 324 by 381 with its tubes painted again on their own so they glow apart from the sign, and the wall torch of 109 by 312, each on a transparent background, with the houses standing on their bottom edge. |
| Courtyard | `content/lighting-2d/courtyard.png`: a seamless floor of rounded flagstones of 1024 pixels seen from above, in warm grays and beiges with moss in a few joints and without an outline, like the other ground, which the courtyard of the lighting tests repeats under its crates and bushes. |
| Particle props | `content/particles-2d/props.png`: the confetti cannon, the fountain, the spaceship, the grinder and the campfire of stones and logs that the particle tests emit from, of about 260 to 450 pixels, each on a transparent background. |
| Physics | `content/physics-2d/`: three sheets painted on a transparent background and cut by `tools/physics-2d/pack-art.py` into one picture per object, trimmed to what shows: a car seen from the side with empty wheel arches and its wheel, a race car seen from above, a lunar lander, a spaceship seen from above and a bronze cannon barrel, a wooden crate, a steel crate and an explosive barrel that boxes about as wide as tall wear, a goal flag and a coin, and four planets of 384 pixels, a grassy one, an icy moon, a desert and a gas giant, and two surfaces of 512 pixels that repeat on all four sides, the soil under the ground, the rock of cliffs and large stone shapes, and the asphalt and the lawn of the top-down track, which the tests lay in world space under the shapes they fill. Every other body of the Physics tests draws in a material of `categories/physics-2d/look.lua` with the same outline, two tones and highlight, the ragdolls wear outfits of capsules, the heroes are the walker of the Sprites tests, and the scenery repeats the sky, the mountains, the hills and the ground of `content/camera-2d/`, or paints a starry sky for the tests in space. |
| Others | The fighter of four frames of 491 by 408 pixels with its training dummy and the cutout puppet of the Animation tests, whose limbs are capsules that overlap at round joints, built by `tools/animation-2d/pack-fighter.py` and `tools/animation-2d/pack-puppet.py`, the parts of the tank of the Nodes tests with the road wheels that turn inside its track, built by `tools/nodes-2d/pack-tank.py`, the badge, the twelve icons of 128 pixels and the bat and the dragon in two frames of 256 of the Events tests, the near white gamepad and keyboard, the SVG touch stick and buttons of `content/input/` of the Input tests, the album cover of 512 pixels that the now playing test of the Audio tests hands the controls of the system, the portrait of the smith of 256 pixels, the sheet of the tavern, the cottage, the park and the field of 256 pixels each and the red team of the fighter, recolored from its sheet by `tools/algorithms/recolor-fighter.py`, of the Algorithms tests, the planet of the Shaders tests, the cove of the XML lesson of the Standard modules tests in `content/standard-modules/cove.png`, an island with its palm, a crab, a shell and a sailboat in cells of 256 pixels, the SVG line icons of the Plugins tests in `content/plugins/`, which the theme tints, with the coins and the screen without ads of the fake store drawn in the outline and the two tones of the art, the prompts and pictures of rich text, and the icons of a folder, a text file, a data file, a binary file, a missing file and the folder above in `content/files/icons/` and of the cloud and the device in `content/delivery/icons/`, drawn as SVG documents in the outline and palette of this guide. The maps of the Content delivery tests draw with the painted tiles and corner sets of `content/tiled/`. The Shaders tests shade the painted sprites of the other categories, and their noise, pattern and ramps and the bitmap fonts of the Text tests stay data that their tests read pixel by pixel. |

## Art of the particle library

The particle pieces of `content/particles-2d/library/textures/` are painted for the project with the `codex` command line and its `$imagegen` skill, sheets of sixteen pieces at a time, then cut, trimmed, scaled and packed by the tool `tools/particles-2d/pack-particle-textures.py` into the atlas `effects.png`, whose file `effects.json` names every piece, and the frames of every effect file move with them. The frame sequences, such as the explosion, the impact burst, the flame, the lightning bolt, the electric beam and the splash crown, are painted as one sheet each, cut into frames that keep their place in the cell so they stay registered, and packed into `sequences.png`, and the pixel art pieces of the pixel effects are packed into `pixel.png` the same way, and the sheet of runes that `frameGrid` cuts stays an image of its own, as does the glow line of the ribbons, which the tool draws itself: white, with a bright core along the middle of its height that fades to both edges, the way a ribbon stretches it across its width. The tool `tools/particles-2d/write-effect-library.py` builds every other effect of the library from these pieces as the layers that `tools/particles-2d/effect-library.json` defines and writes the catalog. Every prompt carries the key words of this guide.

| Part | Rule |
| --- | --- |
| Look | Polished effect pieces of finished casual and action games in high definition, bold clean rounded shapes that read at a small size, seen straight from the front. |
| Light pieces | Glows, flares, sparkles, rays, rings, discs, swirls, spirals, slashes, streaks, magic circles, icons such as hearts, skulls, notes, bolts and arrows, orbs, beams, electric arcs and soft flames are pure white light with a smooth soft glow and no outline, painted on pure black, whose brightness becomes their alpha, so the colors of an effect tint them and additive blending adds their light. The soft dot also comes premultiplied for the premultiplied blending. |
| Realistic pieces | Flames, fireballs, smoke, smoke curls, embers, the splash crown and dust clouds are painted in grayscale with soft natural detail on pure black, white where they are hottest or densest, and become white pieces whose brightness is their alpha, so a flame takes the colors of its effect and smoke its gray. |
| Solid pieces | Clouds, cartoon puffs, rocks, dust puffs, leaves, petals, drops, bubbles, snowflakes, feathers, coins, gems and confetti are cel shaded with two tones and one soft highlight, light from the top left, on a transparent background and without dark outlines: clouds have a thin light blue rim, rocks are warm brown, the coin is gold and drops are light blue, and the others are white with light cool gray shading so a tint recolors them. |
| Pixel pieces | Crisp retro pixel art on a strict grid of art pixels, without anti-aliasing, gradients or blur, with one darker shade and one highlight, in the palette cream `#FFF8E0`, yellow `#FFD84A`, orange `#FF9A2E`, red `#E8452C`, dark red `#8A2342`, dark smoke `#4A3A48`, light gray `#C8C4CC`, gray `#8C8494`, light cyan `#9BE7FF`, gold `#FFE36E` and white, painted on flat magenta, which becomes transparent, and cut by reading every art pixel from the middle of its block and snapping it to the palette. The explosion is 32 art pixels, the bolt, flame, ring and smoke 16, and the coin, dots, leaf, star, bubble, drop, spark and streak 8, and pieces that the effects tint are white. |
| Sizes | Pieces of 512 pixels for the magic circles, rings and the disc, painted at 1024 and scaled down so a circle of several hundred units stays sharp, of 256 for rays, flares, swirls, smoke and fireballs, of 192 for flames, of 128 for icons, glows and puffs, and of 64 to 96 for small pieces, while the frames of a sequence are 256 pixels for the explosion, the impact and the splash crown, 192 by 256 for the flame, 192 by 512 for the bolt and 512 by 192 for the electric beam. The frames of one sheet, such as the flames, fireballs, smoke, leaves, petals and the twinkling sparkle, are painted in one sheet, so they keep their style, and the sparkle frames keep their sizes relative to each other. |

The effects load the atlas with the `linear` filter, because the art is painted in high definition and the screen scales it, and the pixel art with the `nearest` filter.

## Art of the stress tests

The pictures of the Stress tests in `content/stress/` are painted for the project with the `codex` command line and its `$imagegen` skill in the style of [Haylen Island](../games/tiny-island/README.md#art), then cut and scaled into place. They load with the `linear` filter, because they are painted in high definition and the screen scales them, and the atlases of the fish and of the toys with mipmaps, because the pond and the bin show them at a fraction of their size. Every prompt carries the key words of this guide.

| Part | Rule |
| --- | --- |
| Look | Polished casual fantasy in high definition, chunky cute shapes and simple bold forms that read at a small size: the fish and the lily pads seen from straight above, the toys straight from the side, the map flat from above with decorations in a slight three-quarter top-down view standing on their base, and the dashboard a dense dark console of flat surfaces with rounded corners, thin borders and color only where a value needs attention. |
| Outline | A bold clean outline of even thickness in very dark navy `#1E1B33` around every fish, pad, blossom, toy, plank, chute and decoration and around the logo. The floor and the light of the pond, the wallpaper and the tiles of the map have none, so tiles join seamlessly. |
| Shading | Soft cel shading with two tones per material and one soft highlight, glossy on the toys, light from the top left, clean flat areas without noise or texture. On the map, the slope of the height brightens the tiles that face the light and darkens the others, and deep water is darker. |
| Pond | `content/stress/pond/pond.png`: in its top row 18 cells of 128 by 80 pixels, three species of six frames each, facing right, whose rear body and tail swing through one swim cycle, each species cut with one box so its head keeps its place, drawn at 26 by 16 design units, and below them the lily pad of 256 pixels at `0, 84` and the blossom of 128 at `260, 84`. Water `#1A5961` with sand patches `#20666C` and hollows `#155058`, pebbles from `#245E63` to `#4D8C83` with highlights `#8CC3B5`, weeds `#2F8A63`, ember fish `#F26B3A` with cream spots `#FFF1D6` and peach fins `#FFB38A`, silver fish `#8FA6BC` with a slate stripe `#4F6A85`, jade fish `#26B39A` with golden fins and stripe `#F2C14E`, pads `#4FA34A` with veins `#3B8337` and gloss `#9AD982`, and blossoms `#F7B8CF` and `#FFE3EE` around a golden heart `#F2C14E`. The floor `pond-floor.png` and the white light `caustics.png`, whose brightness is its alpha, are seamless tiles of 512 pixels that parallax layers repeat at 256, 320 and 460 units. |
| Playroom | `content/stress/playroom/playroom.png`: four rows of toys in four colors, blocks, balls, gems that stand on a corner and pills, each of 128 pixels, or 128 by 64 for the pills, in cells 144 pixels apart, cut to its outline so the art fills its body, the plank of 192 pixels at `8, 584` with borders of 40, which a nine-slice tiles over the bin, and the chute of 400 by 329 at `208, 584`, whose neck is 0.35 of its width. Red `#E8553F`, blue `#3D7FD9`, yellow `#F2B630` and green `#4DB36B`, each with a light and a dark shade, with cream `#FFF6E8` faces and bands, wood `#C9884A` with grain `#9B5F2C` and nails `#7C4A22`, and the plum wallpaper `wallpaper.png` of stripes `#3B2E5A` and `#43356A` with stars `#6A58A0`, a seamless tile of 512 pixels. |
| Terrain | `content/stress/terrain/terrain.png` of 1152 by 208 pixels: eight terrains of two variants in the top row, cells of 72 pixels holding a tile of 64 whose plain base color fills the outer band and the gutter of 4 pixels around it, so tiles join and turn in quarter turns without seams and linear filtering never mixes neighbors, drawn at 32 world units, and the decorations, pine, tree, palm, bush, boulder, flowers, snowy pine and reeds, in cells of 80 by 112 pixels every 96 from the top of 88, standing on a line 5 pixels above the bottom of their cell. Deep water `#1E4C86`, water `#2C77B5`, sand `#E6CF95`, grass `#69B04F`, meadow `#A8BC58`, forest `#3E8743`, rock `#8A8781` and snow `#EEF2F6`, each with a lighter and a darker shade for its marks, trees `#2F7A45` to `#5BAE5E` on trunks `#7A5232`, palms `#4BA15A` on `#9C7046`, boulders `#8F8B84` and flowers in gold, coral, cream and lilac. |
| Dashboard | `content/stress/dashboard/logo.png` of 128 pixels: a chunky cute harbor crane in white and warm yellow `#FFC93C` lifting an orange container over a short dock, on a royal blue `#2F86F6` rounded tile. The icons `icon-moves.svg`, `icon-berths.svg` and `icon-share.svg` are line icons of 24 units in `currentColor` that the charts tint with the accent, and the panels of the charts are rounded shapes of `graphics2d.drawShape` in the card color `#1B2430` with a border of 2 units in `#2A3646`. Panels `#141B25`, text `#E6ECF2` and `#8A9AAD`, accent blue `#3C9BE0`, success green `#35B37E`, warning amber `#E8A93A`, danger red `#E5534B`, and a chart palette of blue, green, amber, red, lilac `#A87FE0`, teal `#4FC9C4`, orange `#F07E4C` and steel `#9BB4CC`. |

## Numbers of the stress tests

The numbers of the fish, the toys and the map come from the Release desktop player that `haylen engine build --config Release` builds, on an Apple M5 Pro with macOS and Metal, in a window of 1600 by 900 points, 3200 by 1800 pixels on its display, in a copy of the project whose `haylen.json` sets `window.vsync` to `false`. A small driver in that copy opens each test with `--test <code>`, sets each load through the methods of the test, lets it settle and then samples 3 seconds: 2 seconds of settling for the fish, 8 for the toys once the chutes poured them and 14 for the pile at rest, and 3 for the map. The average frame and the one percent low, the average of the slowest 1 percent of the frames, come from `debug.frame().milliseconds`, the time the engine spends on a frame, the GPU time from `debug.frame().gpuMilliseconds`, and the frames per second are the frames counted in the 3 seconds, which never pass the 120 Hz of the display. The time of a profiler scope and the physics step are their averages over the 3 seconds. Each test ran three times, and every row is the run with the median average frame. Builds ran on the machine at the same time, with a load average from 5 to 14, so the frame thread did not always get the fastest cores, and the three runs of a row usually differ by a fifth to a half.

### Many sprites

| Fish | Simulation | Hand-over | Average frame | One percent low | Frames per second | GPU time | Lua simulation | Hand-over time |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 10,000 | Every frame | Buffer | 2.70 ms | 3.50 ms | 116 | 2.91 ms | 2.17 ms | 0.07 ms |
| 20,000 | Every frame | Buffer | 4.24 ms | 5.45 ms | 120 | 3.72 ms | 3.63 ms | 0.12 ms |
| 50,000 | Every frame | Buffer | 10.29 ms | 12.61 ms | 83 | 5.30 ms | 9.30 ms | 0.32 ms |
| 70,000 | Every frame | Buffer | 14.21 ms | 15.67 ms | 60 | 6.01 ms | 12.99 ms | 0.44 ms |
| 80,000 | Every frame | Buffer | 16.36 ms | 18.35 ms | 55 | 6.26 ms | 15.03 ms | 0.52 ms |
| 100,000 | Every frame | Buffer | 20.91 ms | 22.34 ms | 46 | 6.25 ms | 19.37 ms | 0.65 ms |
| 150,000 | Every frame | Buffer | 36.24 ms | 44.96 ms | 28 | 7.43 ms | 33.86 ms | 1.14 ms |
| 200,000 | Every frame | Buffer | 48.24 ms | 55.46 ms | 21 | 9.44 ms | 45.25 ms | 1.55 ms |
| 100,000 | Staggered | Buffer | 12.90 ms | 14.31 ms | 65 | 5.84 ms | 11.24 ms | 0.75 ms |
| 140,000 | Staggered | Buffer | 18.73 ms | 20.70 ms | 53 | 6.45 ms | 16.50 ms | 1.11 ms |
| 160,000 | Staggered | Buffer | 23.35 ms | 24.86 ms | 43 | 7.19 ms | 20.66 ms | 1.36 ms |
| 200,000 | Staggered | Buffer | 29.80 ms | 37.34 ms | 35 | 9.24 ms | 26.34 ms | 1.75 ms |
| 100,000 | Every frame | Batch | 20.93 ms | 22.48 ms | 46 | 6.61 ms | 19.19 ms | 0.92 ms |
| 100,000 | Every frame | Tables | 45.49 ms | 47.98 ms | 22 | 8.13 ms | 19.84 ms | 5.92 ms |
| 100,000 | Frozen | Buffer | 1.03 ms | 2.01 ms | 118 | 8.59 ms | 0.00 ms | 0.00 ms |
| 200,000 | Frozen | Buffer | 1.41 ms | 2.10 ms | 85 | 15.38 ms | 0.00 ms | 0.00 ms |
| 300,000 | Frozen | Buffer | 2.02 ms | 5.37 ms | 68 | 22.25 ms | 0.00 ms | 0.00 ms |
| 500,000 | Frozen | Buffer | 2.71 ms | 5.48 ms | 44 | 35.94 ms | 0.00 ms | 0.00 ms |

With every fish moving every frame, the pond holds 60 frames per second up to 70,000 fish, and 80,000 run at 55. The Lua simulation is most of the frame, about 0.19 milliseconds for every thousand fish, while one `buffer:set` hands a thousand fish to the renderer in less than 0.01 milliseconds and the whole school draws in one call. The staggered simulation halves the Lua work and holds 65 frames per second with 100,000 fish. At 100,000 fish the buffer and the batch cost the same, about 20.9 milliseconds, while the tables spend about 25 milliseconds more, as `drawBatch` reads a Lua table for every sprite. With the school frozen, the frame of the engine stays under 3 milliseconds and the GPU sets the pace, about 0.07 milliseconds for every thousand fish over the whole pond, so drawing alone holds 60 frames per second up to about 300,000 fish.

### Many bodies

| Toys | State | Average frame | One percent low | Frames per second | Physics step | Awake bodies | Contacts |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 3,000 | At rest | 0.56 ms | 0.83 ms | 120 | 0.00 ms | 0 | 9,269 |
| 3,000 | Shaking with a blast every half second | 1.15 ms | 2.19 ms | 118 | 1.11 ms | 3,001 | 8,944 |
| 6,000 | Shaking with a blast every half second | 1.70 ms | 3.37 ms | 120 | 1.93 ms | 6,001 | 19,630 |
| 8,000 | Shaking with a blast every half second | 2.11 ms | 4.16 ms | 120 | 2.53 ms | 8,001 | 26,590 |
| 10,000 | Shaking with a blast every half second | 2.17 ms | 7.96 ms | 119 | 2.68 ms | 10,001 | 34,677 |
| 12,000 | Shaking with a blast every half second | 2.81 ms | 7.68 ms | 119 | 3.56 ms | 12,001 | 42,111 |
| 14,000 | Shaking with a blast every half second | 2.51 ms | 10.71 ms | 119 | 3.02 ms | 14,001 | 50,770 |
| 16,000 | Shaking with a blast every half second | 2.74 ms | 6.80 ms | 118 | 3.27 ms | 16,001 | 58,967 |
| 18,000 | Shaking with a blast every half second | 2.88 ms | 7.03 ms | 120 | 3.52 ms | 18,001 | 67,679 |
| 20,000 | Shaking with a blast every half second | 5.30 ms | 15.15 ms | 115 | 7.15 ms | 20,001 | 76,218 |
| 25,000 | Shaking with a blast every half second | 40.87 ms | 114.24 ms | 24 | 15.08 ms | 24,975 | 99,207 |
| 8,000 | A blast every three seconds | 1.70 ms | 6.16 ms | 120 | 1.96 ms | 8,001 | 26,919 |

The chutes pour the toys of each load before it settles, and every load but the pile at rest shakes the bin and sets off a blast every half second, which keeps every toy awake. The bin holds about 120 frames per second with every toy awake up to 20,000 toys. At 25,000 toys two runs of three fell to about 24 frames per second with a step of 15 milliseconds, while the third held 120. A settled pile of 3,000 toys sleeps, and its physics costs nothing until something wakes it. The world steps 60 times per second, so at 120 frames per second every other frame pays a step, and the average frame can be shorter than one step. The step runs on the threads of the job system once enough bodies are awake.

### Streamed map

| Zoom | Build time per frame | Outlines | Tiles drawn | Trees and rocks drawn | Loaded chunks | Baked sprites | Average frame | One percent low | Frames per second | GPU time |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1.00 | 4 ms | Off | 16,384 | 570 | 20 | 86,350 | 0.35 ms | 3.24 ms | 120 | 2.18 ms |
| 0.50 | 4 ms | Off | 12,288 | 383 | 29 | 125,154 | 0.34 ms | 1.46 ms | 120 | 2.19 ms |
| 0.25 | 4 ms | Off | 24,576 | 463 | 37 | 157,774 | 0.43 ms | 4.66 ms | 119 | 2.48 ms |
| 0.12 | 4 ms | Off | 114,688 | 5,729 | 85 | 363,968 | 0.65 ms | 5.27 ms | 120 | 2.84 ms |
| 0.06 | 4 ms | Off | 294,912 | 15,228 | 150 | 643,694 | 1.28 ms | 6.15 ms | 120 | 3.51 ms |
| 0.04 | 4 ms | Off | 663,552 | 30,124 | 268 | 1,147,982 | 1.99 ms | 6.39 ms | 120 | 4.07 ms |
| 0.03 | 4 ms | Off | 1,036,288 | 47,489 | 402 | 1,718,233 | 3.81 ms | 6.15 ms | 120 | 4.40 ms |
| 0.03 | 4 ms | On | 1,179,648 | 55,362 | 433 | 1,853,891 | 3.75 ms | 6.32 ms | 120 | 4.46 ms |
| 0.03 | 16 ms | Off | 1,081,344 | 48,058 | 416 | 1,779,594 | 4.68 ms | 18.06 ms | 99 | 4.11 ms |
| 0.12 | 2 ms | Off | 98,304 | 3,336 | 74 | 315,908 | 0.59 ms | 3.06 ms | 120 | 3.20 ms |

The camera flies on its autopilot while the zoom steps down from 1 to 0.03, where the view holds about 400 chunks with a million tiles and 47,000 trees and rocks, out of 1.7 million baked sprites. Every zoom with a build time of 4 milliseconds per frame holds the 120 frames per second of the display: the average frame grows from 0.35 to 3.8 milliseconds as the view draws two static batches for every chunk in it, and the one percent low stays under 7 milliseconds while chunks keep building at the edges. The build time trades how soon chunks appear for the slowest frames: 16 milliseconds per frame lets the one percent low reach 18 milliseconds and the frame rate drop to 99 frames per second.

### Busy interface

| Cards | Items in each list | Values change | Charts | Lists scrolling | Average frame | One percent low | Frames per second | Changes per second | UI layout and drawing | Live values in Lua | Draw calls | Lua memory |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 12 | 10,000 | Never | On | No | 1.45 ms | 4.90 ms | 60 | 0 | 0.53 ms | 0.00 ms | 146 | 12.8 MB |
| 12 | 10,000 | Every frame | On | No | 3.09 ms | 9.90 ms | 60 | 1,040 | 0.60 ms | 0.19 ms | 163 | 9.1 MB |
| 24 | 10,000 | Every frame | On | No | 3.20 ms | 4.80 ms | 60 | 2,137 | 0.55 ms | 0.25 ms | 163 | 9.5 MB |
| 48 | 10,000 | Every frame | On | No | 4.28 ms | 6.10 ms | 60 | 4,172 | 0.68 ms | 0.41 ms | 165 | 9.4 MB |
| 48 | 10,000 | Ten a second | On | No | 3.13 ms | 5.50 ms | 60 | 783 | 0.55 ms | 0.08 ms | 165 | 10.7 MB |
| 48 | 10,000 | Every frame | Off | No | 3.80 ms | 5.80 ms | 60 | 4,179 | 0.62 ms | 0.42 ms | 131 | 10.4 MB |
| 48 | 100,000 | Every frame | On | No | 4.18 ms | 4.80 ms | 60 | 4,212 | 0.66 ms | 0.42 ms | 167 | 96.4 MB |
| 48 | 100,000 | Every frame | On | Yes | 7.99 ms | 9.80 ms | 60 | 4,217 | 0.89 ms | 2.75 ms | 179 | 108.5 MB |
| 12 | 100,000 | Every frame | On | Yes | 6.11 ms | 8.70 ms | 60 | 1,057 | 0.71 ms | 2.29 ms | 173 | 119.0 MB |

The busy interface ran in the page that `haylen app build --target web --config Release` makes, in Chrome without a window on the same Mac, with WebGPU in a view of 1600 by 900 points at 2 pixels per point, which draws at the 60 frames per second that Chrome gives a page without a window. The column of the UI is the profiler scope `ui` of the engine, the layout and drawing of every GUI, and the column of Lua is the scope `liveValues` of the test. The driver samples each load for 3 seconds after 3 seconds of settling, and each row is the middle of three runs while builds ran on the machine. The lists that scroll jump to a random item of each list, animated, every half second. Every load holds the 60 frames per second of the page. With 48 cards whose values change every frame, the dashboard makes about 4,200 changes per second in a frame of about 4.3 milliseconds, of which the layout and drawing of the GUIs with the charts take 0.68 milliseconds and the Lua that changes the values 0.41. Without the charts the frame is about half a millisecond shorter and draws 34 fewer calls. With 100,000 items in each list, the frame stays at about 4.2 milliseconds while the lists hold still, and the lists that scroll raise it to about 8 milliseconds, mostly in the Lua of the test, as `reload` binds again only the rows in view, while the items raise the memory of Lua from about 10 to more than 100 MB.

## Codes

### Graphics 2D

#### Sprites (SPR)

Sprites, atlases, animation, batches, pools, render targets, shapes and paths of the 2D renderer. The tests are in `source/categories/sprites/`. The codes `SPR-008` and `SPR-011` are retired and never used again, since the Stress tests measure many sprites and the Text tests show text.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `SPR-001` | Sprite basics | Pivot, rotation, scale, flips, tint and flash on one sprite. |  |
| `SPR-002` | Atlases and sheets | A hash atlas with trimmed frames, an array atlas with tags and a slice, and a grid sheet. |  |
| `SPR-003` | Animation | Clips, loop modes, frame and finish events and a queue of clips on an animator. |  |
| `SPR-004` | Sprite batches | Many sprites of one texture kept in C++ and drawn in one batch, added, changed and removed. |  |
| `SPR-005` | Static batches | A painted map baked once to the GPU and drawn every frame without uploads, under clouds that drift with parallax offsets. |  |
| `SPR-006` | Layers and y-sort | Heroes among trees sorted by the y they stand on, a selected hero raised above every layer, and a row that sort ids keep in place. |  |
| `SPR-007` | Pooled bullets | A bullet hell whose projectiles come from an object pool and draw in one batch. |  |
| `SPR-009` | Render targets | An offscreen canvas drawn every frame and used as a texture in several ways. |  |
| `SPR-010` | Primitives | Lines, polylines, rectangles, circles, rings, arcs, polygons, meshes, rounded shapes, ellipses, strokes along curves and fields of points. |  |
| `SPR-012` | Vector images | SVG icons in many sizes, a swarm of hundreds that turn and an icon that grows, rasterized on worker threads into an atlas. |  |
| `SPR-013` | Recoloring by parts | One adventurer in many outfits from a base image and a mask of four parts, and a crowd of a sprite batch in one draw call. |  |
| `SPR-014` | Tile layers | An endless painted world in chunks of tile layers that stream in around the camera and bake only when their cells change. |  |
| `SPR-015` | Strokes and meshes | Lines drawn with the pointer and stroked with joins, caps, widths, colors, dashes and a tiled texture, and a kept mesh that waves in place. |  |
| `SPR-016` | Groups and masks | A round portrait and a shaped card drawn through masks, fog of war cut open around the pointer and sprites that fade as one group. |  |
| `SPR-017` | Images and runtime atlases | A badge composed from images off the frame thread, sprites drawn from separate textures or one atlas packed at run time, and mipmaps. |  |
| `SPR-018` | Screen capture | The whole screen captured into an image without the frame thread waiting, shown and saved as a PNG file. |  |
| `SPR-019` | Batches of several textures | A meadow of sprites from four separate images in one batch and one draw call, swayed by a material through the data of each sprite. |  |
| `SPR-020` | Blend modes | Every blend mode of a group over the same picture, from the blends of the GPU to overlay, darken, lighten, the dodges and burns, the lights, difference and exclusion, which mix with what lies below. |  |
| `SPR-021` | Paths | Shapes of lines, curves and arcs filled by the nonzero or the even-odd rule and stroked with joins and dashes, a kept gear drawn turned and zoomed and a wave given again every frame. |  |
| `SPR-022` | Untrusted images | A picture decoded only within the longest side the app accepts, and two damaged files, a header that declares a huge image and data that inflates past its image, refused before they take memory. |  |
| `SPR-023` | Transforms, tints and clips | Badges that pushed transforms turn and scale, nested transforms that compose, a group colored by one tint, stripes cut by a clip with rounded corners and a turned clip, and a text laid out once and drawn at several places. |  |
| `SPR-024` | Boxes | A box shaped by the panel, with corners of two radii and four shapes, borders inside, across or outside the edge, solid, dashed or dotted, gradients and outer and inner shadows, beside a grid of boxes that each show one feature. |  |

#### Animation (ANI)

Frame data with boxes, points and events, animated batches, state graphs and skeletons. The tests are in `source/categories/animation-2d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `ANI-001` | Frame data | A punch from an atlas whose hitbox, hand and pivot follow the flips, turns and speed of the fighter, with frame events and a version on ticks. |  |
| `ANI-002` | Animated crowd | Up to 8,000 fighters of one animated batch punching at their own speeds, advanced and drawn with one call each, with waves of jabs. |  |
| `ANI-003` | State graph | A walker whose idle, run and attack clips a state graph picks from its speed, facing and an attack trigger, with the graph lit as it runs. |  |
| `ANI-004` | Skeletons | A cutout puppet on a node whose animator crossfades walk and idle through a state graph, waves on a layer, flaps a cape mesh on another, reaches for the pointer and swaps skins. |  |

#### Nodes (NOD)

Retained trees of 2D nodes with parenting, culling, prefabs and saved descriptions. The tests are in `source/categories/nodes-2d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `NOD-001` | Node tree | Tanks of one prefab whose turrets aim at the pointer and wheels turn, culled as the camera pans, added, destroyed, hidden and saved. |  |

#### Camera (CAM)

The 2D camera following, framing, shaking, turning and splitting the view, with parallax, pixel snap, picking, debug drawing, zones, rails and pixel canvases. The tests are in `source/categories/camera-2d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `CAM-001` | Dead zone and drag margins | Following a walker that moves freely inside a dead zone or inside drag margins. |  |
| `CAM-002` | Smoothing and look-ahead | Position smoothing and a view that leads the walker by its velocity. |  |
| `CAM-003` | Limits | A view that stays inside limits, stopping at them or easing into them. |  |
| `CAM-004` | Zoom | Zoom around the pointer with the wheel, a pinch, keys or triggers, within limits. |  |
| `CAM-005` | Framing several targets | A camera that keeps three walkers in view, zooming out as they spread. |  |
| `CAM-006` | Shake | Trauma shake in every direction and directional recoil. |  |
| `CAM-007` | Rotation | A view that turns smoothly, or stays upright while its camera turns. |  |
| `CAM-008` | Split screen | Two walkers, each with a camera in its own half of the play area. |  |
| `CAM-009` | Minimap | A second camera in a corner viewport whose visibility mask draws a flat map of the island and leaves the painted ground and the props out. |  |
| `CAM-010` | Blending cameras | Smooth cuts between a walker camera and a landmark camera. |  |
| `CAM-011` | Parallax layers | Mountains, hills, clouds, the ground and grass scrolling at their own rates. |  |
| `CAM-012` | Pixel snap | Pixel art with and without snapping the view to whole pixels. |  |
| `CAM-013` | Screen to world | Picking the props of a clearing under the pointer in a zoomed and rotated view. |  |
| `CAM-014` | Debug drawing | The view, the limits and the drag box drawn from a zoomed-out camera. |  |
| `CAM-015` | Zones and rails | A camera rig that takes the limits, zoom and offset of the zone the walker is in, and a toggle that picks a rig that follows along a rail instead. |  |
| `CAM-016` | Pixel canvas | A low-resolution canvas scaled up that scrolls in whole pixels or smoothly by the part of a pixel. |  |

#### Text and fonts (TXT)

TrueType, OpenType and bitmap fonts, families and fallbacks, complex scripts, wrapping, fitting text in a box, rich text, effects, color emoji, gradients, the fonts of the system and measuring. The tests are in `source/categories/text/`. Each test draws on a page that fills its play area with a margin around it, at the zoom that fits the smallest size of the page, and spreads its content over the room the area adds, so every screen shows the same page at its own scale. Bitmap fonts draw at sizes where each pixel of the font covers whole pixels of the screen.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `TXT-001` | TrueType and OpenType sizes | A TrueType and an OpenType font from 12 to 96 units, and one word zoomed from 8 to 320, all from one distance field atlas. |  |
| `TXT-002` | Outline, shadow and glow | Outlines, shadows with blur and glows drawn from the distance field of the font. |  |
| `TXT-003` | Font families | A family with real bold, italic and mono faces next to families whose bold and italic are synthesized, and plain text underlined and struck through. |  |
| `TXT-004` | Fallback fonts | Japanese, Chinese and symbols drawn by fallback fonts that the family resolves character by character. |  |
| `TXT-005` | Bitmap fonts | A bitmap font in the text format, a colored bitmap font in the binary format and a grid font of LCD digits. |  |
| `TXT-006` | Alignment | Left, center, right and fill alignment, and the anchor point of a text block. |  |
| `TXT-007` | Complex scripts and right-to-left text | Arabic, Persian, Urdu, Hebrew, Hindi and Thai, right-to-left text with English and numbers inside and a typewriter. |  |
| `TXT-008` | Wrapping | Words that wrap at a width, lines that break between Chinese and Japanese characters, long words and line spacing. |  |
| `TXT-009` | Rich text tags | Every tag of the markup: styles, colors, sizes, outlines, links, hints, images, icons, paragraphs, lists, rules, tables and drop caps. |  |
| `TXT-010` | Effects and typewriter | The built-in effects with their attributes, and a dialogue revealed like a typewriter with pauses and speed changes. |  |
| `TXT-011` | Custom effects | Text effects and inline icons registered from Lua. |  |
| `TXT-012` | Measuring text | Text sizes, glyph quads, ascent, baseline and line height, glyph metrics, shaped advances with kerning, and rich text layouts. |  |
| `TXT-013` | Outlines and small text | Outlines that reach the letters beside them at every size, and small text that moves at its exact place or snapped to whole pixels. |  |
| `TXT-014` | Fitting text in a box | A name that shrinks to fit the width of its plate and a story that shrinks until its lines fit the height of its box, down to the smallest scale. |  |
| `TXT-015` | Color emoji | Color emoji in labels, a field, buttons and rich text, emoji sequences joined into one glyph, the variation selectors of symbols and emoji, and a font whose letters are color layers. |  |
| `TXT-016` | Gradient text | Titles, a turning damage number, rich text and a label of the interface filled with gradients of two to four color stops across each line. |  |
| `TXT-017` | Fonts of the system | Chinese, Japanese, Korean, Thai, Hindi and a field to type in, drawn with the fonts of the system that the default font lacks, beside a family that keeps the missing glyph box. | web |
| `TXT-018` | Line heights | Burmese, Khmer, Tibetan, Thai, Hindi, Vietnamese capitals, mixed sizes and emoji in lines that each take their own height, grown by the ink of stacked marks, beside lines that all take the tallest height. |  |
| `TXT-019` | Forms and autofill | A sign in, a sign up with a new password, a code from a message and an address, each a form whose fields name what they hold, so the password and autofill services of the system fill them and offer to keep them. |  |
| `TXT-020` | Touch editing | A sentence, a paragraph and a password whose text a finger edits: a tap places the caret with its handle, a finger held on a word selects it and opens the edit menu, which a right click opens too, and the handles drag the ends of the selection with the loupe over the line while the keyboard moves the form. | tvos |
| `TXT-021` | Text editor | A document of a hundred thousand lines that lays out only the lines that show, with numbered lines, several carets, rectangles, a search of plain text or regular expressions that replaces its matches, and two documents that each keep their text, carets, history and scroll. | tvos |
| `TXT-022` | Code editor | A file of Lua in the colors of the theme whose blocks fold, with a minimap, breakpoints set from the gutter, a diagnostic and a hint, a comparison with the saved version inline or side by side, and a language provider in Lua that suggests, explains, shows signatures, offers an action, formats and checks the code. | tvos |
| `TXT-023` | Rich text editor | A note of styled text whose toolbar makes the selection bold, italic, underlined, struck, colored, larger or linked and turns lines into bulleted or numbered items, while the markup of the text follows every edit, undo and redo. | tvos |

#### Lighting (LIT)

Lit canvases with ambient, point, spot and directional lights, shadows, normal maps, emission, masks and many lights at once. The tests are in `source/categories/lighting-2d/`, and the village of the street scenes, with its houses, lamp posts, sky and hills, is drawn by `source/categories/lighting-2d/town.lua`, which the particle tests share. The code `LIT-013` is retired and never used again, since a cycle of day and night is a mechanic of a game that the light tests already show part by part.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `LIT-001` | Ambient light | The color a lit canvas starts from before any light, from noon to a dark cave. |  |
| `LIT-002` | Point lights | Colored point lights with their own radius and intensity, one on the cursor and more where you place them. |  |
| `LIT-003` | Spot lights | Cones that aim at the cursor and sweep the room, with their inner and outer angles. |  |
| `LIT-004` | Directional light | A sun that covers the whole canvas from one direction and casts long shadows. |  |
| `LIT-005` | Blend modes | Lights that add, subtract, mix or keep the maximum in the light map. |  |
| `LIT-006` | Intensity above 1 | Lights brighter than the unlit colors in a floating-point light map. |  |
| `LIT-007` | Shadows | Occluders, the "none", "pcf5" and "pcf13" filters, shadow color and smoothness. |  |
| `LIT-008` | Physics and Tiled occluders | Shadows cast by falling physics crates and by the walls of a Tiled object layer. |  |
| `LIT-009` | Normal maps and specular | Bricks and studs with normal maps generated in Lua, lit by the angle of the light with highlights. |  |
| `LIT-010` | Unshaded and emissive | A night street with signs that keep their colors in the dark through "unshaded", and windows and a neon sign that glow through "emission". |  |
| `LIT-011` | Light masks and layers | Lights that reach only the draws whose mask and layer they select. |  |
| `LIT-012` | Flicker | Wall torches and a campfire whose lights waver like flames, each with its own seed. |  |
| `LIT-014` | Lit render targets | Lit canvases drawn into render targets and shown as screens. |  |
| `LIT-015` | Many lights | Hundreds of moving lights with the renderer counters. |  |

#### Nine-slice (NSL)

Frames cut into nine regions that stretch or tile, from borders or pieces, scaled, tinted, in UI themes and resized by hand. The tests are in `source/categories/nine-slice/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `NSL-001` | Stretch and tile | One framed image cut by borders, with its edges and center stretched or repeated. |  |
| `NSL-002` | Nine pieces | A frame made of nine separate regions of a sheet instead of borders. |  |
| `NSL-003` | Scale and tint | The same frame with its borders scaled and its colors tinted. |  |
| `NSL-004` | UI theme surfaces | Panels, buttons, sliders and progress bars drawn with nine-slice theme surfaces, colorized by each component. |  |
| `NSL-005` | Resizable panel | A panel dragged and resized by its edges and corners with the mouse, a finger or a gamepad. |  |
| `NSL-006` | Slices of trimmed atlas frames | A nine-slice of an atlas on a frame the packer trimmed, which must read the same pixels as the frame. |  |
| `NSL-007` | Edge cases | Frames that draw at fractional places and scales with linear filtering, tile off their grid, shrink below their borders and come from the same frame painted at a higher resolution. |  |

#### Particles (PRT)

Particle emitters from Lua tables, effect files and composite effects: bursts, delays, spawn and image shapes, direction modes, forces, turbulence, attractors, size, speed and spin curves, color stops and tints, rotation and frame modes, collisions with floors, walls and physics worlds, bounds, draw order, moving emitters, sub-emitters, trails and ribbons, lights and shading, pixel art, blending and tens of thousands of particles. The tests are in `source/categories/particles-2d/`, and the composite effects they load in `content/particles-2d/composites/`. The codes `PRT-001` to `PRT-010` are retired and never used again, since the tests from `PRT-011` show every feature that their weather, fire and bursts were made of. The codes `PRT-034` and `PRT-035` are retired and never used again too, since the other tests load the effects of the library.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `PRT-011` | Emitter shapes | Point, circle, ring, rectangle and cone spawn areas side by side. |  |
| `PRT-012` | Bursts and prewarm | Scheduled bursts, one-shot cycles and prewarm against a cold start. |  |
| `PRT-013` | Local and world space | Particles that stay behind a moving emitter against ones that move with it. |  |
| `PRT-014` | Gravity and accelerations | Gravity, radial and tangential acceleration and damping on sliders. |  |
| `PRT-015` | Color, size and frames | Color and size over the lifetime and frame animation. |  |
| `PRT-016` | Blend modes | The same particles with alpha, additive, multiply, screen and premultiplied blending. |  |
| `PRT-017` | Effect files | Effects loaded from ".particles" files in the content folder. |  |
| `PRT-018` | Many particles | Tens of thousands of particles with their live count. |  |
| `PRT-019` | Color stops and tints | Colors spread evenly, placed at "colorTimes" and held with "colorBlend" set to "steps", and confetti tinted from "tints" at random, in order or by the cycle time. |  |
| `PRT-020` | Size, speed and spin curves | Pops whose "sizeCurve" grows past the end size, sizes kept with "endSizeScale", dust that stops with a "speedCurve" and coins that spin down with a "spinCurve". |  |
| `PRT-021` | Rotation, stretch and frames | Random start rotations, "rotationStep", streaks aligned with their motion and stretched by their speed, leaves of many widths from "aspect", and the four "frameMode" values on a sheet cut by "frameGrid". |  |
| `PRT-022` | Turbulence and attractors | Smoke that curls with "turbulence" from the chimney of a house, and coins that jump out of a chest, fly to an attractor at the cursor and vanish at its kill radius. |  |
| `PRT-023` | Collision | Sparks that bounce, stick or die on a floor, balls inside the walls of an area and drops that hit the bodies of a physics world given with "setCollisionWorld". |  |
| `PRT-024` | Bounds and draw order | Rain that dies at the ground with "bounds", snow that wraps around a box, and smoke drawn "oldestFirst" next to "newestFirst". |  |
| `PRT-025` | Shapes and direction modes | The shapes "ellipse", "rectangleEdge", "arc", "polygon" and "polyline" turned and thickened, the four direction modes, and a polyline that follows the cursor through "setShapePoints". |  |
| `PRT-026` | Image shapes | A hero sprite read as an "imageShape2d" that sparkles on its visible pixels and breaks apart into pieces in its own colors with "colorFromImage". |  |
| `PRT-027` | Moving emitters | Exhaust that inherits the velocity of a spaceship that flies a figure eight until the cursor moves and then follows it, trails by "rate" and by "rateOverDistance", and the "scale" and "rotation" of an emitter on sliders. |  |
| `PRT-028` | Delays and burst cycles | A launch whose parts start in sequence with "delay", and crackles, sputters and pulses from bursts with cycles, intervals, probabilities and count ranges. |  |
| `PRT-029` | Sub-emitters | Rain that splashes where it dies, fireworks whose stars crackle when they die, debris that raises dust at every hit and comets that leave dust while they live, with "inheritColor" and "inheritVelocity". |  |
| `PRT-030` | Composite effects | An explosion of six parts with delays and a campfire of four parts from composite effect files, moved, scaled and turned as one, with the smoke switched off through "emitter". |  |
| `PRT-031` | Lights and shading | A night clearing lit by a flickering fire "light", embers and fireflies with "particleLights", flames with "emission" and "unshaded" runes, next to the same scene unlit. |  |
| `PRT-032` | Trails and ribbons | Neon sparks that each draw a "trail", and a blade ribbon of "newTrail" that follows the cursor with its width and lifetime on sliders. |  |
| `PRT-033` | Pixel art effects | Pixel leaves, explosions, coins, smoke and flames with "pixelSnap", "rotationStep" and "steps", next to the same effects without them. |  |

#### Screen and sprite effects (EFX)

Camera shake and flashes, distortion, dissolving sprites, outlines and glows, the post-processing chain of world canvases, the effects of images, backdrop blur and glass, effects of your own on glass, four ways to show a character behind trees and the distance field of a scene. The tests are in `source/categories/effects/`, and they draw the landscape of `source/categories/effects/scenery.lua` from the images of the camera and sprite tests and the painted sun, moon, campfire and torch of `content/effects/`, by day or by night.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `EFX-001` | Shake and flash | Hits on three knights that add camera trauma, whose shake decays with "traumaDecay" on a meter in the corner, flash the view with "camera:flash" and flash the struck knight with the "flash" of its draw, next to a directional recoil. |  |
| `EFX-002` | Heat haze and shock rings | Draws with a "distortion" in a canvas with post-processing: heat haze over a campfire, shock rings from the cursor, a rippling shield and a glass bubble that follows the cursor, with the bend distance on a slider. |  |
| `EFX-003` | Dissolve | Sprites that take turns to dissolve into noise with a colored edge and come back, with their names fading with them, and the duration, the edge width, the noise cell size and the edge color on controls. |  |
| `EFX-004` | Outline and glow | A selection outline on the sprite nearest the cursor and pulsing glows around the sprites picked with a press, by day and by night, with widths, sizes and colors on controls. |  |
| `EFX-005` | Post-processing chain | Bloom, vignette, saturation, contrast, brightness, color grading through lookup textures made in Lua, chromatic aberration, pixelation, blur, film grain and dithering over a scene with a campfire and a torch at the cursor, opening on the dream preset, with presets and the whole chain on a switch. |  |
| `EFX-006` | Image effects | Blur, sharpening, brightness, contrast, saturation, hue, pixelation, inversion and outlines applied to images on the task pool before they become textures, opening with a light blur and livelier colors beside the picture and the sprite as they are. |  |
| `EFX-007` | Backdrop blur | A region drawn with "drawGlass" and only a "blur", which blurs the moving landscape, the knight and the floating orbs behind it this frame, follows the cursor or stays pinned, with its radius, corners and size on sliders and the passes of the frame in the status. |  |
| `EFX-008` | Glass | A bar, a card and a round lens at the cursor of glass that blur, saturate, tint, light their rim and bend their edge, with every value on a slider, over a panel, a card and a dialog of the interface with "glass = true", which draw as plain surfaces while the system asks for reduced transparency. |  |
| `EFX-009` | Effects of your own | The shaders "glass-mosaic" and "glass-lens" of "content/shaders/" on glass draws, which read what lies behind them with "haylen_backdrop": a mosaic of privacy glass and a lens at the cursor that magnifies the landscape and the mosaic, with the cell, the lines and the zoom on sliders. |  |
| `EFX-010` | Behind the trees | A character who walks among the trees of a meadow, on its own or under the player, in four panels side by side, or one at a time on a narrow screen: the tree fades, the tree turns to a dither around the character through a dithered mask, a round hole opens in the tree, or the hidden part of the character draws over the tree as a flat silhouette through a mask of the tree. |  |
| `EFX-011` | Distance field | Three turning crates, a pillar and an orb at the cursor that "newDistanceField" measures every frame, drawn with "drawDistanceField" as soft shadows from a lamp that circles them, a glow, an outline and a fill, with the shadows on a switch and their softness, the glow radius and the outline width on sliders, while drops of water that "setCollisionField" gives the same field fall and bounce off every shape, which a press stops turning. |  |

#### Scenes and transitions (SCN)

The scene stack with every transition effect, custom effects, loading with progress and errors, every hook, transparent overlays and loading screens. The tests are in `source/categories/scenes/`. The codes `SCN-006` and `SCN-007` are retired and never used again, since the Events and Tween tests show the game pause with its process modes and the loading test shows a loading screen.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `SCN-001` | Transition gallery | Every built-in effect, with pickers for the direction, the easing, the duration and the color. |  |
| `SCN-002` | Custom effect | A transition effect written in Lua that draws both scenes itself. |  |
| `SCN-003` | Loading and errors | A fade as the loading screen, a custom loading view with progress, preloading and a failing load routed by a listener of "sceneLoadFailed". |  |
| `SCN-004` | Stack and hooks | Push, pop, replace and "popTo" with the stack and every scene hook, from "load" to "unload", shown on screen. |  |
| `SCN-005` | Transparent overlays | Overlay scenes that let the scenes below keep rendering while only the top one updates. |  |

#### Shaders (SHD)

Custom fragment shaders compiled into ".shader" files: materials on sprites and text, uniforms from tweens and textures, post-processing chains and hot reload. The tests are in `source/categories/shaders/`. The code `SHD-008` is retired and never used again, since the other tests draw the shaders of the library.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `SHD-001` | Sprite materials | Dissolve, outline, hit flash, wave distortion, palette swap, hologram, pixelation and rainbow shaders on painted sprites. |  |
| `SHD-002` | Uniforms with tweens | Shader values driven by tweens, yoyos, elastic curves and a timeline. |  |
| `SHD-003` | Textures as uniforms | A material that reads a gradient and a pattern texture, including a live render target. |  |
| `SHD-004` | Post-processing chain | The built-in vignette followed by custom blur, color grading and tube screen passes over a canvas. |  |
| `SHD-005` | Shaders on text | Rainbow, dissolve and flash materials on text drawn from its distance field. |  |
| `SHD-006` | Hot reload | How a development run recompiles and reloads a shader while the app keeps running. |  |
| `SHD-007` | Shader load time | Every shader of the category loaded in the background and drawn at once, with the time of the files and of the first frame on the graphics API of the platform. |  |

#### Video (VID)

Video files decoded by the decoder of each platform into a texture that sprites and the UI draw, with their sound through the mixer. The tests are in `source/categories/video/`, and the clip in `content/video/`, which `tools/video/generate-content.py` draws.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `VID-001` | Video playback | A clip that plays, pauses, seeks, loops and changes its rate and volume, drawn as sprites and as an image of the UI, with its sound on the music bus. | linux, headless |

### Graphics 3D

#### 3D graphics (G3D)

Render worlds of meshes and lights drawn through 3D cameras into views among the canvases of 2D. Every test is a small demo on the base `harness/stage3d.lua`, where the person turns and moves the camera, drags the markers of the handles, such as the sun, a lamp or a ball, through the world, acts with a tap or the action button and changes the feature live with the controls beside the play area, by mouse, touch, keyboard, gamepad or TV remote, while the code card follows the values on screen. The base keeps the devices in `harness/stage-input.lua`, apart from the methods that a test adds, and while the automatic run plays a test it drags every handle with a press, moves it with the stick and drags an arrow of its gizmo, so an unattended run takes each handle through what a person does with it. The tests that compare a camera effect with the view without it draw both sides of a line that the person drags through `wipe-stage.lua`. The tests are in `source/categories/graphics-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `G3D-001` | Render worlds | Rings of turning cubes in opaque, masked and blended materials, moved from a float buffer in one call, which the person drags across the floor and out of the view, with the count of cubes, their speed, the layer of the glass cubes and a tap that gives a cube the next material, and the instances that the camera draws, those it skips and the draw calls of the frame. |  |
| `G3D-002` | Lights | Rows of plastic and gold spheres from smooth to rough under a sun, a sky over the ground, a lamp and a spot that the person drags, each on or off, with the brightness of the lamp, a tap that puts the lamp on the floor, each curve of tone mapping, and the lights that the view takes and those it cuts. |  |
| `G3D-003` | Material textures | A panel of tiles on a wall whose normal texture bevels each tile, whose metallic and roughness texture polishes the tiles and roughens the grout, whose occlusion texture darkens the grout and whose emissive texture lights a strip, under a lamp that the person drags or taps onto the panel, with each texture on or off, the scale of the normals and the strength of the glow. |  |
| `G3D-004` | Shadows | Spheres and boxes on a floor casting the shadows of a sun, a spot light and a lamp that the person drags, each on or off, through one to four cascades and a shadow distance of the sun, with a glass box that casts none, crates that a tap puts on the floor, and the tiles of the shadow atlas that the frame drew. |  |
| `G3D-005` | First-person view | A room that the person walks with a tool held in front of the camera, drawn by a camera with a field of view of its own that clears only the depth, so it never sinks into a wall, or drawn with the world, where it does. |  |
| `G3D-006` | Stereo view | A row of pillars and a turning box seen with two eyes set apart by a slider that meet at the box, the nearest pillar or the farthest one while the view turns, laid out side by side, top and bottom, in red and cyan, in alternate columns or in alternate rows, with either eye first. |  |
| `G3D-007` | Logarithmic depth | Pairs of panels a gap apart from 50 meters to 50 kilometers away behind a near signpost, seen from a camera whose far plane lies 100 kilometers away, whose depth spreads by the logarithm of the distance or runs as standard depth, with a near plane of a centimeter, ten centimeters or a meter and a gap of 10 centimeters, 50 centimeters or 5 meters. |  |
| `G3D-008` | Ambient occlusion | A corner of a room with boxes, a stack and spheres under the sky, without ambient occlusion on the left of a line the person drags and with it on the right, with a ball and a box to push against the walls and each other, and the radius, the strength and the method of the occlusion to set. |  |
| `G3D-009` | Rectangle lights | A glowing panel over a floor of three strips, rough, polished and in between, and a copper sphere, which the person drags over the floor, sizes, raises, turns, tilts, brightens and turns off, so its highlights keep its shape on the polished strip and soften into a broad glow on the rough one. |  |
| `G3D-010` | Tone mapping and grading | Glowing panels from a quarter of white to 32 times white next to colored spheres under a sun that the person drags, through one curve of tone mapping on the left of a line and another on the right, among the curves of the engine and a soft curve that a shader of the test project adds, with the look of AgX, a grading of the right side and the exposure in stops, manual or automatic. |  |
| `G3D-011` | Contact shadows | Blocks, a ball and thin posts on a floor under a sun that the person drags low, without contact shadows on the left of a line and with them on the right, with the ball to roll, the length and the thickness of the rays and the shadow maps on or off. |  |
| `G3D-012` | Reflections of the screen | Glowing pillars, turning cubes and a glowing orb that the person drags on a polished dark floor, without the reflections of the screen on the left of a line and with them on the right, with the roughness of the floor, the most rough surface reflected and the distance of the rays to set. |  |
| `G3D-013` | Global illumination of the screen | A white room with two colored walls and a box under a spot light, without the global illumination of the screen on the left of a line and with it on the right, with the spot, the patch it lights and the box to drag, the colors of the walls, the distance of the rays and the brightness of the spot to set, on the modern tier, while the portable tier keeps the light of the sky alone. |  |
| `G3D-014` | Queues and backgrounds | A pedestal with a clay box, a glass ball and a wall in front of a painted sunset that the camera shows behind its surfaces by each fit of its background image and at the brightness the person sets, a gold marker that the person drags behind the wall, where it shows through in the overlay queue or hides with the world, and a depth prepass that adds a pass and changes nothing that shows. |  |
| `G3D-015` | Antialiasing | A fence of thin posts, a row of wires and a turning frame of thin bars in front of a bright sky, side by side with one sample and no antialiasing and with temporal, fast approximate, subpixel morphological with or without its diagonal search or no antialiasing, one sample or four, at half, native or twice the resolution, with a frame that the person drags and turns faster or slower and a ball sent where the person taps, teleported or moved with motion. |  |
| `G3D-016` | Bloom and glow | Neon tubes, glowing panels from 2 to 40 times white, a polished ball and a glowing orb that the person drags across the floor at night, whose bright light spreads a glow through a bloom of the camera with the intensity, the threshold and the levels that the person sets, or none, around an orb as bright as the person sets. |  |
| `G3D-017` | Lens flares | A low sun that the person drags behind and between the tall pillars of a portico and a lamp on a post that the person moves, whose lights scatter the glow and the ghosts of a lens along the line through the middle of the view, which fade while a pillar hides a light, with the default or warm elements at the intensity and the radius of what hides a light that the person sets, for each light or none. |  |
| `G3D-018` | Light shafts | A low sun that the person drags across a hazy sky behind a colonnade under a pergola of beams, whose light casts rays through the gaps between the pillars and the beams, with the intensity, the radius of the glow and the length of the shafts that the person sets, or none. |  |
| `G3D-019` | Tiled captures | A garden of stones, posts and glowing lanterns under a low sun, with a lantern that the person moves, captured at twice or four times the size of the view in tiles that the device picks or of 512 or 256 pixels, with a loupe that shows the part of the capture that the person taps at the pixels of the capture, and the count of its tiles and what the capture changed. |  |
| `G3D-020` | Transparency | Three tinted panes of glass that overlap at the same distance in one steady order, two panes that cross, a glass ball that the person drags, which shows its far side through its near side, a ghost of crossing boxes that the person drags, which fades as one solid shape or shows its inner parts, and green balls that fade by a slider through hashed alpha, a cut mask or blending, sorted or with weighted transparency, with temporal antialiasing or none. |  |
| `G3D-021` | Glass and refraction | A ball of glass that the person rolls over a floor of tiles in front of a row of colored bars, which it bends, blurs and tints as glass, water, diamond, thin glass or frosted ice, with the index of refraction, the thickness, the roughness and the tint that the person sets, and whose shadow lets the light through, tinted as the glass is. |  |
| `G3D-022` | Primitives and mesh tools | A shelf of the solids that the generators make, from a box and a rounded box to a torus knot, a teapot, a turned vase and an extruded star, as they come, simplified to a quarter of their triangles or smoothed by one step of subdivision, with the triangles of the shelf. |  |
| `G3D-023` | Camera controls | A plaza of pillars around a rolling ball seen through an orbit control, a fly control, a follow control whose arm pulls in before a pillar hides the ball, or a rail that circles the plaza and watches the ball, with a shake on demand and a smooth transition at each change. |  |
| `G3D-024` | Picking and levels of detail | A field of rocks whose three levels of detail draw in green, yellow and red, named in a legend, a beam that sweeps the field from a post the person drags and lights the rock it hits with a marker on its surface and a caption of its level, with the bias of the levels and a draw distance that leaves out the far rocks. |  |
| `G3D-025` | Camera effects | A colonnade of spinning lanterns at dusk, through a depth of field that keeps its middle sharp with round or six-bladed bokeh, a tilt-shift miniature, the motion blur of the lanterns, a zoom or spin blur, or a lens with chromatic aberration, distortion, a vignette and film grain, which reduced motion keeps still. |  |
| `G3D-026` | Surface shaders | A pool and a ball of lava drawn by a surface shader of the test project, whose crust drifts over glowing cracks and whose surface heaves, next to a ball of the standard surface, with the time of the world running, slowed or held still and the glow bright, dim or cold. |  |
| `G3D-027` | Water | A sea of Gerstner waves, calm, choppy or stormy, over a sandy floor, with foam on the sharp crests, blended or passing its light through, and a buoy that rides and leans with the waves that show. |  |
| `G3D-028` | Foliage and impostors | A meadow of thousands of blades of grass drawn as one batch that sways in a breeze or in gusts or stands still and parts around a rolling ball, in front of a ring of far trees drawn as impostors that show the view of the tree that faces the orbiting camera. |  |
| `G3D-029` | Particles and trails | A fountain of sparks that add their light, in a stream or in bursts, a column of smoke that fades softly into the ground or cuts into it, a comet whose trail faces the camera and a kart whose wheels leave marks that lie flat on the ground. |  |
| `G3D-030` | Terrain | Hills of noise with a ridge of cliffs drawn as chunks whose detail follows an orbiting camera, painted with grass, a dirt path with pebbles and rock that blend by their heights, with the cliffs textured along the axes of the world or from above and the tiles stochastic or repeated. |  |
| `G3D-031` | Skinned and morphed meshes | A garden of tentacles under the sun of the stage, each a tube that a chain of six bones sways in a wave and two morph targets swell at its bulb and pinch at its waist, deformed on the GPU by the palette and the weights of each instance, one, 16 or 64 of them, with shadows that follow their pose. |  |
| `G3D-032` | Shadow atlas | A hundred spot lights that hang in a grid at night and cast the shadows of the blocks under them from tiles of one atlas, which follow how much of the screen each light covers and which the atlas keeps while nothing changes, with a block that bobs or every spot that sways, and the tiles that the frame drew and kept. |  |
| `G3D-033` | Shadow filters | The shadow of a leaning plank and of a ball on a pole, close in four panes under spot lights that filter it with PCF, PCSS, VSM and EVSM, with the size of the source of the light, the blur of the variance filters and a sun that filters its shadows as the spot of its pane does. |  |
| `G3D-034` | World anchors | Names over three walkers that circle a wall, which shrink as they walk away and fade, hide or keep showing while the wall covers them, and an objective marker that keeps to the edge of the view with an arrow toward it while the camera looks away. |  |
| `G3D-037` | Several views | Two cars that drive around a ring of pillars, seen on a split screen with a camera that follows each car, through a picture in picture whose small view looks behind the red car, or with a minimap that a camera above the ring draws into a render target every frame, every half second or every two seconds. |  |
| `G3D-038` | Mirrors, refractors and portals | A mirror on a wall, a pool whose water shows its floor closer than it lies, or a door whose portal opens onto a garden far away, seen from a camera that the person turns, each surface showing the view that a camera of its own draws into a render target. |  |
| `G3D-039` | Group cameras and panoramas | A courtyard of colored pillars seen through three panes of a group camera that prepares the courtyard once for all three, or captured in every direction into a cube, an equirectangular or a stereo panorama, which a board in the courtyard and a sprite both show. |  |
| `G3D-040` | Transform gizmo | A small editor on the stage, where the person picks a crate, a lamp or a gate and moves, turns and scales it with the transform gizmo, along the axes of the world or of the object and free or snapped to a grid and to angles, with the view gizmo in the corner that turns the camera along an axis and a handle of the test that drags the reach of the lamp, which a ring on the plinth shows. |  |
| `G3D-041` | Raw shaders | A hologram globe whose bands scroll up over a projector and a blob of two balls that melt together and part, each drawn by a raw shader that writes its own vertex and fragment stages, the blob marching its rays and writing its depth, so it casts its shadow, takes the ambient occlusion of the stage and an outline, with the time of the world running or held still. |  |
| `G3D-042` | Post materials | A ball, a ring, a crate and a glowing lamp on the plinth, without post materials on the left of a line that the person drags and with them on the right, where soft scanlines that a shader of the test project draws at the stage of the display darken the colors after the tone mapping and a posterize at the stage of the output rounds the colors of the screen to a few even steps, with the strength and the count of the scanlines that the camera gives the material and the levels and the dither of the posterize to set. |  |
| `G3D-043` | Effect masks | A ball, a crate and a ring on the plinth under soft scanlines or a posterize that a mask of the post chain of the camera limits to the instances of a layer or a stencil, or with the mask inverted to every other pixel, with the effect and the mask to pick. |  |
| `G3D-044` | Depth transitions | A ball, a crate and a column on the plinth of the test and a ring, a cone and a tall block on the plinth of a scene of their own, pushed and popped through a transition of 3D, a depth blend, a depth wipe with a glowing edge or a depth dissolve, so the nearest surfaces of each set come in first and the backdrop last, with the transition and the color of the wipe to pick. |  |
| `G3D-045` | Effects of the app | A ball, a ring, a crate and glowing lamps that stand deeper and deeper on the plinth, without post materials on the left of a line that the person drags and with them on the right, where a glow that a shader of the test project draws at the stage of the lens in three passes, two of them on an image of a quarter of the size, spreads the light of the lamps and a depth fog at the stage of the display reads the depth and the normals of the view to haze the far surfaces and frost the tops that face up, with the effects to pick, the threshold, the strength and a pulse of the glow that a tween animates, and the density, the start and the frost of the fog to set. |  |

#### 3D materials (M3D)

The standard material of 3D in detail, `Material3D` of `haylen.graphics3d`: handles that share one material and the properties of its surface, and alpha masks on surfaces seen from both sides. Every test is a small demo on the base `harness/stage3d.lua`, where the person turns and moves the camera, acts with a tap or the action button and changes the material live with the controls beside the play area, by mouse, touch, keyboard, gamepad or TV remote, while the code card follows the values on screen. The tests are in `source/categories/materials-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `M3D-001` | Shared materials | A ball and a knot that draw with one material and a teapot with a material of its own, where a tap picks a material, an outline marks every solid that draws with it, and its color, metallic share, roughness, glow and model change on every solid that shares it at once. |  |
| `M3D-002` | Alpha masks and both sides | Two wooden screens of round holes that draw with one material, one with its front and one with its back toward the camera, with the alpha mode, the cutoff that sizes the holes in the screens and in their shadows, and both sides to set. |  |

- `M3D-001` adds the ball and the knot with one material in their `materials` and the teapot with another, and a tap picks a material through `world:raycast` of pickable meshes, comparing the material of the hit instance with `==`. Each control writes one property of the picked material, `baseColor` with the same `emissiveColor`, `metallic`, `roughness`, `emissiveStrength` or `model`, and the `outline` of every instance that draws with it marks the pick. The status reads that the ball and the knot hold the same material and the teapot another.
- `M3D-002` draws both screens as quads of `graphics3d.primitives.quad` with one material, whose `baseColorTexture` the test paints: wood whose alpha grows from 0 in the middle of each cell to 1 at its corners, so the `alphaCutoff` of the mask sets the size of every hole. The right screen turns half a turn, so its back faces the camera and draws only with `doubleSided`. The stepper sets the `alphaMode`, and the masked screens cut the shadows of the sun of the stage too.

#### 3D lighting (L3D)

The lights of a render world in detail, `LightInstance3D` of `haylen.graphics3d`: the cones and the ranges of spot and point lights and the biases that keep their shadows clean. Every test is a small demo on the base `harness/stage3d.lua`, where the person turns and moves the camera and drags the markers of the handles through the world, by mouse, touch, keyboard, gamepad or TV remote, while the code card follows the values on screen. The tests are in `source/categories/lighting-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `L3D-001` | Spot cones and ranges | A spot light and a lamp over the plinth at dusk, which the person drags, with the inner and the outer angle of the cone of the spot and the range of both lights to set, and rings on the plinth where the cone starts to fade, where it ends and where the reach of the lamp meets the plinth. |  |
| `L3D-002` | Shadow bias | A slanted roof, a crate and a thin plank under a low sun that the person drags, with the depth bias and the normal bias of its shadows from none, which fills the lit faces with the stripes of shadow acne, to so much that the shadows come loose from what casts them, and a button that brings the defaults back. |  |

- `L3D-001` takes the rig of the stage, hides its sun and dims its sky, and sets `innerConeAngle`, `outerConeAngle` and `range` of the spot and `range` of the lamp from the sliders. An inner angle past the outer one pushes the outer one out first, and an outer angle inside the inner one pulls the inner one in first, so every write keeps the cone valid. The rings lie where the cone meets the plinth, at the height of the spot times the tangent of each angle, and where the sphere of the range of the lamp meets the plinth, and a ring hides while its light falls short of the plinth.
- `L3D-002` takes the sun of the rig with one cascade over 8 meters, so each texel of its shadow map stays small, and sets its `shadowBias` and `shadowNormalBias` from the sliders, while its handle moves it across the sky around the middle of the scene. The button brings both back to 1, the values that a light starts with.

#### 3D effects (E3D)

The particles of 3D in detail, `Emitter3D` of `haylen.particles3d`: the shapes and the spaces that emitters emit from and the forces that move the particles. Every test is a small demo on the base `harness/stage3d.lua`, where the person turns and moves the camera and drags the markers of the handles through the world, by mouse, touch, keyboard, gamepad or TV remote, while the code card follows the values on screen. The particles of both tests share `glow.lua`, a soft round dot of the particle surface shader whose light adds to what lies behind it. The tests are in `source/categories/effects-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `E3D-001` | Emitter shapes and spaces | An orb that circles over the plinth and emits slow glowing particles from a point, a sphere, a hemisphere, a box, a cone or a ring of the size and the angle that the person sets, which stay where they were born in the space of the world or travel with the orb in its own space. |  |
| `E3D-002` | Forces on particles | A nozzle that the person drags across the plinth, which sprays glowing particles up in a cone under the gravity, the wind, the drag, the lifetime and the share of its velocity that the person sets, with a burst on top of the stream. |  |

- `E3D-001` gives one emitter its `shape`, `radius`, `size`, `angle` and `space` with `emitter:setOptions`, moves its `position` with the orb in every frame and writes its particles with `emitter:writeTo` into the batch of one quad. The particles move slowly and live briefly, so the cloud of fresh particles draws the shape, and the toggle holds the orb still, where both spaces look alike.
- `E3D-002` sets the `gravity` of the emitter with the wind along `x`, its `drag`, its `lifetime` and its `inheritVelocity` with `emitter:setOptions`, so the particles that live keep what they picked and the new ones take the new values. The button calls `emitter:burst`, and the handle drags the nozzle, whose motion the emitter passes on to its particles by the share that the person sets.

#### 3D animation (A3D)

Clips and their players, clip editing, skins bent on the CPU with matrices and with dual quaternions, morph targets, animators on 3D nodes, bone attachments and crowds of pose batches. Each test shows its scene in 3D through the 3D renderer, with a camera in perspective that the person turns by dragging or with the right stick and moves closer with the wheel, a pinch, Z and X or the triggers, and the controls beside the play area change the clips, the poses and the weights live, which the code card follows. The tests are in `source/categories/animation-3d/`, with the character `buddy.glb` in `content/animation-3d/`, which the tool `tools/animation-3d/write-buddy.py` writes with its skeleton, skin, vertex colors and the clips `idle`, `walk` and `wave`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `A3D-001` | Clips and players | A jelly cube that hops around lily pads by one clip of position, turn, squash, glow, mood and landing tracks made in Lua, played forward, backward, in a loop, once or back and forth, with the interpolation, the speed and the time set live and the pads dragged. |  |
| `A3D-002` | Clip editing | A paper plane on a figure eight baked at 60 keys a second next to the same clip trimmed, joined with a loop, resampled, optimized, compressed or made additive and added by a weight over its reference pose, with the keys of each curve, its memory and its gap from the original. |  |
| `A3D-003` | Skins on the CPU | A character of a glTF file that plays its clips while the person twists and bends its forearm and moves a ball its head follows, bent by blended matrices next to dual quaternions, with its bones through the skin. |  |
| `A3D-004` | Morph targets | A blob whose jaw, smile, cheeks and squash are morph targets made in Lua, weighed by the person from below zero to past one, wobbled by a poke and played in turn by a talk clip, with the targets that the face expressions find. |  |
| `A3D-005` | Animators | Toy robots made of 3D nodes whose animator components play clips made in Lua on their head, arms, body and antenna by name, with the glow of the bulb read from a track and flashed by beep events, each robot picked by a tap and set, and cloned into robots that go on from its time. |  |
| `A3D-006` | Bone attachments | A wooden puppet whose skeleton is made in Lua and played by an animator, with every limb a rigid node that a bone attachment places at its bone, a flag that the person hands to another bone, lifts and turns by its offset, and a wave of the left hand that an additive layer fades in over any clip, next to the bones that the animator reports. |  |
| `A3D-007` | Crowds | A plaza of characters of one skin that a pose batch poses on the job system in one call, each looping a clip at its own time and speed, drawn as rigid pieces that follow the palettes of the batch, with the count, the clip and the spread of the speeds set live and the crowd stepped in time or scattered. |  |

- `A3D-001` builds one clip with `animation3d.newTrack` and `animation3d.newClip`: a `vec3` track of the position whose keys are the pads and the peaks of the hops, a `quat` track that turns the cube toward the next pad, a scale track that squashes it on each landing, a `light.intensity` track that a `ClipPlayer3D` reads with `player:value` to glow the firefly, a `string` track of the mood that steps the eyes, and an event `land` at each landing with the pad in its data, which `player:on('event')` turns into a ripple. The stepper picks the interpolation of the position, `linear`, `step`, `cubicSpline` with tangents that land and take off, or `bezier` with handles, and beads mark the keys along the curve. The sliders set the speed from -2 to 2 and the time, which follows the player while it plays, and the steppers set the loop, while a drag of a pad builds the clip again and keeps the time. The readout tells the time, the speed, the loop, the mood and the last landing.
- `A3D-002` bakes the flight of a paper plane at 60 keys a second and shows the original in the left pane and an edit of it in the right pane, played side by side: `clip:trimmed` with the range of the trim slider, `clip:joined` with a loop in the air, `clip:resampled` at the rate of its slider, `clip:optimized` within the tolerance of its slider, `clip:compressed` and `clip:toAdditive` against the reference time of its slider, played over a marker at the origin. Beads mark every key of the edited curve. The readout compares the keys, the memory, the duration, the events and the storage of the two clips, and for an optimized, compressed or resampled clip the largest gap of each axis from the keys of the original, which the check of the optimizer keeps within its tolerance.
- `A3D-003` reads the skeleton, the skin, the skin weights and the clips of `buddy.glb` with `animation3d.skeletonFromGltf`, `skinFromGltf`, `skinWeightsFromGltf` and `clipsFromGltf`, and bends two copies of its mesh on the CPU every frame with `weights:skin`, by blended matrices in the left pane and by dual quaternions in the right. A `Pose3D` samples the clip that the stepper picks, or stays at its rest, and the sliders twist the left hand and bend the left forearm through `pose:transform` and `pose:setTransform`, while the head turns toward a ball that the person drags or taps into place before `pose:computeModelMatrices`. A toggle shows the bones through the skin. The readout gives the thickness of the middle of the twisted forearm in each pane, which shows how matrices pinch the arm while dual quaternions keep its volume.
- `A3D-004` makes the morph targets of a blob with `animation3d.newMorphTargets`, each with the vertices it moves, their offsets and the offsets of their normals, and applies them with `targets:apply` into a dynamic mesh every frame. The sliders weigh the jaw, the two sides of the smile, the cheeks and the squash from -0.5 to 1.5, a tap pokes the blob into a wobble that a spring adds to the squash, and the talk toggle plays a clip of `animation3d.clipFromMorphSequence` through a clip player that steps through the targets. The readout lists the weights and the face expressions of `animation3d.faceExpressions` that `targets:find` finds among the targets.
- `A3D-005` gives each robot an `animator3d` component with `node:addComponent` and the clips `wave`, `nod` and `spin`, whose rotation tracks name the nodes of the robot, and the animators move those nodes in the update phase of the trees. Each clip also holds a `light.intensity` track of the bulb, which moves nothing by itself and which `animator:value` reads to glow a point light, and beep events that `animator:on('event')` turns into a flash, while `animator:on('complete')` tells when a clip of `once` ends. A tap picks a robot by a ray cast against its box, and the controls set its clip, speed, loop and pause. The clone button copies the picked robot with `node:clone`, whose animator shares the clips and goes on from the time of the original. The readout tells the robots, the nodes, the components, the clip and time of the picked robot and the beeps.
- `A3D-006` makes the skeleton of a puppet with `animation3d.newSkeleton`, gives it to an animator with `animator.skeleton` and plays clips made in Lua whose tracks name its bones, `march`, `wave` and `bow`. Every limb is a node with a `boneAttachment3d` component of its bone, which places it in the late phase of the frame, and a flag node follows a bone that the stepper picks, lifted and turned by the `offsetPosition` and `offsetRotation` that the sliders set through `component:set`. A toggle fades in, with `animator:fadeLayer`, an additive layer of a wave of the left arm that `animator:addLayer` puts over the clip with a mask of the arm, so the puppet marches, bows or waves with its right arm and waves its left hand at once. Lilac dots mark every bone through `animator:modelMatrix`. The person drags the puppet or taps the ground to walk it there, and the attachments follow through the node. The readout compares where the bone stands with where the flag stands, which the check keeps within a millimeter.
- `A3D-007` poses up to 120 characters of the skin of `buddy.glb` with `animation3d.newPoseBatch`: `batch:add` gives each its clip, time and speed, `batch:update` poses all of them on the job system, and `batch:readPalettes` writes their palettes into one float buffer. The render world has no skinned meshes, so the mesh is split once into one rigid piece for each joint, each triangle going to the joint that weighs the most on it, and each piece of each character is placed by the palette of its joint and its place on the rings around the fountain, all in one `world:setTransforms`. The slider sets the count, the stepper the clip or a mixed crowd through `batch:setClip`, the second slider how much the speeds spread through `batch:setSpeed`, and the buttons step every character in time or scatter them through `batch:setTimes`. The readout tells the characters, the joints, the pieces and the palette floats of one update, and the check compares the palette of the first character with the palette of a `Pose3D` of the same clip at the same time.

#### 3D nodes (N3D)

Trees of 3D nodes with their parents and world transforms, tags, finding and picking, components with their saves, clones as prefabs and many nodes moved at once. Nodes draw nothing by themselves, so each test places mesh instances of the render world at the world matrices of its nodes, through the module `node-meshes.lua` of `source/categories/animation-3d/`, in the colors of its `parts.lua`, under a camera in perspective that the person turns by dragging or with the right stick and moves closer with the wheel, a pinch, Z and X or the triggers. The models that primitives cannot make well, the hook of the crane, the plants, the windmill and the bird, are built in Blender by `tools/nodes-3d/write-models.py` into `content/nodes-3d/`, and `models.lua` of `source/harness/` turns each of them into a mesh with a material slot for each of its parts. The tests are in `source/categories/nodes-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `N3D-001` | Parents and transforms | A tower crane of 3D nodes that works by itself, whose turret, trolley and hook each change only their local transform while the parts under them ride along, picking up a crate with `reparent` that keeps its place in the world or its local transform, with a label on each part and the tree in the corner. |  |
| `N3D-002` | Tags, finding and picking | A garden of beds and plants as 3D nodes whose labels show their tags, where finding a tag rings its plants and lights the tag, a tap picks a plant through a ray cast and shows its path, key, tags and data, the water button adds a tag, the pull button destroys a plant until its key finds nothing and bed B turns off with its plants. |  |
| `N3D-003` | Components and saving | Two windmills in trees of their own, the left one turned by an animator component and the right one built from its saved components, with a label under each that says whether it turns and the game paused so each tree rests or turns as its process mode says. |  |
| `N3D-004` | Clones as prefabs | A lantern post made once and kept off as a prefab, shown as a ghost on its pedestal, cloned wherever the person taps from the prefab or from the last copy whose swing goes on from its time, under a street that slides and carries its copies or at the root where they stay, with a label on each copy and the counts of the events. |  |
| `N3D-005` | Many nodes | A flock of up to 6000 birds, each a 3D node under one flock node that turns by itself and carries them all, moved by one write and placed by one read of their transforms, with the update on the worker threads past 4096 birds and labels on the flock node and its first bird. |  |

- `N3D-001` builds the crane as a chain of nodes, the crane, its turret, its jib, the trolley on the jib and the hook under the trolley, from a lattice mast and jib, a counterweight, a cab, a hook block with its curved hook and two cables. The crane works by itself until the person moves a slider: the turret turns, the trolley runs along the jib through `trolley.x` and the hook goes down through `hook.y`, picks up the crate, swings it to another spot and sets it down. The sliders set the same local transforms and the size of the whole crane through its `scale`. A toggle sets `inheritRotation` and `inheritScale` of the hook, so it either keeps its own turn and size or turns and grows with the crane. The crate goes under the hook with `node:reparent`, keeping its place in the world with `keepWorld` or its local transform without it, which the check measures, and the button drops it through a tween of its `worldPosition`. A lamp under the jib turns toward the crate with `node:lookAt` and carries a spot light, and the person drags the crane by its handle. An anchored label on each part gives its local numbers, the label of the crate gives its parent and its world position through `node:toLocal`, and the tree in the corner shows which node holds the crate.
- `N3D-002` builds the garden with `tree:add` and `node:add`, three beds of tulips, sunflowers, daisies, shrubs and a tree, each plant with its `tags` and a `data` table that an anchored label over it shows. The test finds each tag in turn until the person takes a control, and `tree:findTagged` rings every plant of the tag and lights the tag in their labels, which includes the tag `watered` that the water button adds with `node:addTag` while it counts the watering in the data of the plant, and the check uses `tree:findTagged` and `tree:find` by a path. A tap casts a ray against the oriented box of every plant that is on and picks the nearest, whose label takes the color of the pick while the panel in the corner gives its path, key and data. The pull button destroys the picked plant with `node:destroy`, its `destroyed` listener counts it, and `tree:findByKey` finds nothing for its key afterwards, as the panel in the corner shows. The toggle turns bed B off, which hides its plants and leaves them out of the picking and the finding, and its `enabledChanged` listener logs it. The last button clears the tree with `tree:clear` and plants the garden again.
- `N3D-003` lists the component types of `componentTypes` of `haylen.nodes` with their properties, and gives the left windmill an `animator3d` component that turns its sails with a clip made in Lua, while the right windmill starts without one. The test saves and loads, pauses and resumes by itself until the person takes a control. The button saves the components of the left windmill with `node:saveComponents`, which the line under the code shows as plain values, and loads them onto the right one with `node:loadComponents`, which then gives its animator the clip that its saved `clip` names, and the check compares the properties of the two components. The toggle adds the component or takes it off with `node:removeComponent`, and the slider and the stepper set its `speed` and `loop` by name through `component:set`. Each windmill lives in a tree of its own, whose `processMode` the steppers set, and the toggle pauses the game with `haylen.setPaused`, so the label under each windmill says whether it turns or rests, while the test itself runs in the mode `always` and lets the pause go when it ends.
- `N3D-004` makes the lantern post once as a subtree with `tags`, `data` and an animator that swings its lantern, kept off with `enabled = false` so it neither shows nor runs, and a ghost of its meshes stands on a pedestal in its place. A tap on the ground clones it with `node:clone`, turns the copy on, moves it with `worldPosition` and numbers it in its data, and the first stepper clones the last copy instead, whose animator goes on from its time, as the check shows together with the copied tags and data. The second stepper puts a copy under the street node or at the root with the `parent` option. The street slides by itself until the person drags it, so the copies under it ride along and the copies at the root stay, and the label over each copy gives its number, what it was cloned from and whether it is a child of the street. The `childAdded` listener of the street and the `destroyed` listener of each copy count what joins and what goes in the panel in the corner, next to the lanterns that `tree:findTagged` finds, and the clear button destroys every copy.
- `N3D-005` makes every bird a node under the flock node and moves all of them every frame by one `tree:writeTransforms` of a float buffer of seven floats for each bird, its place on an oval of its own around the flock node and the rotation toward where it flies. Then `tree:update` computes the world transforms, on the worker threads once 4096 nodes or more changed, and one `tree:readTransforms` copies them into another float buffer, from which the test writes the matrix of each bird for one `world:setTransforms`. The flock node, marked by a ring and an arrow on a pole, turns by itself and the flock grows from 600 to 4800 birds and back until the person takes a control. The sliders set the count from 50 to 6000, the speed and the turn of the flock node, and the person drags the flock node by its handle, which carries every bird. The panel in the corner gives the three calls with the nodes they touch and where the update ran, the label under the pole of the flock node gives its children and its turn, the label of the first bird gives its local and world places, and the check compares the world place of the first bird with the place that `node:toWorld` of the flock node gives its local place.

#### 3D models (MDL)

glTF files of the project read with `haylen.gltf` and shown in 3D, with their meshes, materials, textures, samplers, cameras, lights, node hierarchy and animations, and the files that the reader refuses. Every test is a small demo on the base `harness/stage3d.lua`, where the person turns and moves the camera, drags the markers of the handles through the world, acts with a tap or the action button and changes the model live with the controls beside the play area, by mouse, touch, keyboard, gamepad or TV remote, while the code card follows the values on screen. The tests share `model.lua`, which turns a document into a tree of 3D nodes with a mesh for each primitive, a material for each material and a texture for each texture of the file, and the script `tools/models-3d/write-models.py` writes the files into `content/models-3d/`. The tests are in `source/categories/models-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `MDL-001` | Model files | One cottage as a single GLB file and as a `.gltf` file with its buffer and its picture of roof tiles beside it, side by side, which the person drags across each pane and reads again on the frame thread or in the background, with where the buffer and the picture of each file come from, its triangles and how long each read took. |  |
| `MDL-002` | Materials | A grid of 25 spheres of one file from plastic in front to metal at the back and from smooth on the left to rough on the right, under a lamp that the person drags over the grid and brightens and a sun that the person turns off, with a tap that picks a sphere and shows its material of the file and the material made from it. |  |
| `MDL-003` | Textures and samplers | Blocks of one file that show a small picture through the nearest and linear filters and the repeat and mirror wraps of their samplers, and a smiling sun in WebP with a gray PNG picture for readers without WebP, with the samplers of the file or the defaults of the engine, the WebP or the PNG picture, and a tap that picks a block and shows how its texture is made. |  |
| `MDL-004` | Cameras and lights | A campsite at dusk that brings its own point light of a campfire, spot light of a lantern and directional light of the moon, and three cameras, a wide one, a narrow one by the fire and an orthographic map, which the person looks through or leaves for the orbit by turning the view, with each light of the file on or off and the daylight back. |  |
| `MDL-005` | Node hierarchy | A crane whose turret, boom, arm and hook hang from each other, with lines of the tree of its nodes over it, where the person picks a part and turns it so every part under it follows, drags the whole crane by its base, and lets the hook inherit the rotation of the arm or hang straight down. |  |
| `MDL-006` | Animations | A windmill whose sails spin with linear keys, whose cap sways, whose sheep hops on a cubic spline and squashes as it lands and whose flag snaps with step keys, each animation of the file on an animator of its node, which the person pauses, plays at any speed forward or backward, loops, plays in ping pong or once, and starts again. |  |
| `MDL-007` | Broken files | Six files that the reader refuses, an accessor the file lacks, a buffer missing from the package, a buffer outside it, a node that is its own ancestor, pictures in AVIF and a picture named as a model, next to a cottage that reads, each read on the frame thread or in the background, with a red crate and the sentence of the reader in place of a refused model. |  |

- `MDL-001` reads `models-3d/cottage.glb` and `models-3d/cottage/cottage.gltf` with `gltf.read`, or with `gltf.readAsync` and `await` inside a task of the test, and builds each into the world of its own pane through `model.lua`, which makes a mesh of every primitive from `document:readAccessor` of its positions, normals and texture coordinates and from `document:readUnsigned` of its indices. A handle moves the root node of each model, so every node of the file follows it. The checks compare the counts of nodes, meshes and materials of both forms and read that the buffer of the GLB file is stored in the file itself while the buffer and the picture of the `.gltf` file are files beside it.
- `MDL-002` reads `models-3d/materials.glb`, whose material of each sphere has its own `metallicFactor`, `roughnessFactor` and `baseColorFactor`. The model turns the linear base color of glTF into the sRGB color of `graphics3d.newMaterial` with `m.fromLinear`, and a tap casts the ray of the view against a sphere around each ball to pick it. The card shows the material of the file of the picked sphere and the call that makes its material, and the status reads the values back from the material that draws.
- `MDL-003` reads `models-3d/textures.glb`, whose four textures share one picture through four samplers and whose fifth names a WebP picture through the extension `EXT_texture_webp` and a PNG picture as its own source. The model decodes each picture with `document:decodeImage` and makes its texture with `graphics.newTexture`, the filter from `magFilter`, the mipmaps from `minFilter` and the wrap from `wrapS`, or with the nearest filter and the clamp wrap of the engine once the toggle turns the samplers of the file off. The checks decode the WebP picture and the PNG picture of the file.
- `MDL-004` reads `models-3d/campsite.glb` and adds a light of the render world for every node of the extension `KHR_lights_punctual`, its color brought from linear to sRGB, its position and direction taken from its node every frame. Looking through a camera of the file gives the camera of the view the projection, field of view, orthographic size and planes of the camera of the file and places it at the world position and rotation of its node, while the orbit of the harness waits, and a turn of the view gives the orbit back. The sun and the sky of the harness stay low until the daylight toggle brings them back.
- `MDL-005` reads `models-3d/crane.glb` into a tree of 3D nodes, finds each part with `tree:find` by its path from the root, and turns it from the rotation of the file around the axis of its joint, so the world position of every node under it follows. The toggle sets `inheritRotation` of the hook. The overlay projects the world position of each node and of its parent with `camera:project` and draws the line between them, the picked part and the parts under it in the warm color.
- `MDL-006` reads `models-3d/windmill.glb` and its four clips with `animation3d.clipsFromGltf`, and adds an `animator3d` component on the node that each animation moves, so all four play at once in the update phase of the node trees and the instances take the places of their nodes as the frame draws. The controls set `paused`, `speed` and `loop` of the animator of the picked animation and set its `clip` again to start it over. A check reads that the sails turned in the first half second.
- `MDL-007` reads each file in `models-3d/broken/` and `models-3d/cottage.glb` once as it starts, and the checks pass when every broken file fails with a sentence that names it and the cottage reads. The stepper reads the picked file again in `pcall` with `gltf.read`, or with `gltf.readAsync`, whose promise resolves with `nil` and the sentence, and a refused file shows a turning red crate and its sentence on a plate at the top of the play area, while a file that reads shows its model.

#### Terrain (TER)

Terrains of heights of `haylen.terrain3d`, which the person sculpts, cuts holes in, asks about, scatters over and streams as tiles around a viewer. The tests that shape one terrain set a square of hills of 12 meters on the plinth of `harness/stage3d.lua` as a diorama, through `diorama.lua`, whose hills fade to the plinth at the border and whose grass takes the lines of the plinth every meter, so the lines drape over the hills and show their shape. Every test keeps the chunks of its terrain in the render world through `chunks.lua`, which adds an instance for each chunk that `selectChunks` picks for the camera and builds its mesh again only when the revision of the chunk changed, which the `Terrain` test of the 3D graphics tests takes too. The tests are in `source/categories/terrain-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `TER-001` | Sculpting | A square of hills on the plinth that the person raises, lowers, smooths and flattens with a brush of any radius, strength and falloff where a tap lands, and undoes and redoes stroke by stroke, while only the chunks that a stroke touched build their meshes again. |  |
| `TER-002` | Holes and queries | A square of hills where a tap cuts a hole or closes it, under a drone that the person drags, whose ray finds the ground through a ray cast of the terrain while a cone stands along the normal of the ground under it, and falls through to the plinth over a hole, where the terrain answers no height and no normal. |  |
| `TER-003` | Streamed tiles | A rover that drives a wide loop over a land of terrain tiles that stream around it, nearest first and a few in each frame, shaded in a checker, inside a load radius and an unload radius that the person picks and that rings over the rover show, with the speed of the rover to set. |  |
| `TER-004` | Scatter by density | A square of hills whose density map the person grows or clears with a tap, over which the terrain scatters rocks as one batch, with the spacing of the cells, the steepest slope, rocks that stand up or lean with the ground and a new seed to set. |  |

- `TER-001` applies `terrain:applyBrush` with the kind `raise`, `lower`, `smooth` or `flatten` at the point where `terrain:raycast` meets the ray of the tap, with the height of that point as the `target` of `flatten`, and keeps each `TerrainEdit3D` that it returns. Undo hands the last edit to `terrain:undo` and keeps the edit that it returns for Redo, which hands that one back the same way. A ring marks the last stroke at the radius of the brush, and the status reads the revision of the terrain and the meshes that the chunks built again.
- `TER-002` asks the terrain three questions under the drone in every frame: `terrain:raycast` of the ray straight down, `terrain:heightAt` and `terrain:normalAt`. The beam runs to the hit, or to the plinth without one, and the cone stands along the normal, red and upright over a hole. A tap applies the brush `hole` or `fill` at full strength, and a tap that falls through a hole lands on the plinth under it, so a hole closes where the person taps it.
- `TER-003` makes the land with `terrain3d.newTiles` and hands the place of the rover to `tiles:update` in every frame. It queues the tiles that the update wants, places two of the queue in each frame whose `tiles:isWanted` still holds, each made with `tiles:newTile` and filled with `terrain:setHeights` from one noise of the whole land, and draws the chunks of `tiles:selectChunks` with the green of the checker of their tile. The radii start the streaming again with new tiles.
- `TER-004` paints the first density map with the brush `density`, at a strength of 1 to grow it and of -1 to clear it, and places the rocks again with `terrain:scatter` whenever the revision of the terrain or an option changed. Each rock of the eight floats of the scatter, its position, its rotation and its scale, becomes a matrix of 16 floats, flatter along its up axis, and the rocks draw as one batch of `world:setBatch`.

### Gameplay 2D

#### Algorithms (ALG)

Path finding, spatial queries, procedural generation, geometry and game AI, each on a world you paint, drag or aim at. The tests are in `source/categories/algorithms/`. The code `ALG-013` is retired and never used again, since the scatter test spreads points with Poisson spacing.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `ALG-001` | A* on a grid | A* with its four heuristics, weighted A* and jump point search side by side on walls you paint. |  |
| `ALG-002` | Hex and isometric grids | Paths on hexagonal, isometric and staggered grids laid out like Tiled maps. |  |
| `ALG-003` | Waypoint graph | A* and Dijkstra over waypoints with weights, and doors that close. |  |
| `ALG-004` | Flow field | Hundreds of units heading to the pointer through one field computed on a worker thread. |  |
| `ALG-005` | Dijkstra and flee maps | Monsters that chase the player downhill on a Dijkstra map and others that flee on its flee map. |  |
| `ALG-006` | Hierarchical path finding | HPA* on a 256 by 256 map against A* and jump point search, with local updates. |  |
| `ALG-007` | Navigation mesh | A navigation mesh in tiles with funnel paths, an agent radius and crates that rebuild only the tiles they touch. |  |
| `ALG-008` | Crowd | Hundreds of agents avoiding each other with ORCA without a navigation mesh, with separation, alignment and cohesion. |  |
| `ALG-009` | Spatial structures | A spatial hash, a quadtree, an AABB tree and a k-d tree answering queries under the pointer. |  |
| `ALG-010` | Field of view | Symmetric shadowcasting on a grid, Bresenham lines and circles, and a visibility polygon. |  |
| `ALG-011` | Flood fill and regions | The paint bucket and the connected regions of a map, with union-find joining islands. |  |
| `ALG-012` | Scatter | Objects spread by area and density inside polygons, with exclusions, biomes and weights. |  |
| `ALG-014` | Cellular caves | Caves grown by a cellular automaton, or dug by drunkard walkers, on a worker thread. |  |
| `ALG-015` | Wave Function Collapse | Tile maps that follow adjacency rules, with tiles you pin in place. |  |
| `ALG-016` | Dungeons | Rooms and corridors from binary space partitioning or from random placement. |  |
| `ALG-017` | Mazes | Perfect mazes from the recursive backtracker, Prim and Kruskal, solved with A*. |  |
| `ALG-018` | Voronoi and Delaunay | Voronoi cells, the Delaunay triangulation and Lloyd relaxation of points you add. |  |
| `ALG-019` | Autotiling | Tiles picked from their neighbors with 4-bit masks, 47-tile blob masks and a Wang set. |  |
| `ALG-020` | Polygon booleans | Union, difference, intersection, exclusion, offsets and convex decomposition of polygons with holes. |  |
| `ALG-021` | Marching squares | Outlines traced from a field you paint, simplified with Ramer-Douglas-Peucker. |  |
| `ALG-022` | Splines | Catmull-Rom, Bezier and B-spline curves walked at a steady speed. |  |
| `ALG-023` | Behavior trees | Guards that patrol, chase what they see and rest, driven by behavior trees. |  |
| `ALG-024` | Utility AI | Villagers that weigh hunger, energy and fun with response curves. |  |
| `ALG-025` | Influence maps | Two armies spread their threat over a map and read it to advance or retreat. |  |
| `ALG-026` | Ray casts without physics | Rays against segments, rectangles, circles, polygons, chains, grids and spatial trees, with bounces and fans. |  |
| `ALG-027` | Overlap boxes | Fighters of two teams on a belt of depth rows whose punch boxes reach the other team within a depth band, with rests after every hit, without physics. |  |
| `ALG-028` | Conversation | A smith who greets once and then in variants, sells swords while the gold lasts, tells a rumor once, hands commands to the test and saves the walk to resume it. |  |
| `ALG-029` | Colors of a picture | The palette of a picture by median cut, the swatches an interface takes from it, its placeholder text decoded into a blurred image, and text that reads best on each swatch with its contrast. |  |
| `ALG-030` | Smoothing a noisy signal | A wave measured with noise and spikes, and the lines of the low-pass, moving average, median, Hampel and Kalman filters through it, side by side. |  |
| `ALG-031` | Placement | A set count of houses, trees and rocks placed on a worker thread by the rectangles, trunk circles and rock outlines they occupy, away from a lake and a road, with how many of each kind found no room. |  |

#### Audio (AUD)

Music, effects, buses, filters, positional sound, interruptions and many voices with sounds synthesized for these tests. The tests are in `source/categories/audio/`. The codes `AUD-007`, `AUD-010` and `AUD-012` are retired and never used again, since the voice limits test fills every voice, and the controls of the system that show what plays and the playback in the background are capabilities of plugins.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `AUD-001` | Music | Two streamed tracks with crossfades of any length, looping or played once, started partway, repeated from a loop start after an intro, paused, resumed and moved through with the cursor of their voice. |  |
| `AUD-002` | One-shot effects | Volume, pitch, pitch variation, pan, fades and the limit of voices of each sound. |  |
| `AUD-003` | Buses | The bus tree with volumes, mutes and process modes, and what the game pause stops. |  |
| `AUD-004` | Effects | Every filter, the delay and the reverb on a bus or on a voice, with tweened parameters. |  |
| `AUD-005` | Positional audio | Sounds in the world around a listener that follows the camera, with fade models, panning and Doppler. |  |
| `AUD-006` | Interruptions and lifecycle | Audio interruptions, route changes and app states as they happen, and what the background does to the sound. |  |
| `AUD-008` | Voice limits | A hundred coins with and without the limit of their sound, a line whose priority outlasts bursts that fill every voice, and a tone that stops and resumes quickly without clicks. |  |
| `AUD-009` | Loudness and output | Thirty explosions with the limiter of the master bus on and off, its threshold and the gain it takes away, and the state and latency of the output with the unlock of a browser. |  |
| `AUD-011` | Seeking a long track | A streamed Ogg Vorbis track of two and a half minutes that jumps to its end, back to its start, ten seconds either way and anywhere at once, with the time each jump took until the sound played on. |  |
| `AUD-013` | Spectrum and waveform | The spectrum of the music or of the whole output as bars on a scale of octaves and its newest samples as a waveform, from an analyzer effect with its size and smoothing. |  |
| `AUD-014` | Sound around the head | A crackling fire that circles the head of the listener, rises above and below it or passes close to the ears, through the responses of the ears or panned to the speakers, with the direction and the distance it plays from. |  |
| `AUD-015` | Synthesizer | A synthesizer that a script runs while it plays: plucked notes of a chosen wave from the keys or a melody, written into an audio stream once a frame and played through a low-pass filter, with the newest samples of the stream as a waveform and what every push took. |  |
| `AUD-016` | Effect chains | A melody through a chain of effects that a table of descriptions makes, a radio, a monster, a jet or an old console from compressors, distortion, pitch shift, flanger, chorus, gain and bitcrusher, with a sweep that tweens the named effect of each chain. |  |

#### Events (EVT)

Signals, the event bus, owners that end their listeners, scene scopes, the engine lifecycle, the pause, autoloads and classes. The tests are in `source/categories/events/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `EVT-001` | Signals | Connect, once, priority, deferred, blocking and disconnecting during an emit. |  |
| `EVT-002` | Owners | Listeners that disconnect by themselves when the object or GUI that owns them ends. |  |
| `EVT-003` | Event bus | Channels, filters, priorities, consumed events and events queued for the end of the frame. |  |
| `EVT-004` | Scene scopes | Listeners, timers, tweens, tasks and GUIs of a scene that all end when it unloads. |  |
| `EVT-005` | Lifecycle log | Every engine event as it happens: app states, scene loads and transitions, window, assets, objects and sockets. |  |
| `EVT-006` | Pause | A pause menu that stops the game, and the "paused" and "unpaused" hooks and events. |  |
| `EVT-007` | Autoloads | A player data singleton that lives through every scene, and an autoload added at run time. |  |
| `EVT-008` | Classes | The class helper "haylen.class" with inheritance, "super" calls, metamethods, "is" checks and mixins. |  |
| `EVT-009` | Diagnostics | The live counts of "events.topics()" and "signal.list()", and the counts around the collection of an owner. |  |

#### Input (INP)

The keyboard, the mouse, touches, gestures, gamepads with their motion sensors, the action map, remapping and touch controls. The tests are in `source/categories/input/`. The code `INP-009` is retired and never used again, since the action map, the touch controls and the players tests show every device driving the same actions.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `INP-001` | Keyboard | Keys held, pressed and released, modifiers, key events with repeats and the text typed with the layout of the platform. |  |
| `INP-002` | Mouse | Buttons, the wheel and the trackpad with their units and the scroll speed, the movement of a frame, cursor shapes, the modes of the mouse with their refusals, the raw movement of a locked mouse and a finger acting as the mouse. | tvos |
| `INP-003` | Touch | Up to ten fingers drawn with their id, phase, trail and time on the screen, and the mouse acting as a finger. | tvos |
| `INP-004` | Gestures | Taps, double taps, long presses and swipes, and pinches that zoom, turn and move a picture, with their thresholds. | tvos |
| `INP-005` | Gamepads | Eight live controllers with sticks, triggers and buttons labeled as each controller labels them, their connections, rumbles of both motors and the dead zone. |  |
| `INP-006` | Action map | Button, axis and vector actions bound to keys, mouse, gamepads and touch controls, and the last device used. |  |
| `INP-007` | Remapping | Rebinding the controls with key captures, kept in the preferences for the next launch. |  |
| `INP-008` | Touch controls | A touch stick in its fixed, floating and following modes and touch buttons that drive virtual inputs of the action map. |  |
| `INP-010` | Fixed steps | Presses counted in frames and in fixed steps at several time scales, where step edges count each press once, and a jump buffer that catches a press made just before landing. |  |
| `INP-011` | Players | A seat for the keyboard and touch and one for each of eight gamepads, each with an action map that reads only its own devices, joined with the start button of its gamepad. |  |
| `INP-012` | Commands | Sequence actions that press runs, a jump attack and specials from keys, gamepads and touch buttons that a sliding thumb presses in turn, with the kept move, its age, the facing and a freeze like hit stop. |  |
| `INP-013` | Replay | A run recorded on fixed steps with the state of its random generator and replayed in place of the devices, with a hash of every step that shows the replay matches. |  |
| `INP-014` | Gamepad motion | A ball that rolls with the tilt of a gamepad through the action map, the raw readings of the accelerometer, the gyroscope and the attitude of a gamepad, and the fingers on its touchpads. |  |
| `INP-015` | Stick focus | A compass of buttons whose focus the left stick moves in four directions, a push up with a sideways lean moving up, and the virtual controller of iPhones and iPads. |  |
| `INP-016` | Pens and hover | Strokes whose width follows the pressure of a pen in the ink it picks and whose shade follows its tilt, the point where a pen hovers above the screen with the lean of its top and the turn of its barrel, a list of inks that a pen scrolls as a finger does, and pads whose area turns the scrolling of pens off so a pen presses them at once. | tvos |
| `INP-017` | Autopilot | A virtual gamepad that the test writes in every frame, which flies a ship in loops through the action map and hears the rumbles that the app sends it, and a greeting that characters emitted one by one type into a text field. |  |

#### Physics (PHY)

Bodies, materials, sensors, joints and the ready-made ropes, bridges, ragdolls, vehicles, characters, grabbers, force fields, terrain, fracture and fluids of the physics world, the common problems of physics next to their solutions, and the physics of slingshots, cannons and thrusters. The tests are in `source/categories/physics-2d/`. The codes `PHY-017`, `PHY-031` to `PHY-034`, `PHY-037` to `PHY-047`, `PHY-053` to `PHY-055` and `PHY-057` to `PHY-063` are retired and never used again, since they built the mechanics of particular games from the bodies, joints and helpers that the other tests show, and the Stress tests measure many bodies.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `PHY-001` | Bodies and shapes | Boxes, circles, capsules, convex and concave polygons, segments and chains, dragged with a grabber. |  |
| `PHY-002` | Materials | Friction on a ramp, restitution of bouncing balls and density on a seesaw. |  |
| `PHY-003` | Sensors and contacts | A sensor zone that counts its visitors and the contact, hit and sensor events of the world. |  |
| `PHY-004` | Joints | Distance joints, hinges with a motor and limits, sliders, fixed, wheel, motor and filter joints. |  |
| `PHY-005` | Ropes | Chains of segments pinned in place or hung from bodies, which can be cut. |  |
| `PHY-006` | Bridge | A bridge of planks between two cliffs that bends under falling crates. |  |
| `PHY-007` | Ragdolls | Human figures with limited and stiff joints tumbling down the stairs and dragged over them by any limb. |  |
| `PHY-008` | Vehicle | A car on springy suspension driven with the keyboard, a gamepad or touch pedals over the hills, with the camera following it. |  |
| `PHY-009` | Explosions | Radial impulses with falloff and occlusion that scatter a tower of crates. |  |
| `PHY-010` | Destructible terrain | Ground carved and filled with bombs and tools, with its collision rebuilt chunk by chunk. |  |
| `PHY-011` | Fracture | Objects that break into Voronoi pieces where they are hit. |  |
| `PHY-012` | Liquids | A particle fluid poured into a tank where crates float or sink, stepped in C++ and drawn as metaballs. |  |
| `PHY-013` | One-way platforms | A character that jumps up through platforms, lands on them and drops through them. |  |
| `PHY-014` | Conveyors | Belts that carry crates with the tangent speed of their surface. |  |
| `PHY-015` | Ray and shape casts | Closest and all hits, filters, piercing, bounces, fans, shape casts, batches and picking. |  |
| `PHY-016` | Collision filtering | Categories, masks and groups that decide which bodies collide. |  |
| `PHY-018` | Debug drawings | The drawings of the debug module switched on and off: physics shapes and joints, sprite bounds with names, a drawer of the test and the overlay. |  |
| `PHY-019` | Tunneling | Fast balls and crates that pass through thin walls and floors on one side and stop with continuous collision and bullets on the other. |  |
| `PHY-020` | Tile seams | Boxes that catch on the joints between tiles made of one box each, next to the same tiles merged into one chain where they slide. |  |
| `PHY-021` | Slopes and steps | A dynamic capsule that slides down slopes and stumbles on stairs next to a character that stands on slopes and steps up stairs, both on the same input. |  |
| `PHY-022` | Moving platforms | Platforms that jump to their place every step and lose their loads next to platforms moved by velocity that carry crates, balls and a character. |  |
| `PHY-023` | Stretchy joints | A rope that stretches under a heavy weight next to one whose length limit holds, and a heavy chain that sags next to a stiffer one. |  |
| `PHY-024` | Sleeping | A pyramid that keeps the solver busy with sleeping off next to one that falls asleep, wakes where it is touched and costs almost nothing. |  |
| `PHY-025` | Smooth slow motion | One world drawn where its last step left it, moving in jumps in slow motion, and drawn interpolated between steps, gliding. |  |
| `PHY-026` | Bounces and hits | Bouncy balls from five heights that stop dead and report no hits under the default thresholds and keep bouncing with low ones. |  |
| `PHY-027` | Dragging | A ragdoll dragged up stairs by a target joint sized to one limb, which only scrapes it along, next to a grabber sized to the whole figure. |  |
| `PHY-028` | Top-down car | A car seen from above on a closed track that grips, drifts with the handbrake and pushes cones, driven with keys, a gamepad or touch. |  |
| `PHY-029` | Center of mass | Tall blocks with the center of mass where their shapes put it, which fall over, next to the same blocks with it moved low, which rock back upright. |  |
| `PHY-030` | Breaking joints | Shelves, a bridge and lamps whose joints break when their load passes their break force, with the force of each break shown where it happened. |  |
| `PHY-035` | Slingshot | A slingshot pulled back and aimed along its predicted path at stacked targets. |  |
| `PHY-036` | Cannon | A cannon aimed by angle and power that fires bullets at a tower, with recoil on its carriage and a count of hits. |  |
| `PHY-048` | Magnets | Radial force fields that pull or push only the steel crates by their mask, switched on and off and dragged with the pointer. |  |
| `PHY-049` | Planets | Planets that pull with inverse square force fields in a world without gravity, moons on orbits and ships launched from the pointer that orbit or crash. |  |
| `PHY-050` | Wind | Fans as directional force fields that push leaves, balloons and boxes alike, gusts that change their strength and a vortex for light bodies. |  |
| `PHY-051` | Water | A pool as a buoyancy force field where boats and logs float, an anvil sinks, crates float by their density and the flow makes currents and waves. |  |
| `PHY-052` | Soft bodies | Jelly blobs of a ring of small bodies on springy joints around a center, which squash on impact and recover and are dragged with a grabber. |  |
| `PHY-056` | Thrusters | A lander whose two thrusters push at points off its center, steered with keys, a gamepad or touch, with fuel, a landing speed and a sensor over the pad. |  |
| `PHY-064` | Collision report | Impacts that mark their points, normal and kept velocity with their speed and force, and crates at rest that show the force of their weight. |  |
| `PHY-065` | Playground | A room to try every value of a body and the world, with bodies dropped, grabbed, pushed and shot and a card that reads the chosen body. |  |
| `PHY-066` | Two worlds | Two planets with physics worlds of their own and bubbles of pull, where shots from a slingshot move to the world of the icy moon they reach. |  |
| `PHY-067` | Locks and air | Motion locks that hold a lift on its line, a sledge at its height and a turnstile on its pin, a thin sensor gate that counts shots too fast to stop in it in any step, and a wind field whose lift sails tilted plates. |  |
| `PHY-068` | Contact rules | A ramp of ice and a brick wall where crates grip the ice and ghosts stop at the wall, next to the same scene whose contact rules let the ghosts through the wall and make the crates slide. |  |

#### Procedural generation (GEN)

Worlds and critters made from a seed and drawn with shapes, whose legs, bodies and antennae bend on the chains of `haylen.animation2d`. The tests are in `source/categories/procedural-2d/`, with the stepping leg and its gait in `leg.lua` and the names made of syllables in `names.lua`. The codes `GEN-002` and `GEN-004` to `GEN-006` are retired and never used again, since the critters bend on the same chains.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `GEN-001` | World map | Islands from layered noise with biomes, rivers that run downhill to the sea, towns with generated names and roads that avoid water and mountains. |  |
| `GEN-003` | Critters | Bugs built from a seed with their bodies, colors, legs, antennae and wings, which scurry on legs that step in turns and flee the pointer. |  |

#### Tiled (TLD)

Tiled maps of every orientation with their layers, objects, properties, collision, spawning, y sorting, ray casts, worlds and maps built in code. The tests are in `source/categories/tiled/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `TLD-001` | Orientations | Orthogonal, isometric, staggered, hexagonal and oblique maps, with the cell under the pointer. |  |
| `TLD-002` | Infinite maps | A map stored in chunks that reach negative cells, panned with the pointer, the keys or a stick. |  |
| `TLD-003` | Tile animations | Water, lava, torches, coins and slimes whose tiles play their frames on map time. |  |
| `TLD-004` | Image layers | A sky, clouds, hills and the ground seen from the side that repeat across the view and scroll at their own parallax, with bushes of a tile layer passing in front. |  |
| `TLD-005` | Group layers | Nested groups that pass their offset, tint, opacity and parallax on to their layers. |  |
| `TLD-006` | Objects and templates | Every object shape and object templates with their overrides, picked under the pointer. |  |
| `TLD-007` | Properties | Custom properties of every type on the map, its layers, its objects and its tiles. |  |
| `TLD-008` | Collision | Physics bodies built from tile collision shapes and collision objects, with sensors and filters. |  |
| `TLD-009` | Spawning | Entities created from objects by factories keyed by object class. |  |
| `TLD-010` | Y sorting | A character walking behind and in front of trees, fences and lamps sorted by their feet. |  |
| `TLD-011` | Ray casts | Rays against the cells of a tile layer and the shapes of an object layer, without physics. |  |
| `TLD-012` | Worlds | A world file that places listed maps and maps found by a file name pattern. |  |
| `TLD-013` | Digging the collision | Walls dug and built with tile changes while balls bounce, with the merged collision loops traced again around each change. |  |
| `TLD-014` | Maps built in code | A map made in code with ground filled from a grid, water painted with a corner Wang set and its Tiled JSON. |  |
| `TLD-015` | Automapping | A garden painted with plain tiles that the rules of a rule map give shores, random decoration and slimes, with a new seed on every press. |  |
| `TLD-016` | Layer blend modes | A map built in code whose water layer lies over the ground with each of the thirteen blend modes of Tiled, from normal, add, multiply and screen to overlay, darken, lighten, the dodges and burns, the lights, difference and exclusion. |  |

#### Tween (TWN)

Tweens of fields, colors, angles and text, every easing curve, timelines, playback controls, time scales, process modes and native tweens of sprites and UI nodes. The tests are in `source/categories/tween/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `TWN-001` | To, from, by and fromTo | The four ways a tween picks its start and end values. |  |
| `TWN-002` | Nested and several fields | Paths into nested tables and vectors, and many fields in one tween. |  |
| `TWN-003` | Colors in RGB and HSV | The same color change blended through RGB and through hue, saturation and value. |  |
| `TWN-004` | Shortest-path angles | Angles that turn the short way around the circle, next to plain numbers. |  |
| `TWN-005` | Counters and typewriter | Whole-number score counters and text revealed one character at a time. |  |
| `TWN-006` | Easing gallery | Every easing family with its parameters, steps, cubic Bezier curves and curves by points. |  |
| `TWN-007` | Custom easing | Easing curves written as Lua functions. |  |
| `TWN-008` | Timelines | Append, join, insert, labels, pauses and callbacks placed in time. |  |
| `TWN-009` | Nested timelines | Timelines inside a timeline that repeats and yoyos as a whole. |  |
| `TWN-010` | Repeat modes | Restart, yoyo and incremental loops with a delay between them. |  |
| `TWN-011` | Playback controls | Play, pause, resume, restart, reverse, seek, complete and cancel from buttons. |  |
| `TWN-012` | Time scale | The speed of one tween and of a whole group of tweens by tag. |  |
| `TWN-013` | Ready-made tweens | Move, scale, rotate, fade, tint, jump, path, Bezier, blink, shake and punch on sprites. |  |
| `TWN-014` | Stagger | One tween on many targets, started from the start, the end or the center. |  |
| `TWN-015` | Overwrite mode | A new tween on the same fields takes them over, or fights the old one. |  |
| `TWN-016` | Scene and target lifetime | Tweens that end with the scene that owns them and with a target that is collected. |  |
| `TWN-017` | Process modes | Which tweens run while the game is paused, and tweens on real time. |  |
| `TWN-018` | UI node tweens | Native tweens of the offset, scale, opacity and tint of UI nodes. |  |
| `TWN-019` | Stress test | Thousands of native tweens on sprites with their count and the frame time. |  |

### Gameplay 3D

#### 3D audio (S3D)

Voices placed in a 3D world in meters, which a listener on the head of a figure, or on the camera, hears by their distance, their side, their cone and their motion. Every test is a small demo on the base `audio-stage.lua` over `harness/stage3d.lua`, with a figure whose left and right ears take the colors of the meters that the plate in the corner draws from `voice.spatialMix`, speakers or a car as the voices, handles that the person drags by mouse, touch, keyboard, gamepad or TV remote, controls beside the play area and a code card that follows the values on screen, while the checks compare the mix with the formulas of the guide. The tests are in `source/categories/audio-3d/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `S3D-001` | Circling voice | A small speaker that flies around the head of a listener at the height of the ears, whose left and right ear gains swing as it passes each side, with the radius and the speed of the circle and a ring that turns the head, which the swing follows, and the azimuth, the pan and the gain of each ear. |  |
| `S3D-002` | Distance falloff | A speaker on a stand that the person drags down a track marked every 5 meters in front of a listener, with the fade model, the reference distance, the maximum distance and the rolloff of the world, and a chart of the gain by distance with the speaker on its curve. |  |
| `S3D-003` | Sound cone | A speaker that plays toward the front while a listener walks around it or stands where the person drags it, with the inner angle, the outer angle and the outer gain of its cone, dots on the floor that draw the gain of every direction, and the angle of the listener from the axis. |  |
| `S3D-004` | Doppler effect | A car that hums down a road past a listener at the roadside, whose pitch rises while it comes and falls once it passes, with the speed of the car, a listener that the person drags closer to the road or away from it or the ears of the camera, and a chart of the pitch of the last seconds with the speed of sound. |  |
| `S3D-005` | Walls and rooms | A speaker that plays in a hall behind a wall while a listener walks along a path in front of it or stands where the person drags it, muffled by the share of the rays from the listener that the wall blocks, with the strengths and the smoothing of the occlusion and a zone of the hall that routes the music to a bus of early reflections and reverb. |  |

- `S3D-001` plays `pluck-loop.wav` with `audio.play` and a `position` in meters, which makes the voice a voice of the world, and moves it around the head every frame with `voice.position = m.vec3(x, y, z)`, while `audio.setListener` puts the listener on the head of the figure with the `forward` of the ring that the person drags. The sliders set the radius from 1 to 8 meters and the speed up to a full turn a second. The band over the view reads `left` and `right` of `voice.spatialMix`: a voice straight to the right plays only in the right ear, one in front or behind in both alike. The checks compare the `pan` of the mix with the sine of the azimuth, the pan rule of the world, every frame, and pass once each ear took the voice on its side.
- `S3D-002` sets the settings of the world with `audio.setSpatialization({space = 'world', ...})`, which keep apart from the settings of the plane of 2D, and restores them when it ends. The person drags the speaker down the track, picks the model, `linear`, `inverse` or `exponential`, and sets the reference distance from 0.5 to 5 meters, the maximum distance from 6 to 60 meters and the rolloff from 0.1 to 4. The chart draws the curve from `audio.distanceGain(distance, 'world')` with the reference distance in green, the maximum distance in red and the speaker as a dot at its distance and its heard gain. The checks compare the `gain` of the mix with the formula of the model written out in Lua and with `audio.distanceGain` every frame.
- `S3D-003` gives the speaker a `direction` and a `cone` through `voice.emitter`, with the angles in radians across the whole cone. The listener walks around the speaker and faces it, or stands where the person drags it, which stops the walk, and the sliders set the inner angle, the outer angle, which each push the other along, and the outer gain. Dots on the floor lie as far from the speaker as the gain of their direction, green inside the inner angle, yellow between the angles and red outside the outer angle. The checks compare the `gain` of the mix with the gain of the distance times the gain of the cone every frame, and pass once the listener heard the full gain inside the inner angle and the outer gain outside the outer angle.
- `S3D-004` gives the car its `velocity` with its place through `voice.emitter`, so the Doppler effect of the world, on by default with the speed of sound of 343 meters per second, shifts its pitch without measuring the motion, and the car drives around again from the far end without a jump of pitch. The slider sets the speed from 5 to 80 meters a second, the person drags the listener closer to the road or away from it, and the toggle hears from the camera through `camera:audioListener()`. The chart draws the pitch of the last 4 seconds around 1 under the speed of sound of `audio.spatialization('world')`. The checks compare the `pitch` of the mix with the formula of the guide every frame, and pass once the pitch rose while the car came closer and fell once it drove away.
- `S3D-005` adds a static wall to the physics world of the stage and `world:addSoundOcclusion` with the strengths and the smoothing of the sliders, which follows the voice of the speaker. After every step the occlusion casts five rays from the listener toward the speaker, and the share that the wall blocks sets `voice.occlusion`, so the music fades as the listener walks behind the wall and comes back past its edge. The toggle adds the hall with `audio.addZone`, a box around the speaker that routes its voice to the bus `hall`, whose `earlyReflections` and `reverb` effects make the room, and removes it with `zone:remove()`. The checks compare `voice.occlusion` with `occlusion:blocked(voice)` times the strengths every frame, and pass once the wall hid the speaker whole, once the listener heard it in the open and once the hall routed it to its bus.

#### Navigation and senses (NAV)

Agents that fly and swim through the open space of a world, and guards that see and hear what physics lets them. Navigation meshes baked from geometry, with paths, queries on the mesh, areas with costs and filters, obstacles that carve the mesh while it runs, links such as ladders, jumps and teleports, tiles rebuilt in the background and crowds of agents that avoid each other. The spatial structures of 3D, a spatial hash, an octree, an AABB tree, a BVH and a k-d tree, asked by boxes, spheres, frustums, rays and nearest queries, and the BVH of a mesh. Each test from `NAV-003` shows its scene in 3D on the plinth of the 3D stage, in the colors of its palette with a legend of what they mean, and the person drags the markers of its handles, taps the world or presses the action button, and changes the values of the scene with the controls beside the play area, which the code card follows. The tests are in `source/categories/navigation/`, with the drawing that they share in `nav-drawing.lua`.

`NAV-002` is a test of 2D and every other test of the category is a test of 3D, so the category sits in the section Gameplay 3D and its list marks every test with its dimension.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `NAV-001` | Flying and swimming | A bird and a fish find their way through a navigation volume, the bird over a ridge and under a floating rock, the fish only through the water, in 3D. |  |
| `NAV-002` | Sight and hearing | Guards that see the thief in their cones past the walls, hear the noise of a run, search where they lost it and forget it in time. |  |
| `NAV-003` | Navigation mesh and paths | A yard of walls, a pillar and a ramp up to a platform baked into a navigation mesh for the radius of an agent and a partition that the person picks, with the path between a start and a goal that snap to the mesh, in 3D. |  |
| `NAV-004` | Queries on the mesh | A walker that the person steers slides along the walls of a courtyard, a guard whose ray along the ground stops at the wall that hides the walker, the nearest wall of the walker and random points scattered around a spot or over the whole mesh, in 3D. |  |
| `NAV-005` | Areas and filters | A field of grass with a road, a pond and a door whose areas color the mesh, and the paths of three filters between a start and a goal: the shortest, a walker that pays the costs of grass and water that the person sets and a cart that keeps to the road, with a door that the person locks, in 3D. |  |
| `NAV-006` | Obstacles | A crate and a barrel that the person drags and turns through the gaps of a wall, and barrels that a tap drops, which carve the navigation mesh while its tiles rebuild in the background, with the path between two posts and three walkers that patrol between them going around, in 3D. |  |
| `NAV-007` | Links | A cliff that only a ladder, a jump down and a pair of teleport pads reach, links that the person turns on and off, and two walkers of a crowd that head for a goal the person drags or taps, one crossing each link on its own and one waiting for its climb, in 3D. |  |
| `NAV-008` | Tiles in the background | A field of crates split by a river, baked on the task pool in tiles of the size that the person picks, with a bridge that the person builds or takes down, which rebuilds only the tiles around it so the path crosses the river or ends at its bank, and the mesh saved as bytes and loaded back, in 3D. |  |
| `NAV-009` | Crowds | A gold group and a blue group of up to 240 agents that swap sides through each other around a ring of pillars, or gather in a formation around a spot that the person taps, with the count, the avoidance and the pushing apart that the person sets, in 3D. |  |
| `NAV-010` | Spatial structures | Three hundred floating boxes stored in a spatial hash, a loose octree, an AABB tree, a BVH or a k-d tree, asked by a box, a sphere, the frustum of a small camera, a ray or the nearest boxes around a probe that the person drags, with boxes that drift and the time of each query, in 3D. |  |
| `NAV-011` | Mesh BVH | A hilly terrain built in Lua under a bounding volume hierarchy of its triangles: a laser that stops on the exact surface and lights the triangle it hits with its normal, a ball that finds the closest point and the triangles it touches with a sphere or a box, a line of sight that hills block and the cells of a voxel grid that the beam crosses, with the height and the detail of the hills that build the hierarchy again, in 3D. |  |

- `NAV-003` collects the walls and the platform with `geometry:addBox`, the ramp with `geometry:addMesh` and the pillar with `geometry:addCylinder` into one `navigation3d.newSourceGeometry`, and bakes it with `navigation3d.buildNavMesh` for the agent radius and the partition, `'watershed'`, `'monotone'` or `'layers'`, that the person picks, which shows the polygons, the tiles and the time of the bake. The start and the goal snap to the mesh through `mesh:findNearest`, a tap picks the goal through a `spatial3d.newMeshBvh` over `mesh:triangles()`, and `mesh:findPath` draws the path with its length and whether it is partial.
- `NAV-004` moves a walker with `mesh:moveAlongSurface`, so it slides along the walls instead of passing through them, casts `mesh:raycast` from a guard to the walker, green while the way is clear and red with the normal of the wall that hides the walker, draws `mesh:findDistanceToWall` to the nearest wall, and scatters 32 points with `mesh:findRandomPointAround` around the walker or a tapped spot, or with `mesh:findRandomPoint` over the whole mesh, from a seeded random generator so the points repeat.
- `NAV-005` marks a road, a pond and a door with `geometry:addVolume` over a field of grass that `geometry:addMesh` adds with its own area, colors each polygon of the mesh by its area, and finds three paths with `mesh:newFilter`: the shortest, a walker whose `costs` of grass and water the person sets, and a cart that `excluded` keeps to the road. Locking the door excludes it from every filter, so the paths go around the wall.
- `NAV-006` bakes the yard with `obstacles = true`, so a crate added with `mesh:addObstacle` as a box that the person turns, a barrel as a cylinder and the barrels that a tap drops carve the mesh while it runs. Each change rebuilds the tiles it touches in the background, the status line counts the tiles that wait, and once `mesh.upToDate` turns true the test draws the mesh again and plans the path between the posts, which three walkers of a crowd patrol around the obstacles.
- `NAV-007` bakes a ladder up a cliff through `geometry:addLink` and adds a jump down, which goes one way, and a pair of teleport pads with `mesh:addLink`, which the person turns on and off with `mesh:removeLink` and `mesh:addLink`. A gold walker crosses each link on its own with `linkTraversal = 'automatic'`, and a blue walker with `'manual'` waits at the start of a link, which `crowd:linkEntries` lists, until the test calls `crowd:completeLink` a second later, as an app does after it plays a climb.
- `NAV-008` bakes a field of 40 crates with `navigation3d.buildNavMeshAsync` on the task pool in tiles of the size that the person picks, while the frame keeps drawing, and keeps only the latest bake when the person changes the size again. Taking the bridge down or building it again calls `mesh:rebuildAsync` with only the box around the bridge, so only the tiles there bake again and the path either crosses the river or ends partial at its bank. A button saves the mesh with `mesh:encode` and loads it back with `navigation3d.decodeNavMesh`.
- `NAV-009` runs two groups of up to 240 agents of `navigation3d.newCrowd` that swap sides through each other around a ring of pillars, or gather in a square formation around a tapped spot through `crowd:setTargets` with one float buffer. Each frame `crowd:step` moves them, `crowd:readPositions` and `crowd:readVelocities` read every agent in two calls, and `world:setTransforms` places every body in one more, so no frame calls Lua for each agent. The count, the quality of the avoidance and the pushing apart rebuild the crowd where the agents stand, and the status line shows the agents that move and the time of the step.
- `NAV-010` keeps 300 floating boxes in the structure that the person picks, `spatial3d.newHashGrid`, `newOctree`, `newAabbTree`, `newBvh` or `newKdTree`, filled with `structure:setAll` from one float buffer of bounds, or of spheres for the k-d tree. It asks the structure with `query` for a box, `querySphere`, `queryFrustum` for the frustum of a small camera at the probe, `raycast` toward the aim or `kNearest`, into one reused list, and lights the boxes it finds. With drift on the boxes move every frame through `world:setTransforms`, and the structure follows them with `setAll`, while the BVH refits with `refit` and the k-d tree builds again, and the status line times the move and the query.
- `NAV-011` builds a terrain of hills from a sum of waves into float buffers of positions and normals, draws it with `graphics3d.newMesh` and wraps its triangles in `spatial3d.newMeshBvh`. A laser casts `meshBvh:raycast` onto the exact surface and lights the triangle it hits with its normal, a ball finds `closestPoint` and the triangles it touches with `querySphere` or `queryBox`, which a dynamic mesh shows with `updateIndices` and its `drawRange`, `intersects` tells whether a hill blocks the line from the ball to the laser, and `spatial3d.traverseGrid` lists the cells of a voxel grid that the beam crosses. The height and the detail of the hills build the hierarchy again, and the status line shows its triangles, its nodes and the time of the build and of the queries.

#### Physics 3D (P3D)

Bodies and shapes, queries, joints, characters, vehicles, the physics of glTF files, the common problems of 3D physics next to their solutions, soft bodies, ragdolls, water and fracture. Each test shows its worlds in 3D through the 3D renderer, through the base `physics-view.lua`, which draws each body, soft body, wheel and sea as a mesh of its shape under a sky light and a sun with shadows, seen by a camera in perspective that looks down on the scene and centers it whole in the play area of any shape at every turn, while a test that compares a problem with its solution shows each world in a pane of its own, side by side or one above the other as the play area shows them larger, with cameras that turn and move together, which the person turns by dragging or with the right stick and moves closer with the wheel, a pinch, Z and X or the triggers, and the tests that drive a character or a vehicle take the keyboard, gamepads, remotes and touch controls, or move by themselves without input. In every test the person grabs and throws bodies and throws balls into each world, and the controls beside the play area change the values of the scene live, which the code card follows. The tests are in `source/categories/physics-3d/`, with the glTF file of `P3D-006` in `content/physics-3d/` and the models of the boats, the cargo and the vehicles, which `tools/physics-3d/write-models.py` builds in Blender into `water.glb` and `vehicles.glb` beside it.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `P3D-001` | Bodies and shapes | Bodies of every kind of shape that drop from a point the person moves onto a ramp, a kinematic paddle whose spin the person sets, and bodies that fall asleep once they rest, which the person grabs and throws. |  |
| `P3D-002` | Queries | A ray, a ball cast and a sphere that the person drags over a pile of crates and a sensor, which find the first body on the ray, where the ball first touches and every body the sphere overlaps. |  |
| `P3D-003` | Joints | A windmill on a hinge motor, a piston on a slider motor, a chain of point joints, a weight on a soft distance spring and a shelf on a fixed joint that breaks, each set live and pulled by hand. |  |
| `P3D-004` | Characters | A character that the world moves by its shape next to a rigid character that the solver moves, walked by the person on slopes, stairs, a lift and a crate. |  |
| `P3D-005` | Vehicles | A car, a motorcycle with its rider and a tank, each a tree of nodes whose vehicle component builds it, and a motorboat on a pond, all at their real size with models built in Blender, driven one at a time by the person over bumps, up a ramp and across the pond on ground of any grip. |  |
| `P3D-006` | Physics of glTF files | The colliders, bodies, materials, joint and trigger zone of a glTF file added to a world where its nodes stand, with the body of each node and its material to inspect and change. |  |
| `P3D-007` | Tunneling | Fast balls fired from the camera or a gun that pass through a thin wall in jumps of one step next to balls of linear cast that stop at it, at any speed and thickness. |  |
| `P3D-008` | Edges inside meshes | Crates launched toward a tapped point that hop over the edges between the triangles of a flat mesh next to crates that slide smoothly with enhanced internal edge removal. |  |
| `P3D-009` | Stacks | A stack with the passes and the top crate that the person picks, two passes and a crate fifty times heavier at the start, which drifts apart, next to a stack of ten passes and close masses, which falls asleep. |  |
| `P3D-010` | Stretchy joints | A chain of light links that stretches under a heavy weight next to one whose tethers hold it at its length under a pull, with the weight, the passes and the tethers set live. |  |
| `P3D-011` | Slopes and steps | A pushed body that slides back down a slope and stalls at a stair next to a character that stands on the slope and steps up the stairs, with the slope, the steepest slope and the step height set live. |  |
| `P3D-012` | Moving platforms | A platform that jumps to its place and drops its crates next to a platform moved by velocity that carries them, along a path, a speed and a reach set live. |  |
| `P3D-013` | Fast rotation | A rotor that the default max angular speed holds back next to one whose limit the person sets, both on a motor whose speed the person sets. |  |
| `P3D-014` | Scale and units | A crate built in centimeters, decimeters or millimeters that falls slower than a real one next to the same crate in meters, and the gravity and speed limit that make it fall as a real one. |  |
| `P3D-015` | Soft bodies | A curtain that stretches under its weight next to one held by tethers, with wind and passes set live, a jelly box, a balloon whose pressure the person sets and a rope on a crane that the person drags. |  |
| `P3D-016` | Ragdolls | A limp ragdoll held at the hips next to one whose motors follow a pose that the person picks by a strength from 0 to 1, with stands that the person takes away. |  |
| `P3D-017` | Water | A boat on Gerstner waves whose hold fills with water and floats its cargo next to one whose exclusion keeps the hold dry, with the waves, the density of the water and more cargo set live. |  |
| `P3D-018` | Fracture | Slabs that a heavy ball breaks into Voronoi cells made ahead of time next to slabs cut by planes through the point where the ball struck. |  |

### 2D and 3D

#### 2D and 3D together (HYB)

Scenes that mix the 2D and the 3D renderers: a HUD over a 3D view, labels that follow points of the world, a 3D view inside an interface and the order of the canvases of both. The tests that show a 3D view in the play area are small demos on the base `harness/stage3d.lua`, where the person turns and moves the camera, drags the rings of the handles and acts with a tap or the action button, by mouse, touch, keyboard, gamepad or TV remote, while the code card follows the values on screen. They share `village.lua`, a village of the glTF models of `content/models-3d/` on the plinth of the stage, whose windmill turns its sails through the animation of its file. The tests are in `source/categories/hybrid/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `HYB-001` | HUD over a 3D view | A village in 3D with gold coins that the person collects with a tap or the action button, under a counter of coins of the UI and a compass and a minimap of the 2D renderer that turn and move with the camera, each part shown or hidden, and the coins scattered again. |  |
| `HYB-002` | Labels that follow the world | Name plates of the 2D renderer over the buildings of a village in 3D, a cart that rolls around its square and a signpost that the person drags, which shrink with distance, hide behind the buildings that stand in front of their points and turn into arrows on the edge of the view toward points out of sight, each behavior on or off. |  |
| `HYB-003` | 3D view inside an interface | A cottage, a windmill or a crane drawn through a camera in perspective into a render target of 128, 256 or 512 pixels, shown as a tilted picture on a card of the 2D renderer in the play area and as an image of the UI in the panel, which the person turns by dragging or with the arrows, WASD, the left stick or the remote, with a clear to a color or a transparent one. |  |
| `HYB-004` | Order of 2D and 3D canvases | A sky and leaves of the 2D renderer, the village through the camera of the view and a map of the village from above, each with the order that the person gives it from 0 to 3, so the sky can cover the village or the map sink under the leaves, with the view of the village clearing only its depth or to its background image. |  |

- `HYB-001` draws the village through `graphics3d.render` at the order 0 of the harness, and the HUD over it: a badge of the UI that the overlay of the frame anchors to the top left of the play area and that `set` changes as coins are collected, and a canvas of the screen at the order 1 where the compass turns its needle by the heading of the camera, the angle of `camera.forward` around the vertical, and the minimap places the buildings, the coins and the camera seen from above with north up. A tap or the action button casts the ray of the view against a sphere around each coin.
- `HYB-002` projects the point of each plate with `camera:project` every frame and draws the plate on the canvas of the screen of the harness at that point, with a text size that follows the distance in front of the camera when the toggle asks for it. A plate whose point a building stands in front of hides, which a ray from the camera to the point that `m.ray3dBetween` makes and casts against the box of every other building finds, and a point behind the camera or outside the view gets an arrow on the edge of the view in its direction instead. The card follows the plate nearest the middle of the view.
- `HYB-003` makes a render target with `graphics.newRenderTarget`, names it with `ui.setImage` so an image of the panel shows it, and in every frame opens a capture of the target with `graphics.beginCapture`, draws the world of the model through its camera into it with `graphics3d.render` and ends the capture, through a camera that clears only its depth, so the clear of the capture shows around the model, before the card of the play area draws `target.texture` with `blend = 'premultiplied'` and the tilt of the slider. A new size makes a new target under the same name, the animations of the windmill play on animators of its nodes, and the test takes the name back with `ui.removeImage` as it ends.
- `HYB-004` replaces the drawing of the harness with its own: the background of the theme at the order -1, then the sky on a canvas of the screen, the village through the camera of the view, the leaves on another canvas of the screen and the map through an orthographic camera that looks down on the village and whose viewport is the corner of the play area, each begun with the order of its stepper, so the screen stacks them by order and those of one order in the order they began. The toggle sets `clear` of the camera of the village to `'depth'` or `'image'`, the backdrop of the stage, and the card and the status list the layers from the bottom to the top.

### Interface

#### Interface (GUI)

Every component of "haylen.ui" with its themes, focus navigation and text entry. The tests are in `source/categories/interface/`. The codes `GUI-017`, `GUI-019` and `GUI-033` are retired and never used again, since the tween tests, the input tests and the theme tests show the tweens of nodes, the touch controls and the image theme.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `GUI-001` | Containers | Rows, columns, grids, stacks, scrolls, cards, panels, dividers, tabs, form fields and splitters. |  |
| `GUI-002` | Text | Labels in every font role and color, alignment, wrapping, page headers, empty states and alerts. |  |
| `GUI-003` | Buttons | Every button variant, icons above labels for tab bars, content at the start for search bars, image buttons, chips and menu buttons. |  |
| `GUI-004` | Choices | Check boxes, toggles and radio groups. |  |
| `GUI-005` | Text fields | Text fields with every keyboard and return key, secret fields, text areas, filter fields and the text that an input method composes. |  |
| `GUI-006` | Pickers | Combos, color fields, number fields and sliders. |  |
| `GUI-007` | Indicators | Badges, status dots, busy rings, progress bars, circular progress and cooldowns, icons, images and avatars. |  |
| `GUI-008` | Collections | Lists with draggable rows that draw only the rows in view, trees and tables. |  |
| `GUI-009` | Settings | A settings screen built from a settings form, rows and actions. |  |
| `GUI-010` | Overlays | Alerts, a dialog, toasts, tooltips, a popover and context menus. |  |
| `GUI-011` | Game controls | Steppers, segmented controls, range sliders and key capture fields that rebind actions of the action map. |  |
| `GUI-012` | Windows and pages | A draggable window, accordions, a carousel and a scroll that snaps to its cards. |  |
| `GUI-013` | Slot grid | An inventory, a hotbar in another GUI and a chest list that trade items by drag and drop. |  |
| `GUI-014` | Rich text | Markup with styles, links, hints, images, icons, lists, tables, effects and a typewriter reveal. |  |
| `GUI-015` | Themes | The dark and light themes and a textured theme drawn with nine-slice surfaces. |  |
| `GUI-016` | Focus navigation | Directional and explicit neighbours, focus scopes, wrapping, a row that draws its own focus and going back with keys, gamepads and TV remotes. |  |
| `GUI-018` | Text input | The hidden native field behind text fields, the on-screen keyboard and the plain keyboard on every platform. |  |
| `GUI-020` | Layouts | Justify, alignItems, growing within bounds, margins, padding, rows that wrap, grids that fit their columns, stacks and aspect ratios. |  |
| `GUI-021` | Recycled lists | Recycled cells of mixed types in a list with sticky sections, a grid and a shelf, with inserts, moves, drags, cell menus and scrolling. |  |
| `GUI-022` | Long lists | A hundred thousand entries loaded in pages with placeholders, and a number field that scrolls to any entry. |  |
| `GUI-023` | Messages | Toasts at every position as lists or decks, snackbars with an undo, banners, priorities, a queue, variants, indicators, actions, an upload and their events. |  |
| `GUI-024` | Theme overrides | Styles that replace the colors, metrics, fonts and surfaces of a subtree, styles that nest, subtrees in other themes and cursors. |  |
| `GUI-025` | Node events | The events every kind reports: mount, unmount, show, hide, hover, press, drag, release and scroll, in a log. |  |
| `GUI-026` | UI scale | The design and physical scale modes and the scale factor, with the size of a control in points on the screen. |  |
| `GUI-027` | Custom GUI in Lua | A small immediate-mode GUI written in Lua with buttons, a check box, a slider, a native text field, a clipped list and the focus. |  |
| `GUI-028` | Scroll bars | Every component that asks for a scroll bar, each with its bar in a lane of its own at least four points from its content, at every scale, beside a scroll without a bar. |  |
| `GUI-029` | SVG pictures | SVG documents as icons, buttons, list rows and images, sharp at every size and scale, with tinted icons, rounded corners and surfaces. |  |
| `GUI-030` | Shared focus | A page and a player bar in GUIs of their own that share the focus, a sheet over a scroll and a form that keeps its maximum width. |  |
| `GUI-031` | Smooth curves | Every curved component and shape in the design and physical scales, beside their magnified edges, which fade over one pixel. |  |
| `GUI-032` | Images made at run time | A minimap rendered into a render target every frame, a portrait composed on the CPU and a vector image built in code, in components. |  |
| `GUI-034` | Theme sounds | A theme that plays sounds for presses, focus moves, choices, slider steps and typing, styles that silence or replace the sound of one control, and a switch that mutes them. |  |
| `GUI-035` | Navigation | A small app whose bars stay while a stack pushes and pops screens in its middle, tabs that keep their stacks, a list and its detail side by side or as one stack, and a new post in a sheet with bars and a stack of its own. |  |
| `GUI-036` | Presentations | Sheets that rest at their detents, a page and a form sheet, a sheet beside the app, a cover, a dialog, a drawer, a popover, an alert, an action sheet, a picker that returns its color and a note that asks before it closes. |  |
| `GUI-037` | Routes and links | Links of the scheme of the native demo plugin that open a place with the places under it, a chat in the detail of a split and a new post in a sheet, a link that no route matches, and the state that the router keeps. |  |
| `GUI-038` | Layout | Text lined up by its baseline, a badge with an absolute position at the end corner of a card with logical sides, siblings ordered by their z-index for drawing and presses, a row that wraps as it narrows, and the counters of the layout. |  |
| `GUI-039` | Style playground | A button, a card, a toggle and a slider whose sides, corners, corner shape, borders, shadows, outline and gradient a panel changes live, keys that show each state and a card that prints the style table. |  |
| `GUI-040` | Tokens and themes | A theme built from tokens, whose palette, density, scale of elevation and look, dark, light, high contrast or forced colors, a panel changes through an animated switch, with a card that prints the part of the theme file that the panel changed and a check that labels of three families draw at the sizes that the system gives their text. |  |
| `GUI-041` | Transitions and springs | Buttons that move along each easing of the theme and a curve of their own, cards and toggles on springs, and boxes on springs that keep their speed when a second press turns them around. |  |
| `GUI-042` | Layout motion | A list whose items fade in as they come, fade out as they leave and slide to their new places with one layout for each change, and a grid of photos that grow into their detail through a shared element. |  |
| `GUI-043` | Effects | A photo card whose filter functions follow sliders, a blurred backdrop and a frosted one over the moving landscape, a list that a gradient mask fades at its ends, a tile for each blend mode, and a plain opacity beside one that fades its card as one image. |  |
| `GUI-044` | Gestures | The node under the pointer from the hit test of the display list, a panel that lets the pointer through, a list of shelves that scroll sideways inside it, a card whose long press opens a menu, a slider and touch controls that keep their finger while the list scrolls under every other drag, with the last decisions of the gesture arena. |  |
| `GUI-045` | Scroll feel | Lists that bounce, stretch and stop at their ends side by side, and one with the feel of the platform that runs the test. |  |
| `GUI-046` | Popups at the edges | Combo boxes with long lists, menus and tooltips at every edge and corner, and a field that opens the on-screen keyboard, so each popup stays inside the safe area above the keyboard, hangs on the side with room and scrolls a list taller than that room. |  |
| `GUI-047` | Split panes | Three panes whose grip handles the mouse, a finger, the arrow keys and the directional pad move within the minimum size of each pane, and a list and its detail whose splitter collapses on a narrow width, where the navigation moves the open message onto the list. |  |
| `GUI-048` | Data grids and charts | A grid of ten thousand voyages that the app sorts by the column whose title the person presses, a tree table of the stores of the island whose folders open and close, and a chart of the fish caught each day with the line of the goal. |  |
| `GUI-050` | Inspector and commands | An inspector that edits the background, corners, padding, border and shadow of a card live in the editor of each type, whose quick changes of one value undo as one step, and a command palette that undoes, redoes and resets the style. |  |
| `GUI-051` | Data grid and timeline | A grid of a hundred thousand crates of the harbor with a pinned column, a filter, columns that resize and move and cells of text, numbers, choices and checks that edit in place, a tree table of islands that loads the harbors of an island as it opens, and the timeline of a cutscene whose clips, their ends and keys move along its tracks under a playhead. |  |
| `GUI-052` | Charts and pickers | A chart of the fish caught in each month with the goal of the harbor, whose wheel and trackpad zoom and whose pointer reads the values of a month, a histogram of the weights of the fish and the points where the boats found the shoals, and the date and time pickers of a voyage, whose calendar and clock follow the language that the picker over the page chooses. |  |
| `GUI-053` | Media previews | A list of files of the package whose tap shows each file with the view of its asset type: a picture and a vector image that zoom and pan, a song and a sound effect that play along their waveforms, a video with its controls, a cottage in 3D that turns under a drag and zooms with the wheel or two fingers, and the name of a map of tiles, whose type has no view. |  |
| `GUI-054` | Components in Lua | A kind of the app whose tiles paint their bars and values in the look of its style and of the variant that the catch of the day picks, and a harbor log whose toggle, slider and text field bind the fields of one model with the tiles, so the form and the tiles follow each other, and a button that calms the sea by writing the model. |  |
| `GUI-055` | Drag and drop | A market stall and a basket whose rows trade fruit, a crate whose slots take them too, a bin that takes every item and a stone that only the quarry accepts, which the mouse, a finger, the keyboard, a gamepad, a remote and a screen reader move. |  |
| `GUI-056` | Painted kinds | A chart of the catch of three harbors that a kind of the app paints from its properties in one list of drawings, with a bar for each harbor that its slider moves and the goal of the harbors, whose bars screen readers read and pick through the elements that the app describes for the chart. |  |

#### Accessibility (ACC)

The accessibility settings of the system and what follows them, the elements that screen readers read with their actions and announcements, and the deficiencies of color vision. The tests are in `source/categories/accessibility/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `ACC-001` | Accessibility settings | The text scale, reduced motion, high contrast, reduced transparency and screen reader of the system, live, with the UI that follows. |  |
| `ACC-002` | Screen reader elements | The elements a screen reader reads of a form, with their roles, labels, values and states, the actions it performs and announcements. |  |
| `ACC-003` | Color vision | Colors that tell things apart, as protanopia, deuteranopia and tritanopia see them, and corrected for each. |  |
| `ACC-004` | Live elements and text | A field whose characters, words and lines a screen reader moves through, selects and replaces, a status that tells its changes politely and an alert that tells them at once. |  |

#### Orientation (ORI)

The orientation of the screen with its events and its lock, a layout that adapts to the shape of the screen, the scaling of the design resolution, and folds and dual screens. The tests are in `source/categories/orientation/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `ORI-001` | Orientation and its event | The orientation of the screen, the size of the window and the events that announce every turn. |  |
| `ORI-002` | Locking the orientation | Locking the screen in portrait, in landscape or letting it turn, and where each platform allows it. |  |
| `ORI-003` | Adaptive layout | A screen that stacks its parts in portrait and places them side by side in landscape. |  |
| `ORI-004` | Design resolution and scaling | How "fit", "fill", "stretch", "expand", "pixelPerfect", "fitWidth" and "none" map the design resolution onto screens of every shape. |  |
| `ORI-005` | Folds and dual screens | A map and its instruments laid out around the fold of a book, a tabletop, a fold opened flat or the hinge of a dual screen. |  |

#### Safe area (SAF)

The anchors of the interface against the safe area and the whole screen, drawing edge to edge, the debug overlay, the simulated devices, the status bar and the system gestures at the edges. The tests are in `source/categories/safe-area/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `SAF-001` | Anchors | The 16 anchor presets with margins, against the safe area and against the whole screen. |  |
| `SAF-002` | Edge to edge | The app draws under the notch, the rounded corners and the home indicator while the controls stay in the safe area. |  |
| `SAF-003` | Debug overlay | The debug view that shades what lies outside the safe area and prints its insets. |  |
| `SAF-004` | Device simulations | An iPhone with a notch or a dynamic island, an iPad, an Android phone with a gesture bar, a TV and custom insets, switched while the app runs. |  |
| `SAF-005` | Status bar | The status bar of phones and tablets shown with automatic, light or dark content, a color painted behind it and the safe area below it. |  |
| `SAF-006` | System gestures | The swipes at the edges of phones and tablets acting at once, deferred to a second swipe or with the home indicator hidden until a touch, and the swipes that reached the app. |  |

### System

#### Content delivery (DLV)

Assets that the app needs to start, assets that download in the background or when the app asks for them, their progress, and how a release ships and updates its content. The tests are in `source/categories/delivery/`, and the rules of `content.delivery` in `haylen.json` name the folders of `content/delivery/` that each test delivers later.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `DLV-001` | Required content | An asset that is on the device before the app starts, read at once, and how the app runs from a protected release. |  |
| `DLV-002` | On-demand content | An asset that comes only when the app asks for it: a synchronous load refuses it, and an asynchronous load brings it first. |  |
| `DLV-003` | Prefetch and progress | Assets brought onto the device without loading them, with the progress of the bytes that arrive. |  |
| `DLV-004` | Updates and offline play | The status of the content, the update events, a check that fails and the content that plays when nothing can download. |  |

#### Development (DEV)

Hot reload while the project runs in development, with "haylen app run samples/tests" or with "--target web": each test names a file to edit and shows what a saved change does while the test runs. Without development the tests say that hot reload is off. The error screen of every kind of code that runs for the app, and the return to the app from it, run in development and in apps that ship. The tests are in `source/categories/development/`, and the files to edit in `source/categories/development/edit/` and `content/development/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `DEV-001` | Module reload | A greeting from a module that reloads in place while a counter keeps counting. |  |
| `DEV-002` | Classes | Walkers of a class that take its new methods in place, with their positions kept. |  |
| `DEV-003` | Callbacks | Timers with a module function, a closure made at run time and a call through a table, after a reload. |  |
| `DEV-004` | Hooks and kept values | The reloaded hook, a kept signal whose listener never doubles and the reloads the event bus reports. |  |
| `DEV-005` | Resume after a fix | An error in an update that saving the fix resumes from, with the state of the test kept. |  |
| `DEV-006` | Assets | JSON and the texts of a language that reload in place, with the asset events of each save. |  |
| `DEV-007` | Errors and recovery | Errors of scene hooks, tasks, timers, tweens, signals, events, bridge answers, asset loads, sockets and buttons on the error screen with their stack, and the return to the app. |  |
| `DEV-008` | Developer console | Commands of the test with typed arguments, lines run from code with their results and errors, and the list of commands that the console of the terminal completes from. |  |
| `DEV-009` | Profiler traces | A trace of 60 frames with the scopes of the frame, the jobs of the workers, the read, decode and create steps of an asset load and the time of the GPU, written to user storage and counted by kind. |  |
| `DEV-010` | Crashes and breadcrumbs | Breadcrumbs with their event, the report of the native crash that ended the last run and a button that crashes the app. |  |
| `DEV-011` | Inspector | A watched table and camera listed and edited through the inspector, an edit that a setter refuses and the inspector window. |  |
| `DEV-012` | Debugger | A counter whose function takes a breakpoint of an attached editor and a button that halts the app with `debug.breakpoint`. |  |
| `DEV-013` | GPU captures | The capture tool of the graphics API and buttons that capture the next frames of the GPU into user storage, with the path of each capture or the reason a platform has no capture tool. |  |

#### Files and storage (FIL)

The files of the package, the user folder through "haylen.storage", save slots, versions of saves and the state an app resumes. The tests are in `source/categories/files/`. The codes `FIL-003`, `FIL-005` and `FIL-006` are retired and never used again, since the Standard modules tests show the files and the zip archives of "fs" and "zip".

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `FIL-001` | Package files | Text, JSON and binary files read from the content folder of the package. |  |
| `FIL-002` | User folder with storage | Write, read, append, list, "exists", sizes and remove, synchronously with "haylen.storage". |  |
| `FIL-004` | Save slots | Saving, loading and deleting named slots with the summaries a load menu shows. |  |
| `FIL-007` | Save versions | A slot of version 1 read by version 3 through migrations, the revision and backup of every write, a damaged slot that its backup replaces and a slot moved to another device. |  |
| `FIL-008` | Resume state | A screen and coins that a launch after the system ended the app in the background finds again, with how long ago the app left. |  |

#### Localization (LOC)

Translated text in six languages with arguments, plurals, nested keys, a fallback language, the best match for the device, fonts per language and right-to-left layouts. The tests are in `source/categories/localization/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `LOC-001` | Switching languages | A title screen whose every text changes the moment the language does. |  |
| `LOC-002` | Arguments | Names, numbers and booleans in placeholders, and escaped braces. |  |
| `LOC-003` | Plurals | Forms picked by count with the rules of each language, up to the "few" and "many" of Arabic. |  |
| `LOC-004` | Nested keys | Groups of keys in the language files, read with dotted keys. |  |
| `LOC-005` | Fallback language | Keys a language lacks, taken from the fallback language, and keys no language has. |  |
| `LOC-006` | Best match | Tags in any form written the canonical way and matched to the languages of the app: the same tag, a shorter tag or another region. |  |
| `LOC-007` | Fonts per language | One font family whose fallbacks draw Japanese in every component. |  |
| `LOC-008` | Layout follows the text | Buttons and paragraphs that measure again for each language, a pseudo translation that finds overflows and a title that shrinks to fit. |  |
| `LOC-009` | Right-to-left interface | Arabic mirrors the whole interface, and nodes with a direction of their own keep it. |  |
| `LOC-010` | Numbers, dates and lists | Decimals, percentages, amounts, compact numbers, dates in every style, lists and the plural and ordinal categories of ten languages. |  |
| `LOC-011` | Languages of the system | The language that follows the device until the app picks one, and the events of every change of either. |  |

#### Native libraries (NAT)

The test library of the engine called through "haylen.native" and Varn "ffi", its callbacks and bridge handlers, a static library on iOS, Mac Catalyst, tvOS and visionOS and the handlers of each platform. The tests are in `source/categories/native/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `NAT-001` | Calls | Numbers, text, structs by value and by pointer, and buffers of the test library through Varn "ffi". |  |
| `NAT-002` | Callbacks | Callbacks that run during the call, at the next frame and from a thread of the library. |  |
| `NAT-003` | Engine part handlers | Handlers and events that the engine part of a plugin adds through the contract, with typed errors, timeouts and cancellation. |  |
| `NAT-004` | Static library | The library linked statically into an app of iOS, Mac Catalyst, tvOS or visionOS and found through its symbol table. | macos, windows, linux, android, web, headless |
| `NAT-005` | Platform handlers | Kotlin, Java, Swift and JavaScript handlers that answer, refuse, throw and stop when the app cancels. | windows, linux, headless |

#### Network (NET)

HTTP requests with Varn "http" and WebSockets with "haylen.net" against public echo services, with downloads, errors, reconnection and connection events, and WebSockets, HTTP and sockets against servers inside the app at their limits. The tests are in `source/categories/network/`. The code `NET-007` is retired and never used again, since the reconnection test shows the queue of a socket that reconnects.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `NET-001` | HTTP requests | GET and POST over HTTPS with JSON, showing the status, the headers and the body. |  |
| `NET-002` | Download progress | A response streamed in chunks with a progress bar, then saved to the user folder. |  |
| `NET-003` | Errors | Unknown hosts, timeouts, error statuses, bad certificates and bodies that are not JSON. |  |
| `NET-004` | WebSocket echo | Text and binary messages, a round-trip ping and closing over a secure WebSocket. |  |
| `NET-005` | Reconnection | Automatic reconnection with a growing wait between attempts. |  |
| `NET-006` | Connection events | The events of a socket and the connection and network events of the event bus. |  |
| `NET-008` | Local WebSocket | Large messages, dropped connections, timeouts, refused ports and owners, against a WebSocket server inside the app. | web |
| `NET-009` | Local HTTP | A large upload, a response over its limit, many requests, a deadline and an owner, against an HTTP server inside the app. | web, android |
| `NET-010` | Local sockets | A large TCP stream, a silent peer, a refused port and a burst of UDP datagrams on 127.0.0.1. | web |
| `NET-011` | MessagePack | A match state encoded and decoded on the frame thread, a large message decoded off the frame thread and broken messages that are refused. |  |

#### Platform (PLT)

What the window and the device report, "haylen.system", every event of the platform, the displays, the outputs on other displays and the apps that run inside the app. The tests are in `source/categories/platform/`. The codes `PLT-001` and `PLT-002` are retired and never used again, since the tests of native libraries and plugins show the bridge, and the code `PLT-010` is retired and never used again too, since the engine owns no permissions.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `PLT-003` | Window and device | Platform, graphics API, safe area, orientation, pointer, fullscreen, keeping the screen on, the on-screen keyboard and the network. |  |
| `PLT-004` | System | What "haylen.system" tells about the device, its theme, battery, power saving, thermal state and time zone with their changes, and a copy to the clipboard and a read of it. |  |
| `PLT-006` | Event checklist | Every event that comes from the platform, marked live as it fires, and the events this platform never sends with the reason. |  |
| `PLT-007` | Launching apps | A small app package that the test writes into its storage and launches in place of the project, which shows the single press it heard last and whose quit or return hold starts the project again. |  |
| `PLT-008` | Displays | Every display where it sits with its id, scale, rate and modes, the window moved to another display, fullscreen on it and in its lowest mode, the window resized, and the events of the displays. |  |
| `PLT-009` | Second display | A scoreboard on a display other than the one of the window, drawn into the target of an output every frame, with its preview, its events and the clicks on its window. |  |
| `PLT-011` | Frame rate | The app aiming for every refresh of the display or for 120, 60, 30 or 24 frames per second, with the frames it played in the last second, a ball that swings by the real time and a mark for each frame. |  |
| `PLT-012` | Pixel density | The framebuffer capped at 2, 1.5, 1 or 0.5 pixels in each point or taking every pixel of the display, with its size and scale, the points of the window that stay the same, and rings, hairlines and text that soften as the cap lowers. |  |
| `PLT-013` | Redraw | The app drawing in every frame or only in the frames that something changed in, with the frames it drew in the last second, a mark for each one, a box that a tween slides and a dial whose own code asks for its frames. |  |
| `PLT-014` | Input age | The time from the moment the platform read the input of a frame until the display showed it, where the graphics API reports it, against the bound of three frames of the display. |  |
| `PLT-015` | Embedded app | A small app package that the test writes into its storage and runs inside the project in a view, which hears the presses on the view and, once the view has the focus, the keys, while Escape and the back button stay with the project. |  |

#### Plugins (PLG)

Every capability of native plugins through the plugin "native-demo", written with the APIs of each platform alone, the plugin "native-base" that it depends on, and its simulations of the SDKs of cameras, maps, stores, ads and sign-in. The tests are in `source/categories/plugins/`. The code `PLG-011` is retired and never used again, since the permissions of plugins belong to the plugins, which ask the system for them through the APIs of each platform. The tests from `PLG-026` offer effects of the screen, antialiasing, effects of the lens and tone mappings of the app to every camera under names of the app, through the same extension points that a plugin uses, in a scene of `render-gallery.lua` on the plinth of the 3D stage that two cameras show side by side, each titled with what it draws with, with the offers and their connections in `render-offers.lua` and the shader of `PLG-029` in `content/shaders/band-tone.glsl`.

The tests from `PLG-026` to `PLG-029` are tests of 3D and every other test of the category is a test of 2D, so the list of the category marks every test with its dimension.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `PLG-001` | Calls | The call "echo" on the main thread, "compute" on a background thread, a typed failure, and a call that only a timeout or a cancel ends. | headless |
| `PLG-002` | Events | The "tick" events of a native timer, and "loaded", which the native part sent retained when it loaded. | headless |
| `PLG-003` | Binary payloads | Bytes that cross to the native part and back as buffers, and an image that the native part draws and returns as PNG bytes. | headless |
| `PLG-004` | Streams | A video stream that the native part draws 30 times per second, and an audio stream of a tone that the app plays. | headless |
| `PLG-005` | Batched events | 100 events per frame from the native part, which arrive as one list per frame. | headless |
| `PLG-006` | Parameters | The parameters of the plugin from "haylen.json" and the defaults of "plugin.json", in Lua and in the native part. |  |
| `PLG-007` | Native banner | A native view over the app at the top or bottom that may reserve its edge, with a native button, while other taps reach the app. | windows, linux, headless |
| `PLG-008` | Covering native UI | A native screen over the whole app, which halts the app until it closes. | windows, linux, headless |
| `PLG-009` | Native screen | A screen of the plugin whose answer reaches the call, and after a restart the next app as "screenRestored". | headless |
| `PLG-010` | Native result | The file picker of the platform, which answers with the name of the picked file. | tvos, windows, linux, headless |
| `PLG-012` | Requirements | A call whose native part needs what the project of the app lacks, which fails with the code "unsupported" and lists what is missing and how to add it. | windows, linux, headless |
| `PLG-013` | Opened URLs | Links with the scheme of the plugin that open the app, before or after it started. | windows, linux, headless |
| `PLG-014` | App errors | An error of the app that the native part keeps and sends back to the next app. | headless |
| `PLG-015` | Plugin info | The plugins of the app and whether their native part runs on this platform. |  |
| `PLG-016` | Camera and microphone | The camera in a video stream with photos as JPEG bytes, and the microphone in an audio stream with its level. | tvos, windows, linux, headless |
| `PLG-017` | Location and map | Where the device is, after the permission of the person, and a native map over the app at that place, as a map SDK shows it. | windows, linux, headless |
| `PLG-018` | Sharing and other apps | The share sheet of the platform, and the settings, a map app and the mail app opened through their links. | headless |
| `PLG-019` | Fake store | The products of a fake store, purchases confirmed in a native sheet with a receipt, a kept product and restored purchases. | headless |
| `PLG-020` | Fake ads | A full-screen ad and a rewarded ad that cover the app while they show, and the reward of an ad watched to the end. | headless |
| `PLG-021` | Fake sign-in | An account that the person picks in a native sheet, the current user that the device keeps and signing out. | headless |
| `PLG-022` | Bridge benchmark | The round trip of one call, the calls per second, and the work of a frame with N calls and with N batched events. | headless |
| `PLG-023` | Data views | Camera frames that the native part fills in data views of shared memory, which a texture reads in place, and a view of the app that the native part reads and marks. | headless |
| `PLG-024` | Plugin dependencies | The native part of "native-demo" calling the helper of the plugin "native-base" that it depends on, directly in Swift, Kotlin or JavaScript, and the text that the helper wrote. | windows, linux, headless |
| `PLG-025` | Local notifications | A local notification of the plugin, after the person allowed notifications, whose tap reaches the app, even from a closed app. | tvos, windows, linux, headless |
| `PLG-026` | Effects of the screen of an app | Two occlusions, contact shadows and reflections of the floor that the app offers to every camera under names of its own, named in different lists by two cameras side by side, with the wide occlusion that both share tuned, paused through its connection, withdrawn and offered again around a ball that the person rolls, in 3D. |  |
| `PLG-027` | Antialiasing of an app | A calm temporal method, a crisp fast approximate method and a sharp morphological method that the app offers to every camera under names of its own and tunes while they run, named by two cameras side by side over a turning frame of thin bars, a fence and a ball that the person rolls, with the method of the right camera paused through its connection, in 3D. |  |
| `PLG-028` | Effects of the lens of an app | A warm glow, a wide glow, flares and shafts of a low sun that the person drags, which the app offers to every camera under names of its own and two cameras side by side chain in different orders, with the warm glow and the flares that both share tuned, the warm glow paused through its connection and the flares withdrawn and offered again, in 3D. |  |
| `PLG-029` | Tone mappings of an app | A curve of flat bands like a cartoon and a soft curve, shader sources that the app offers to every camera under names of its own, next to a curve of the engine on two cameras side by side, with the roll-off, the count and the softness of the bands that the curve reads from the tone settings of the camera, the exposure and the sun that the person drags, and the banded curve withdrawn and offered again, in 3D. |  |
| `PLG-030` | Engine part | The type that the engine part of "native-demo", a plugin of the engine contract that every app links in and the players load, registers as the engine starts it, with its fields, and its answer through the bridge, which it gives on every platform. |  |
| `PLG-031` | Network of a plugin | The transport and the matchmaker that the engine part of "native-demo" adds to the network, which carry a message from a client to its server and host, find, join and fill a lobby by their names. |  |
| `PLG-032` | Native views | Views of "native-demo" in nodes of the stream mode, each a picture with round corners, a shadow and a filter inside a list that scrolls, and the placeholder of a view that the plugin never adds, with the reason. |  |
| `PLG-033` | Layered native views | Views of "native-demo" in nodes of the layered mode inside a list that scrolls, the moving island in a canvas with a button of the GUI over its corner and a web page of the plugin, which take the taps and the keys that land on them. |  |
| `PLG-034` | Content of a plugin | A data file that the plugin "native-demo" brings in its folder "content", which the app reads and lists through the prefix "@native-demo/", and the load of the content of a plugin that the app does not list, which fails with the plugin named. |  |

- `PLG-026` offers two `graphics3d.newAmbientOcclusion` of different radii, `newContactShadows` and `newScreenReflections` with `graphics3d.addEffect` under the names `wideOcclusion`, `tightOcclusion`, `groundContact` and `floorMirror`, and each camera names its own list of them in `camera.effects`. The sliders tune the one wide occlusion that both cameras share, so both change at once. Setting `blocked` on its connection pauses it, and every camera skips it while it still names it, and `connection:disconnect()` withdraws it, so the test takes it out of the lists first, since a camera may name only an offered effect. The status line shows the state of the offer, `effect:support()` and the effects that ran.
- `PLG-027` offers a `graphics3d.newTemporalAntialiasing`, a `newFxaa` and a `newSmaa` with `graphics3d.addAntialiasing` under the names `calm`, `crisp` and `sharp`, which each camera names in `camera.antialiasing`, or none with `nil`. The sliders set the feedback, the subpixel share and the threshold of the offered methods while they run, and pausing the method of the right camera through `blocked` makes its view draw the steps again while it still names the method.
- `PLG-028` offers two `graphics3d.newBloom`, `newLensFlares` and `newLightShafts` with `graphics3d.addPostEffect`, and each camera names a chain of them in the `effects` of `camera.post`, whose order counts: a warm glow after the flares spreads the glow of their ghosts too. The person drags the low sun or taps the sky to put it there, tunes the warm glow and the flares that both cameras share, pauses the warm glow through `blocked` and withdraws the flares with `connection:disconnect()` and offers them again.
- `PLG-029` offers two tone mappings with `graphics3d.addToneMapping` from shader sources that include `haylen/output3d.glsl`: `band-tone.glsl`, which rolls the light off and steps its brightness into flat bands, and the soft curve of `G3D-010`. The right camera names one of them in `camera.post.toneMapping` next to a curve of the engine on the left camera, and the sliders set the roll-off, the count of the bands and the softness of their edges, which the curve reads from `camera.post.toneSettings`, and the exposure of both cameras. Withdrawing the banded curve moves the right camera to the curve of the left camera, since a camera may name only an offered curve, and a tone mapping is never paused, since a view needs one to show its light.
- `PLG-030` reads the type `native-demo.Engine` with `types.describe` of `haylen.types`, which the engine part of `plugins/native-demo/engine/` registers through the service `haylen.core.Types` of the contract as the engine starts it, and calls `demo.engineInfoAsync`, whose method the part answers itself before any native part of the platform, so the test passes on every platform and on the headless player, which loads the part from the list of `--plugins`. The workflows of the device families run it again on the binaries of the part that `haylen plugin package` builds, as [the prebuilt engine part](../../docs/tools/testing.md#the-prebuilt-engine-part) describes.
- `PLG-031` opens a server and a client of the transport `native-demo.Loopback` with `net.newPeer` and sends a message across, hosts a lobby on the matchmaker `native-demo.Lobbies` with `net.hostLobby`, finds it by its data with `net.findLobbiesAsync`, joins it by its invite code with `net.joinLobby` until it is full and changes its data, which the guest hears. The engine part of `plugins/native-demo/engine/` adds both through the services `haylen.net.Transports` and `haylen.net.Matchmakers` of the contract as the engine starts it, with the C tables of the contract alone, so the test passes on every platform and on the headless player.
- `PLG-033` shows the views `video` and `page` that the web module of `plugins/native-demo/web/`, the Apple part of `plugins/native-demo/apple/` and the Android part of `plugins/native-demo/android/` add through the views of their context, and that the engine part of `plugins/native-demo/engine/` adds on Windows and Linux through the registry `haylen.platform.NativeViewMakers` of the contract: a canvas that draws the island, a child window of Win32 that draws it on Windows or the frames of a video stream for a node of the `stream` mode, and a frame of `view.html` on the web or a web view on Apple platforms and Android. The button over the corner of the island takes the pointer there through the touch regions of the view, and the content of the GUI over the view draws into the overlay of the view with WebGPU, Metal and Vulkan or around the cutout of the view with WebGL2, while with OpenGL ES the views lie over the GUI. Apple TV has no web view, and neither do the desktops, so the page skips its check there with the sentence of the plugin, and Linux takes no child window of a plugin, so the island shows there only in the `stream` mode. A platform that shows no native views yet skips both checks with the sentence of the platform.

#### Preferences (PRF)

Choices of the player kept between sessions with "haylen.preferences": dotted keys, the settings of the engine, a settings screen in three languages and the way back to the defaults. The tests are in `source/categories/preferences/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `PRF-001` | Keys and values | Dotted keys set, read, removed, saved and loaded, next to the file they are saved in. |  |
| `PRF-002` | Engine settings | Bus volumes, mutes, fullscreen and the action map, captured into preferences and applied back. |  |
| `PRF-003` | Settings screen | A complete settings screen whose choices persist across restarts, in three languages. |  |
| `PRF-004` | Reset to defaults | Every stored value next to its default, and the way back to the defaults. |  |

#### Standard modules (VRN)

The standard modules that every Lua app requires by name, such as "async", "http", "socket", "json", "fs", "zip", "crypto", "log", "platform", "process", "datetime", "xml" and "ffi", each lesson with its code and its live result. The tests are in `source/categories/standard-modules/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `VRN-001` | Tasks and promises | Tasks that await promises, waits that never block a frame, rejections, caught failures, long loops that yield and callbacks as promises. |  |
| `VRN-002` | Combinators | All, race, any, every outcome and a few at a time, on a timeline of the jobs they wait on. |  |
| `VRN-003` | Deadlines and cancellation | Deadlines that give up waiting, tasks cancelled for good and tasks that end with their owner. |  |
| `VRN-004` | HTTP requests | GET with a query, POST with JSON, other methods, error statuses and timeouts against a local server, and a server opened and closed. | web, android |
| `VRN-005` | Streaming responses | Server-sent events that reach the app one by one, a body the server writes in parts and a download read in pieces. | web, android |
| `VRN-006` | TCP and UDP sockets | An echo server on a free port and its client with text and binary data, the end of a stream, and datagrams one by one and in batches. | web |
| `VRN-007` | WebSocket | A WebSocket server of Varn inside the app and a client of "haylen.net" that talk in text, bytes, broadcasts and pings. | web |
| `VRN-008` | JSON | Tables to JSON text and back, with the way Lua values map to JSON values, nulls that stay, marked arrays and objects, and errors that say where. |  |
| `VRN-009` | XML | A level written in XML, decoded into nodes and drawn, and nodes encoded back to text. |  |
| `VRN-010` | Files | A private folder in the storage of the app, with writes, appends, streams, copies, listings and removal. |  |
| `VRN-011` | Zip archives | Files packed, listed with their sizes and extracted, and the archives refused before anything is written because an entry would leave its folder. |  |
| `VRN-012` | Crypto | Digests and HMAC against published vectors, random bytes, codecs, UUIDs and encryption. |  |
| `VRN-013` | Dates and times | A live clock, ISO-8601 with offsets, calendar arithmetic, differences and boundaries. |  |
| `VRN-014` | Log and platform | Leveled lines with structured fields in the log of the engine, and what Varn knows about the device. |  |
| `VRN-015` | Processes | Commands with their output, errors and exit codes, a deadline that kills one, and the environment. | ios, tvos, web |
| `VRN-016` | C with ffi | C declarations, calls into the C library, structs with methods, buffers, pointers and a Lua function that C calls back. | web |

#### XR (XRS)

The runtimes of XR with the support of each mode, the sessions of the app with their states, views and spaces, and the runtime "inline" of every window. The tests are in `source/categories/xr/`.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `XRS-001` | Sessions and the inline runtime | The support of every mode of XR, an inline session opened and closed with the states it goes through, and the one view that the runtime "inline" gives each frame, drawn from above with its field of view. |  |

### Stress

#### Stress (STR)

How much the engine carries: tens of thousands of sprites, thousands of physics bodies, a streamed map of millions of tiles and a busy interface. The tests are in `source/categories/stress/`. The panel of each test starts with a readout that `source/categories/stress/readout.lua` refreshes four times per second: the graphics API that draws the app, the last frame, the average frame, the one percent low, which is the average of the slowest 1 percent of the frames, the frames per second, the time the GPU took for a frame where the API measures it and the draw calls of the engine, then the counts of the test. Below the readout, the controls raise and lower the load, and the keys of the hint do the same while the play area has the focus. While the automatic run plays a test, `source/categories/stress/tour.lua` takes it through every load of its panel within its 2 seconds and logs the frame numbers of each step with the code of the test, on the headless player and in a window alike. The section [Numbers of the stress tests](#numbers-of-the-stress-tests) gives what each test carries on a Mac.

The tests from `STR-005` to `STR-010` are tests of 3D and the tests from `STR-001` to `STR-004` are tests of 2D, so the list of the category marks every test with its dimension.

| Code | Test | What it shows | Unsupported on |
| --- | --- | --- | --- |
| `STR-001` | Many sprites | A school of tens to hundreds of thousands of animated fish, every one a sprite, drawn in one call through a float buffer, a sprite batch or one table each. |  |
| `STR-002` | Many bodies | Thousands of toys of four shapes, every one a physics body, poured into a bin that shakes, with blasts, drawn from one sprite batch. |  |
| `STR-003` | Streamed map | A map of 16,384 by 16,384 tiles from a seed, streamed in chunks that build in the background and bake into static batches. |  |
| `STR-004` | Busy interface | A dense dashboard of live cards, charts, lists of up to a hundred thousand items, a table and a feed, with the changes per second and the time of the UI. |  |
| `STR-005` | Many meshes | A field of up to a hundred thousand spinning tops, gems and balls on the plinth, three meshes with levels of detail, turned every frame from one float buffer in one call, with the toys that the camera draws, those outside its view and a tap that sends a wave through them. |  |
| `STR-006` | Many lights | A toy town at night with up to a thousand floating lanterns, point and spot lights with glowing bulbs, lit through the light clusters of the view, with their reach, their kind and a tap that calls them, and the lights that the view takes and cuts. |  |
| `STR-007` | Crowd | Up to a thousand walkers crossing a town square around a fountain and planters, a crowd of agents on a baked navigation mesh, posed by one pose batch with one walk clip, whose parts follow their joints from one float buffer, with a tap that calls them and the time of the crowd, the poses and the placing. |  |
| `STR-008` | Many 3D bodies | Thousands of toy blocks, balls and pills, every one a 3D node with a body and a mesh that the engine keeps together, poured into a bin and blasted apart as instances of three meshes, so the toys at rest cost nothing, with the bodies that are awake, the nodes that moved and the time of the step. |  |
| `STR-009` | Streamed 3D world | A hot-air balloon flying over hills, lakes and snowy peaks made from a seed without end, in chunks of land whose heights the task pool samples and whose meshes and trees jobs build as it flies, loaded nearest first and unloaded behind it, with the chunks loaded, building and waiting and the triangles of the land. |  |
| `STR-010` | Many particles | A grid of up to 24 fountains on the plinth, each an emitter of 3D on the CPU that sprays thousands of glowing particles into the batch of one quad, up to hundreds of thousands of particles, with the spray, the sort from far to near and bursts to set. |  |

- `STR-001` keeps the school in plain Lua arrays, four numbers for each fish. The simulation moves every fish every frame, half of them each frame by the time of two frames, or none, and the hand-over gives the renderer the fish through one `buffer:set` of a float buffer and one `graphics2d.drawBatch`, through `batch:writeFields` of a sprite batch, or as one Lua table for each fish, the slow way, which the code card shows for each choice. The readout adds the fish, the sprites drawn and the time of the profiler scopes `swarm` and `handOver`. The pointer, a finger, the arrows or a stick lead the school.
- `STR-002` keeps the bin as one kinematic body that a shake moves with `body:moveTo` every fixed step, so the solver shakes the pile for real. A blast is `world:explode`, and a toy that a blast throws out through a gap of the lid leaves the bin. Toys raise hits alone, no contact or sensor events, and after each step `world:readHits` reads every hit of the step into a list that keeps its tables, so no Lua runs for each hit. A settled pile falls asleep. Each frame `world:readTransforms` copies the interpolated place of every toy into a float buffer and `batch:writeFields` moves the sprites, so the pile is one draw call. The readout adds the toys, the awake bodies, the contacts, the hits each second, the average physics step and the toys waiting in the chutes.
- `STR-003` builds up to eight missing chunks at once, nearest first, each in a task the test owns: `procedural2d.scatterAsync` places the decorations on a worker thread, a job of `haylen.jobs` makes the sprite fields of the 4,096 tiles and the decorations within the build time of the frame that the panel sets from 2 to 16 milliseconds, and `batch:bake()` turns them into two static batches that `graphics2d.drawStatic` draws. The test restores the job budget it found when it ends. The readout adds the loaded chunks, the chunks building and waiting, the tiles and the trees and rocks drawn, the baked sprites, the memory of Lua and the zoom.
- `STR-004` draws its dashboard in a dense dark style of its own while the frame keeps the theme of the project. A value, a bar or a badge of a card changes through `gui:set` only when what it shows changes, and the readout counts those changes, with the rows of the berth table, as changes per second. Next to them it shows the time of the profiler scope `ui` of the engine, which holds the layout and drawing of every GUI, and the time of the scope `liveValues`, where the Lua of the test changes the values, with the items in the lists, the cells that the collections keep alive and the memory of Lua. The vessels and the containers are collections of up to 100,000 items that jobs build, and only the items in view move and bind again with `reload`.
- `STR-005` stands its toys on one plinth of the 3D stage in the colors of its palette, and makes each kind of toy once with `graphics3d.newMesh`, with three levels of detail in one set of buffers through `lods`, so a toy far away draws with fewer faces and the toys outside the view of the camera are never drawn. The test keeps every toy in one list and its matrix in one float buffer of 16 floats for each toy, and each frame one `world:setTransforms` call hands every matrix to the render world. The panel adds and removes toys twenty thousand at a time up to 100,000, moves every toy every frame, half of them each frame or none, and turns the levels of detail and the shadows of the sun on and off. The readout adds the toys, the toys drawn and outside the view from `instances3D` and `culled3D` of the statistics, and the time of the profiler scopes of the motion and the placing. A tap sends a wave through the field, plus and minus or the north and west buttons change the count, N changes the motion and L turns the levels of detail on and off.
- `STR-006` lights a town at night on the plinth of the 3D stage, whose sun and sky the test dims, and whose houses and roofs in the colors of the palette are placed once from one float buffer. Each lantern is a point or a spot light of `world:addLight` with a bulb of the unlit material tinted with its color, and each frame the lanterns move on circles of their own and their bulbs move through one `world:setTransforms` call. The view splits what the camera sees into clusters and lights each surface with the lights of its cluster alone, and it takes at most 128 lights, so the farthest and dimmest lanterns go dark once more reach the view. The panel sets 50, 200, 500 or 1,000 lanterns, their kind, their reach from 2 to 10 meters and whether they move, and a tap calls them to a point for a few seconds. The readout adds the lights in the world, the lights the view takes and cuts from `lights3D` and `lightsCut3D`, and the time of the Lua that moves them. Plus and minus or the north and west buttons change the count, K changes the kind and M stops and starts the lanterns.
- `STR-007` lays the square on the plinth of the 3D stage, with walkers, a fountain and planters in the colors of its palette, bakes the navigation mesh of the square with `buildAsync` and runs up to 1,000 walkers as agents of one crowd of `haylen.navigation3d`, which steer around each other, the fountain and the planters. One walk clip of `haylen.animation3d` plays for every walker in one pose batch over a skin of seven bones, and `batch:readPalettes` reads the matrices of every joint into one float buffer. Each walker is six parts, its body, head, arms and legs, and each part follows its joint, with every matrix handed to the render world in one `world:setTransforms` call. The panel adds and removes walkers a hundred at a time, scatters them and stops and starts the animation, and a tap calls the whole crowd to a point with `crowd:setTargets`. The readout adds the walkers, the parts drawn and the time of the crowd step, the posing and the placing. Plus and minus or the north and west buttons change the count, R scatters the crowd and M stops and starts the animation.
- `STR-008` pours up to 8,000 toy blocks, balls and pills of `haylen.physics3d` in the colors of the palette of the 3D stage into a bin on its plinth in layers, so a pour of thousands lands at once. Every toy is a node of a `haylen.nodes3d` tree with a `body3d` component and a `mesh3d` component, and the tree, its physics world and its render world belong to one world of `haylen.nodes`, so the bodies of the tree build in that physics world and its meshes show in that render world. After each update the engine moves the nodes of the awake bodies to their interpolated places and places only the instances of the nodes that moved, so no Lua runs for each toy and every toy is an instance of one of three meshes, which the renderer draws in a few calls for each pass. A toy at rest keeps its node and its instance as they are, so it costs nothing each frame. A blast is `world:explode` at the point of the pile under a tap, found with `world:raycast`, or in the middle of the pile with the button or B. Toys that rest fall asleep and cost the step almost nothing until a blast wakes them. The readout adds the bodies, the awake bodies, the nodes that moved, which `tree.updatedCount` counts, and the time of the physics step and the threads it ran on. Plus and minus or the north and west buttons pour and remove a thousand toys.
- `STR-009` builds a world of its own under a painted sky and streams its land of 32 by 32 meter chunks around a balloon that the camera follows. A chunk samples its heights with `noise:sampleGridAsync` on the task pool, then a job of `haylen.jobs` builds its vertices, normals and colors by height and slope, with sand, grass, rock and snow, a skirt along its edges and the places of its trees, within the job budget of each frame that the panel sets to 2, 4 or 8 milliseconds. Back on the frame thread the chunk becomes one mesh with three levels of detail over one set of vertices and one shared list of indices, so far chunks draw with a quarter of the triangles. The test builds at most four chunks at once, nearest first, unloads the chunks two past the view distance and drops the builds of a world that a new seed replaced, and it restores the job budget it found when it ends. The panel sets the view distance to 3, 5 or 7 chunks, turns the autopilot on and off and makes a new world. The arrows, WASD, the left stick or the remote turn the balloon and change its speed, P or the south button turns the autopilot on and off, plus and minus or the north and west buttons change the view distance, and a tap sends the balloon to a point of the land. The readout adds the chunks loaded, building and waiting, the instances drawn and outside the view, the triangles of the land in the loaded chunks, the trees, the time of the Lua that streams the chunks and the memory of Lua.
- `STR-010` sets its fountains on a grid on the plinth of the 3D stage, each an emitter of `haylen.particles3d` of up to 16,384 particles with a metal nozzle and one quad whose batch draws its particles in the glow of `categories/effects-3d/glow.lua`. Every frame it calls `emitter:update` of each fountain inside the profiler scope `moving` and `emitter:writeTo` inside the scope `writing`, with the eye of the camera while the sort is on and without it while it is off, and the readout shows both scopes. A tap or the action button calls `emitter:burst` of every fountain, and the tour of the automatic run adds fountains, turns the sort off and on, fills every place, stops the spray, fires a burst and removes the fountains again.
