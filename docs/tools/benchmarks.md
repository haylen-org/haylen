# ⏱️ Benchmarks

This guide explains how the benchmarks of the engine measure the renderer on the GPU devices of a machine, how to run them on each graphics API and what their numbers mean. The [`engine bench` command](build.md#engine-bench) of the build guide lists every benchmark and what it measures.

## Two ways to draw

Most benchmarks run the engine on the headless platform, the platform of the engine tests. By default it draws through the null GPU device, which takes every draw call and upload without a GPU. So the numbers show what the frame thread spends to record, sort, batch and submit a frame, and they are the same on every machine with the same processor.

The benchmarks that draw also run on a real GPU device of the build. The option `--graphics-api` names the graphics API, and the option `--gpu` runs the benchmark once on every API that the build compiled:

```sh
haylen engine bench --suite render2d --graphics-api vulkan
haylen engine bench --suite render2d --gpu
haylen engine bench --suite particles2d --gpu
```

The benchmarks that draw are `render2d`, `render3d`, `ui`, `particles2d`, `nodes2d`, `animation2d`, `physics2d` and `sprites2d`. The others measure the CPU alone, so they take neither option.

The `render3d` benchmark draws with the shader packages of 3D that the build keeps in `share/haylen/shaders` next to its folder `bin`, as the players of an SDK do, and stops with a sentence that says so when they are missing. A row whose frames stopped with an error of the app prints that it failed instead of its numbers, so no row times frames that draw nothing.

## How the headless benchmarks draw on a GPU

A headless benchmark that names an API makes the device of that API without a window. The device draws every frame of the engine offscreen: each pass that would draw into the window draws into a render target of the size of the framebuffer of the headless platform, 1920 by 1080 pixels, with one sample. Every other pass, such as a render target or a lit scene, draws as it does in an app. The frames present nothing, and the device runs without the validation of its API, as an app of the Release configuration does. OpenGL draws through an offscreen context, the same one that the [GPU tests](testing.md#the-gpu-tests) use: a pixel buffer of EGL on Linux and a hidden window of WGL on Windows.

So the GPU does the real work of every frame, and the device waits for it as it does in a window, through its fixed number of frames in flight. A device that cannot start on the machine, such as Vulkan without a driver, prints the reason, and `--gpu` goes on with the next API. A device that the GPU loses while the benchmark measures, such as in a reset of the GPU, stops the benchmark with the reason and the exit status 4, since the frames after it measure nothing. The offscreen context of OpenGL asks to be lost when the GPU resets, as the contexts of apps do, so a reset ends that way instead of in a wait for a frame that the GPU never finishes.

The benchmark `sprites2d` is an app that opens a window of the player instead. The option `--graphics-api` reaches the player, which tries that API first and the others of the platform after it, so the first line of the output names the API that the window took.

## What the numbers mean

The first line of a headless benchmark names the graphics API and the GPU it draws through, such as `Graphics API "vulkan" on "llvmpipe (LLVM 19.1.7, 128 bits)"`, or the null device. Every benchmark prints its rows through one table, which times each run of a row on its own, so a row shows how the runs spread and not only their average. Each table starts with these columns:

| Column | Meaning |
| --- | --- |
| `Average ms` | The average time of one run of the row, such as one frame, one step of a world or one pass over a file. In the `particles2d`, `nodes2d`, `animation2d` and `physics2d` benchmarks it is the part of the frame that the row measures, such as building the instances of the emitters, and in the `render2d`, `render3d` and `ui` benchmarks the whole frame. |
| `P50 ms` | The median: half of the runs took this time or less. |
| `P95 ms` | The time that 95 runs in 100 stayed within, which shows the slow runs that a game feels as a hitch. |
| `P99 ms` | The time that 99 runs in 100 stayed within, which shows the rare spikes, such as a collection of the garbage of Lua. |
| `Runs` | The number of runs that the row timed. A row of one run, such as building a release, shows the same time in every column. |

The columns that follow depend on the benchmark:

| Column | Meaning |
| --- | --- |
| `Frame ms` | In the rows that draw whole frames, the average CPU time of a whole frame, from its start to the return of the submission. On a real device it includes the time the frame thread waits for the GPU when the GPU falls behind. So a frame bound by the GPU shows the time of the GPU here too. |
| `GPU ms` | The average time the GPU took for a frame, from the timestamps of the API, where the device measures it. A dash means the null device or an API that cannot measure it. The value of each frame arrives a frame or two late, so short measurements read a little of the frames before them. |
| `GPU P50 ms`, `GPU P95 ms`, `GPU P99 ms` | In the `render2d` and `render3d` benchmarks, the median of the times the GPU took and the times that 95 and 99 frames in 100 stayed within, so a frame that the GPU draws much slower than the others shows. A dash means what it means for `GPU ms`. |
| `Draws`, `Instances`, `Upload KB` | In the `render2d` and `render3d` benchmarks, the draw calls, the instances and the uploaded kilobytes of the last frame, of every renderer of the frame. |
| `Allocs`, `Alloc KB` | In the `render2d` and `render3d` benchmarks, the allocations of the frame thread and their kilobytes, on average per frame. |

A benchmark written in Lua, such as the `lua` suite, prints through the same table with the module `benchmark`, which its program adds to the Lua of its package. The function `benchmark.titles(subject, columns)` starts a table with the titles of the columns that its rows add, and `benchmark.row(name, milliseconds, values)` adds the row of a list of the milliseconds of each run, with one value for each of those columns:

```lua
local benchmark = require('benchmark')

benchmark.titles('Lua hits of 2D physics', {'Hits seen'})
benchmark.row('4000 boxes with hits through batch', milliseconds, {hits})
```

The `lua` suite also calls the engine 100,000 times in a round for each kind of call, a method, the read and the write of a property, a vector made and added, the property of a node and a function that the engine calls back, so a millisecond of its row is 10 nanoseconds of a call. It also moves a flock of 100,000 3D nodes in every frame, once with a write of `node.position` for each node and once with one `tree:writeTransforms` of a list of `tree:newNodeList` that the engine reads in place, both with the update of the tree, so the difference between the two rows is what a call of Lua for each node costs.

## The benchmarks of 3D

The benchmarks of 3D are suites of their own, named after the subject with `3d` at the end:

| Suite | What it measures |
| --- | --- |
| `render3d` | Whole frames of 3D views: lit boxes, a million triangles, small triangles under a thousand lamps, meshes of a million triangles, a hundred thousand instances, ten thousand rocks and people, 500 materials, glass and layers over the screen, a body that a plane cuts, up to a thousand lamps, shadows, water, two eyes in stereo, characters, gaussian splats, and on a GPU a million particles, liquids, cloths and the rays of path tracing. |
| `nodes3d` | The update of a tree of 100 thousand nodes, and a world of 65,536 cells around a viewer at rest and one that flies. |
| `animation3d` | Clips, poses, a crowd of 500 characters of 64 joints and skinning on the CPU. |
| `physics3d` | Piles of up to 10 thousand boxes, a chain, 100 ragdolls, 100 cars, queries, senses, events and the hand-over of bodies to meshes from Lua. |
| `navigation3d` | The bake of a navigation mesh and of a volume for flying agents, their paths, and the steps of a crowd of 2000 agents. |
| `particles3d` | One emitter of about 50 thousand particles on one thread and on the job system, its sorted batch, 500 small emitters, and a liquid by each method and two cloths on the job system. |
| `models3d` | The steps of reading a large glTF file, its load as an asset, cold, warm and in the background, and the mesh tools. |
| `terrain3d` | The chunks, brushes, queries and scattering of a large terrain. |

The calls of Lua that move many 3D objects at once have rows in two suites: the nodes in `lua`, and the bodies of physics in `physics3d`.

On a real device, the `render3d` benchmark first times starts of its app, from the restart up to the first whole frame of a small scene of 3D: five starts that each find no kept pipelines, and five that take the [pipelines that an earlier start kept](../graphics/rhi.md#pipelines-that-outlive-the-run). The difference between the two rows is what the kept pipelines save. The line under each row tells how many pipelines its last start compiled and how many it took. A driver with a cache of its own, as most desktop drivers have, makes the first row faster than the first start on a fresh machine.

The `render3d` benchmark measures a 3D view of the whole screen, 768 lit boxes on a floor under a sun with four cascades of shadows, once with one sample in each pixel and once with the default samples of the device, so the difference between the two rows is what the samples that smooth the edges of 3D views cost on that GPU, once in stereo, a view for each of two eyes side by side, once with outlines around the boxes, once with the ambient occlusion of the view, whose difference from the row of the default samples is what its G-buffer, its horizons and its denoiser cost, then a lit floor that covers the screen through a view whose effect writes no light of the screen and through one whose effect writes the occlusion image, both with the same G-buffer, so the difference between those two rows is what the lit program pays on each pixel to read the light of the screen, and once more in the rows `lights-256` and `lights-1000` with 256 and 1000 lamps over the boxes, all of which the view takes while its clusters hand each surface only the lamps that reach it, and in the row `lights-1000 turning` with a camera that turns a little in every frame, so the view lists the lamps of its clusters again in every frame, through compute programs on a device with compute and on the CPU elsewhere. It then measures 100 spot lights that cast shadows, each over a box, while nothing moves, so the shadow atlas keeps every tile and draws none, with one box that moves in every frame, which draws only the tile of its spot, with every spot moving, which draws all 100 tiles in every frame, so the difference from the first row is what the cache of the atlas saves, and still again with the soft shadows of the `pcss` and `vsm` filters, whose difference from the first row is what the view pays to filter them. Two more rows light the boxes with a wide sun that moves in every frame and casts four cascades, with `pcf` and then with `pcss`, so their difference is what the pyramids of the four cascades and their filter cost together.

The rows of large scenes of the `render3d` benchmark each push one part of the renderer. The row of 1 million still triangles draws dense meshes that stay, so it shows the cost of the vertices. The rows of 100 thousand instances with culling show a camera that sees a part of a field, once still and once while it turns, so the difference is what culling a changed view costs. The three rows of 10 thousand meshes draw one town of houses that are each a mesh of its own, share a material and never move: with buffers of their own, in one [pool](../lua-api/graphics3d.md#graphics3dnewmeshpooloptions), and joined as [the option `mergeStatic`](../3d/models.md#loading-a-model) of a model joins them, so the differences are what the draws of many meshes cost. The row of 500 materials draws one mesh with 500 lit materials, so it shows the cost of a change of material, and the row after it moves the roughness of 200 of them in every frame, so the difference is what an app pays for materials that it animates. The two rows behind glass draw the same spheres through a pane that covers the screen, once as a thin wall and once as a thick slab, so the difference is what the search for the scene behind each pixel costs. The four rows behind a layer draw them through the same pane as an opaque and a masked surface, as a soft particle that covers the screen, and as an opaque one that a [clip plane](../3d/materials.md#cutting-surfaces-with-planes) crosses outside the screen, so the last one against the first is what a cut costs a surface that covers the screen. The two rows of a cut body look into a ball whose near half a plane takes away, once with the inside of its mesh and once with a [cap](../3d/materials.md#caps) over it, so the difference is what the cap costs. The rows of 10 thousand rocks draw rocks of a hundred kinds: all of them, with a ridge that hides the ones behind it, only those within 80 meters through the [draw distance](../3d/performance.md#draw-distances-and-levels-of-detail), with a bias that picks coarser levels of detail, and joined into 100 groups that a far camera draws as one mesh each. The rows of 10 thousand people draw one skinned mesh through a [vertex animation](../3d/surfaces.md#crowds), once still and once with each person in a clip of its own. The last two rows draw 100 thousand boxes in two batches of 50 thousand, once at rest and once with every box moving.

The rows of the lit ground of the `render3d` benchmark tell what small triangles cost the light of a view. Each row draws the same flat ground over the whole screen under a thousand lamps, with the [depth prepass](../3d/rendering.md#depth-prepass) and ambient occlusion, split into squares of about 64, 8, 4 and 2 pixels, each of two triangles. A GPU shades squares of two by two pixels, so a triangle that touches one of the four pays for all of them. On a device that measures its passes, the line under each row gives the time of the prepass, of the color pass and of the frame, and the line after it gives what the color pass takes past the one of the largest squares, without the time that the prepass takes more too, since that part is the work of the vertices and the edges. A renderer that lights each pixel once, after its surfaces drew, would save that light alone.

The row of the 20 meshes of a million triangles of the `render3d` benchmark walks between statues with the levels of detail of [`meshTools.generateLods`](../lua-api/graphics3d.md#mesh-tools). The lines under it come from the processor, so they are the same on every machine: the triangles of the statues at their first level, those that the culling of whole statues, their occlusion and their levels leave to draw, and the share of these that a culling of meshlets, small groups of up to 124 triangles, would leave out, because the group lies out of the view, faces away from it or hides behind other surfaces. The GPU drops a triangle that faces away by itself after its vertices ran, so that share saves the work of the vertices alone.

On a real device whose compute programs bind eight storage buffers, the `render3d` benchmark also counts the rays that the GPU follows in a second through the trees that [path tracing](../3d/path-tracing.md) reads. A tree here is a hierarchy of boxes, one over the statues of a room and one over the triangles of each statue, so a ray skips whatever lies outside the boxes that it crosses. The room holds 256 statues of 200 thousand triangles. Its three rows each follow about a million rays: those of a camera, which run side by side, those that scatter off the floor in every direction, which are the hardest for a GPU, and those from the floor to a lamp, which stop at the first surface in their way, as the rays of a shadow do. On a device that measures its passes, the line under each row gives the rays in a second. The lines after the three rows give the time until the first trees of the room stand, which the workers build over several frames, and, while one statue turns in every frame, the time between two new trees over the statues with the part of it that the frame thread spends.

The `algorithms` benchmark lists the lights of the clusters of a 3D view of 1920 by 1080 pixels under 1000 lamps that move in every frame, once on the CPU, as a device without compute lists them, and once only planned, the boxes of clusters that each lamp reaches, as a device with compute plans them before its dispatches list them, so the difference between the two rows is the work that compute takes off the frame.

The `render3d` benchmark also draws 500 characters of 64 joints that bend every frame, twice. The CPU row bends the vertices of each character on the frame thread and uploads them into a dynamic mesh of its own, while the GPU row draws 500 instances of one skinned mesh and hands each its palette, which the vertex stage bends it by, so the difference between the two rows is what skinning on the GPU saves the frame thread.

The `render3d` benchmark also draws a hill of 250 thousand and of a million [gaussian splats](../3d/rendering.md#gaussian-splats), each once with a camera that holds still, whose order lasts, and once with one that goes around the hill, so the splats sort again in every frame. The difference between the two rows of a hill is what the sort costs, on the GPU where the device runs compute programs and on the workers of the task pool elsewhere, and a device that samples no images of floats says that it has no such rows.

On a real device whose compute programs move the [particles of 3D](../3d/particles.md#gpu-simulation), the `render3d` benchmark also draws a fountain of a million particles, once with particles that add their light and draw in any order, and once with particles that blend, so the difference between the two rows is what their sort by depth costs. It then draws a tank where a dam of liquid breaks, once with each method, and two cloths in the wind, one of 651 points, such as a flag, and one of 16 thousand points. The `particles3d` benchmark times smaller liquids and cloths of the same points on the worker threads, which is what the same objects cost on a device without compute programs, such as one of WebGL2.

The `render3d` benchmark also measures a sea of waves that covers the screen over a bank of sand, once with a hard edge where the water meets the sand, once with the soft edge of `softDistance`, which fades the water over its first meter of depth, and once with 8 boxes that keep the water out on top of that. On the Apple M5 Pro at 1920 by 1080 pixels with 4 samples, the median of five runs of the GPU time of the water was 3.2 ms, the soft edge added about 0.3 ms and one draw, the G-buffer that gives the water the depth of what lies under it, and the 8 boxes added about 0.4 ms more. The rows after them each add one part to that water: the wake of a boat, in still water and in a current, the short waves of a wind, clear water with each of its [reflections](../3d/surfaces.md#reflections), clear water in motion with and without caustics, and the view from below the surface, once as if through air and once through water.

The `render3d` benchmark also measures a bin of 4000 toys of three meshes, each with a tint of its own, under a sun with four cascades of shadows, placed in every frame with `RenderWorld3D::writeTransforms` from the 7 floats of each toy that 3D physics hands over, once with every toy at rest and once with every toy moving. The row of the toys at rest shows that a transform that does not change uploads nothing, the row of the moving toys shows what placing and uploading every toy costs, and the line under each row gives the time that placing the toys takes in each frame. On the [modern tier](../3d/post-processing.md#tiers), where the records of the toys lie in a storage buffer and the stream of each view holds only their indices, the row of the moving toys sends about 507 KB in each frame, where a stream of the records themselves sends about 2250 KB.

The `physics3d` benchmark steps its pile of 4000 boxes once more in a world with room for 65536 contacts, as a bin of thousands of toys asks for, whose step memory follows those limits. It also hands 4000 3D bodies over to the mesh instances of a render world from Lua, as a frame of a game does, through a list of `world:newBodyList` and a list of `view:newInstanceList` that the engine reads in place, once while the bodies rest and once while they move, and times only the hand-over. On an x64 machine of the cloud the hand-over takes about 0.1 milliseconds at rest, where the render world places again only the instances whose floats changed, and about 0.2 milliseconds while every body moves, since no Lua runs for each body.

The allocations of the `render2d` and `render3d` benchmarks on a real device include what the device and the driver of its API allocate through the allocation functions of C++. The Metal driver of Apple, for example, allocates two small blocks for every command buffer and a few more for every copy into a buffer, which the device of the engine cannot avoid, so a scene that allocates nothing on the null device shows two allocations per frame on Metal while nothing in it changes, and more in the frames that write what changed.

## Phones and the Apple TV

The benchmarks run on phones and on the Apple TV too, so the numbers of a modest device show what a frame costs where it matters most. The option `--target` builds the benchmark for the device in Release, runs it there and shows the same report as on a machine:

```sh
haylen engine bench --suite nodes2d --target android --gpu
haylen engine bench --suite core --target ios-simulator
haylen engine bench --suite render2d --target ios --device <udid>
haylen engine bench --suite core --target tvos-simulator
haylen engine bench --suite render3d --target tvos --graphics-api metal --device <udid>
```

On Android, a benchmark that draws runs inside the test app of the GPU tests, whose APK carries the library of the benchmark, since some devices give the Vulkan driver only to apps. The other benchmarks run as programs that adb pushes into a folder of their own on the device, which the run removes afterwards. On a simulator of iOS or tvOS every benchmark is a program that the simulator starts, which writes its rows into a file of this Mac. On an iOS or tvOS device every benchmark runs inside the test app, which Xcode signs for the team of `HAYLEN_APPLE_TEAM`, and the app of the `lua` suite carries the package of the benchmark in its resources. The test app writes the rows of the benchmark into its files, which on tvOS lie in its caches, the one folder that the system lets an app write. The run copies them back and uninstalls the app. The command `haylen devices` lists the names and identifiers that `--device` takes.

A simulator draws through the GPU of the Mac, so its numbers say nothing about a phone or an Apple TV. It shows that a benchmark runs there.

The phones of AWS Device Farm run the benchmarks without a phone at hand. The option `--device-farm` names them by the names that Device Farm gives them:

```sh
haylen engine bench --suite physics2d --target android --device-farm "Google Pixel 9" --device-farm "Samsung Galaxy S25"
haylen engine bench --suite lua --target ios --device-farm "Apple iPhone 16"
```

The run creates a project of Device Farm and runs the benchmark once for each graphics API on every phone. On Android it uploads the test app, a test package with the program of a benchmark that draws nothing and a test specification, whose commands run on the host of each phone: they start the benchmark through adb and keep its rows and its exit status with the files of the job. The hosts of iPhones and iPads start apps only through XCTest, and they read no files of an app. So on iOS the run uploads the test app and the runner of the UI tests of apps with the test of `engine/bench/support/apple/BenchmarkTests.swift`. The test launches the app with `--show-results`, which keeps the app open once the benchmark ends and shows its exit status and its rows in its window. The test reads them through the accessibility tree and prints them into its log. The run downloads the files of every job and shows one report for each phone. Whatever the run ends with, it deletes the project and checks that it is gone. The [hardware testing guide](hardware-testing.md#real-devices-on-device-farm) gives the cost and the credentials.

## What a frame may cost

A budget is the most time that a row may take. An app that draws 60 frames in a second has 16.7 milliseconds for each one. On the Mac these budgets leave half of that for the app itself, and on a modest phone and the Apple TV 4K of the first generation the scenes of the suites may fill it:

| Rows | A Mac with an M4 | A modest phone, such as one with an Adreno 610, and the Apple TV 4K of the first generation |
| --- | --- | --- |
| A whole frame of `render2d` or `render3d` | 8 ms on the CPU and 8 ms on the GPU | 16 ms on the CPU and 16 ms on the GPU |
| A simulation: the steps of `physics2d`, `physics3d`, `navigation3d`, `particles2d`, `particles3d`, `nodes2d`, `nodes3d`, `animation2d`, `animation3d` and `terrain3d` | 2 ms | 4 ms |
| A load or a bake, such as reading a model, building a navigation mesh or compiling pipelines at the start | No budget, only its number | No budget, only its number |

The CPU and the GPU work at the same time, so each one has the whole budget. Compare the CPU with `Average ms` and the GPU with `GPU ms`. Where the GPU is the slower one, the time of the CPU holds the wait for it, as [the columns](#what-the-numbers-mean) explain. The rows were made to push one part of the engine, so a row over its budget tells which count an app has to keep lower on that device.

The counts of a row stand in three places. Its name says how much it holds, such as `3D pile of 4000 boxes falling, 4 threads`. The columns `Draws`, `Instances` and `Upload KB` of `render2d` and `render3d` say what its last frame drew. The program of the suite in `engine/bench/`, such as `Render3DBenchmark.cpp`, builds the scene, with its counts as constants.

## Software rasterizers

Machines without a GPU, such as containers and the runners of continuous integration, draw through software rasterizers: Mesa lavapipe for Vulkan and Mesa llvmpipe for OpenGL on Linux, WARP for Direct3D on Windows, and SwiftShader for WebGPU in a headless Chrome. They draw the same pixels as a GPU, but on the processor. So their numbers measure the processor and the rasterizer, not a GPU, and they only compare runs on the same machine. A report of such numbers names the rasterizer, which the first line of the output gives. The timer queries of OpenGL on llvmpipe measure only how long the commands take to reach the rasterizer, which draws them later on its own threads, and the first query of a context reports a time far longer than the run. So on llvmpipe the `GPU ms` of OpenGL means little, and `Frame ms` shows the cost of the frame.

To measure Linux in a container, run the benchmarks of a Linux build there with the Mesa drivers installed, such as the packages `mesa-vulkan-drivers` and `libgl1-mesa-dri` of Ubuntu:

```sh
haylen engine bench --suite render2d --gpu
```

## Comparing runs

The first line of each table names the GPU, which matters on a laptop with two GPUs. Direct3D and Vulkan take the most powerful GPU, while OpenGL on Windows draws on the GPU that the driver gives the process, often the integrated one. So the tables of two APIs can come from two GPUs of one machine.

Numbers compare well only on one machine at a time, in the Release build that `engine bench` makes, with the machine idle and plugged in. Compare `Frame ms`, or `Average ms` in the benchmarks `render2d`, `render3d` and `ui`, whose rows are whole frames, to see what each API costs the frame thread, and `GPU ms` to see what it costs the GPU. A frame whose `Frame ms` stays well above its `GPU ms` is bound by the CPU, and one whose `Frame ms` follows its `GPU ms` is bound by the GPU.

## The file of the results

A benchmark also writes each row into a file when the variable `HAYLEN_BENCHMARK_RESULTS` names one, one line of JSON for each row, so a tool reads the results of a run without reading the table. The `engine bench` command reads that file to show the same report on every machine and device. Each line holds the name of the row, its runs, its average and percentiles in milliseconds and the columns of the benchmark by their titles:

```json
{"name": "Pile of 4000 boxes, 4 threads", "runs": 240, "average": 1.53, "p50": 1.49, "p95": 1.71, "p99": 1.92, "columns": {"Frame ms": "-", "GPU ms": "-"}}
```
