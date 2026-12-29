# 🧊 3D

The 3D block holds what builds 3D games and apps, starting with the conventions that every 3D module follows. The guides then cover the renderer with its cameras, materials, lights and effects, the glTF models and their animation, the nodes that place objects made of parts, the physics, the particles, the navigation that agents walk by, the terrains, the maps of tiles, the generators of content from a seed and the spatial structures that find things in a world. Its Lua modules end with `3d`, next to the 2D modules, while the math of both dimensions lives in `haylen.math`.

## A first scene

This `source/main.lua` is a whole app. It shows a ball and a box that turns on the ground, under a sky with a sun. A drag of the mouse or one finger turns the camera around them:

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local Yard = {}

function Yard:load()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.world.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.world:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})

    local ground = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(20, 20)}))
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.5}))
    local box = graphics3d.newMesh(graphics3d.primitives.box())
    local grass = graphics3d.newMaterial({baseColor = '#6FA352', roughness = 0.9})
    local paint = graphics3d.newMaterial({baseColor = '#D8432F', roughness = 0.4})
    local steel = graphics3d.newMaterial({baseColor = '#C9CED6', metallic = 1, roughness = 0.2})

    self.world:add({mesh = ground, materials = {grass}})
    self.world:add({mesh = ball, materials = {steel}, transform = m.compose({1, 0.5, 0})})
    self.box = self.world:add({mesh = box, materials = {paint}, transform = m.compose({-1, 0.5, 0})})

    self.camera = graphics3d.newCamera({position = m.vec3(0, 2, 5), target = m.vec3(0, 0.5, 0), clear = 'environment'})
    self.orbit = graphics3d.newOrbitControl(self.camera, {target = m.vec3(0, 0.5, 0)})
    self.angle = 0
end

function Yard:update(dt)
    self.angle = self.angle + dt
    self.box.transform = m.compose({-1, 0.5, 0}, m.fromAxisAngle(m.up(), self.angle))
    self.orbit:update(dt)
end

function Yard:render()
    graphics3d.render(self.world, self.camera)
end

scene.push(Yard)
```

Four things make every picture of 3D, and each has its guide:

- The [render world](render-worlds.md) holds what stands in the scene. Each instance places a [mesh](meshes.md), a shape, with its [materials](materials.md), the look of its surface.
- The [lights](lighting.md) and the [environment](environment.md), the sky around everything, light the world. A lit surface without either stays black.
- The [camera](cameras.md) says where the eye stands and where it looks.
- The function [`graphics3d.render`](rendering.md#views) draws the world through the camera. It belongs in the `render` hook of the scene.

The command `haylen app new my-game --dimension 3d` makes an app that starts in 3D. Without the option it makes an app of 2D, whose `haylen.json` leaves the plugins of 3D out with `"engine": {"remove": ["haylen.gltf", "haylen.navigation3d"]}`, and removing the key `engine` turns it into an app of 3D. An app of 3D carries every feature of 3D, and the [rendering guide](rendering.md#features-of-3d) shows how to keep only those that it uses.

## How to read the guides

A new reader takes these pages in this order: [coordinates](coordinates.md), [render worlds](render-worlds.md), [cameras](cameras.md), [materials](materials.md), [lighting](lighting.md), [environments](environment.md) and [models](models.md). After them, [nodes](nodes.md) place things made of parts, [animation](animation.md) moves them and [physics](physics.md) lets them fall and collide. Read the other guides when you need them.

The first example of a page names every module that it uses. The later ones go on from it and keep its names, such as `world`, `camera` and `m`. Two names stand for things of your app:

- `self` is the scene, the table that `scene.push` receives, as in the hook `load` of the scene above. A line such as `graphics3d.renderWorld(scene.world(self))` belongs in such a hook.
- A function such as `Scene:update(dt)` or `Scene:render()` is a hook of that scene, whatever its name in your app.

## Words of 3D

The guides use these words of computer graphics:

| Word | Meaning |
| --- | --- |
| Compute program | A program of the GPU that computes numbers without drawing, such as the light of a fog. Some devices, such as one that runs WebGL2, cannot run them. |
| Diffuse light | The part of the light that a surface scatters into every direction alike, as chalk does. |
| Draw call | One order to the GPU to draw a mesh, or many copies of it. Fewer of them make a frame cheaper. |
| Exposure | How much light the camera takes in. A higher one makes the image brighter. |
| Fragment stage | The part of a shader that runs for each pixel of a surface and gives it its color. |
| Frustum | The part of the world that a camera sees, a pyramid with its top cut off. |
| G-buffer | Images that hold the depth, the normal and the roughness of the surface behind each pixel of a view, so an effect of the screen reads the shape of the scene from them. The one of Haylen is thin: it leaves out the colors. |
| Half float | A number of 16 bits with a fraction. Images of half floats hold light far brighter than white. |
| Instance | One thing in a render world: a mesh at a place, with its materials. |
| Jitter | A shift of less than a pixel that a view draws with, another one in each frame, so temporal antialiasing sees what lies between the pixels. |
| Level of detail | A simpler version of a mesh, which draws where the mesh is small on the screen. |
| Mip levels | Smaller and smaller copies of a texture. The GPU reads the one that fits the size on the screen, so far surfaces do not flicker. |
| Morph target | A second shape of a mesh, such as a smile, that a weight blends in. |
| Normal | The direction that a surface faces at a point. |
| Normal map | A texture that holds a normal for each texel, so a flat surface takes light as if it had bumps. |
| Pass | One run of the GPU over the things that it draws into one image, such as the shadow map of a light. |
| Pipeline | The programs and the settings of a draw, such as how it blends, which the driver of the GPU compiles together. |
| Quaternion | Four numbers that hold a rotation. The functions of [`haylen.math`](../lua-api/math.md), such as `m.fromAxisAngle`, make them, so you never write the numbers by hand. |
| Skin | What ties the vertices of a mesh to the bones of a skeleton, so the mesh bends as the bones move. The palette of a skin is the list of the matrices of its bones. |
| Specular light | The part of the light that a surface mirrors, sharp on polished metal and blurred on rough stone. |
| Spherical harmonics | A few numbers that hold the soft light that arrives from every direction. |
| Temporal antialiasing | A way to smooth edges that blends each frame with the frames before it, its history. |
| Texel | One pixel of a texture. |
| Tier | One of the two ways the renderer works: `modern` where shaders read buffers of the memory of the GPU, and `portable` on every other device, such as one that runs WebGL2. |
| Tone mapping | The step at the end of a frame that brings light brighter than the screen can show into the range of the screen. |
| Transform | A place, a rotation and a scale together, held in one matrix. |
| Vertex stage | The part of a shader that runs for each corner of a triangle and places it. |
| View | One camera that looks at one world in one frame. |
| Voxel | One small cube of a space that is cut into cubes. |

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Accessibility | How 3D views respect the settings of the person: less motion in cameras and effects, light that does not flash, views for a deficiency of color vision, text and GUIs of the world that follow the text size and the contrast, and what screen readers read of the world. | [`accessibility.md`](accessibility.md) |
| Anchors | GUIs of `haylen.ui` that follow points, nodes and mesh instances of a 3D world as a camera sees them, with their offset and pivot, a scale by the distance, a place on the edge of the view with an arrow, and hiding or fading behind the surfaces of the view. | [`anchors.md`](anchors.md) |
| Animation | Tracks of the properties of nodes, bones and components with step, linear, cubic spline and Bezier keys, clips with their events, the clips of glTF files, players with their loop modes, speeds and events, the edits that trim, join, resample, optimize, compress and make clips additive, skeletons and poses with additive layers, skins with their palettes and the weights of their vertices, skinning on the CPU, crowds, retargeting between skeletons, the animators of nodes with their layers, root motion and script nodes, skeleton modifiers, morph targets with the face expressions of face tracking, and timelines. | [`animation.md`](animation.md) |
| Art styles | How the 3D models look and how to make them: the faceted, rounded, painted, heroic and realistic styles with their proportions, faces, hair, clothes, buildings, nature, colors, materials, light and budgets, the way from an idea to a finished model, the list for its review and the mistakes that make it look amateur. | [`art-styles.md`](art-styles.md) |
| Behaviors | The behavior graphs of `KHR_interactivity` that glTF files hold: how each copy of a model runs its graph, the events between the app and a graph, its variables, the pointers of the objects of a file, selecting and hovering over nodes, graphs with a problem, and the operations that apps and plugins add. | [`behaviors.md`](behaviors.md) |
| Billboards | Sprites and texts in the world: pictures and sheets that stand on their pivot, signs, names and rich text sharp at any distance, how they face each camera or keep their size on the screen, words along a curve, the `sprite3d` and `text3d` components of nodes and what they cost. | [`billboards.md`](billboards.md) |
| Cameras | Where a camera stands and looks, perspective, orthographic, frustum and screen projections, screens that follow the head, stereo cameras with their two eyes, views that keep their shape at every aspect and density, physical cameras with their lens and exposure, viewports, scissors and layers, what a view clears, reversed depth, oblique planes, clip planes, jitter, the samples that smooth the edges of its views, and points of the world and of the screen. | [`cameras.md`](cameras.md) |
| Coordinates | The conventions of 3D: right-handed axes with `y` up, meters, radians, matrices by columns, unit quaternions, counter-clockwise front faces, reversed depth and the range of each graphics API, and light in linear space. | [`coordinates.md`](coordinates.md) |
| Decals | Pictures that a world projects onto its surfaces, such as bullet holes, posters and puddles: placing one by its box, what it changes of a surface, the angles, distances, layers and order that decide where it shows, decals that ride on nodes, and how a view draws them. | [`decals.md`](decals.md) |
| Environment | The sky around a 3D world or camera: one color, panoramas of high dynamic range, cubes, gradients, atmospheres with clouds and stars that follow the sun and the moon of the world, shaders of the app, a studio and debug faces, the time of day, ambient light from the sky, a color, a hemisphere or harmonics, reflections that blur with roughness, backgrounds with a blur of their own, skies captured from the scene, and how the renderer bakes them. | [`environment.md`](environment.md) |
| Fog | The fog of a 3D world or of one camera: how it closes with the distance, mist that lies over the ground, the light it takes from the sky, the glow around the sun, the shafts of light and the lamps in a volumetric fog, volumes of smoke, steam and dust with a place of their own, how it covers the background, and how opaque, transparent and transmissive surfaces and the shaders of an app take it. | [`fog.md`](fog.md) |
| Gizmos | The transform gizmo that moves, rotates and scales a thing with handles that keep their size on the screen, in world or local space, with snapping, axes that fade where they point at the eye, the mouse, touch, keyboards, gamepads and rays of the world, the view gizmo that turns an orbit to an axis, and the handles of plugins and apps. | [`gizmos.md`](gizmos.md) |
| glTF | The glTF 2.0 files that Haylen reads and writes, as GLB or as `.gltf` with files beside it or `data:` URIs inside the package, the three steps of a read, the document with its objects, the rules of the specification that the reader checks, its limits, its extensions, reading from C++ and what a read costs. | [`gltf.md`](gltf.md) |
| Graphics | The map of the 3D graphics: the parts of `haylen.graphics3d`, where their C++ classes and Lua types live, and how they stay apart from the other 3D modules. | [`graphics.md`](graphics.md) |
| GUIs and captions in the world | GUIs of `haylen.ui` on flat and curved panels sized in meters, their sharp text, how the mouse, fingers, controllers and hands press them, the keys and screen readers, panels as layers of a headset, the `guiPanel3d` component of nodes, and captions before the head of the person or over a point of the world. | [`world-guis.md`](world-guis.md) |
| Light probes | The light that the walls of a place throw back onto the surfaces in it: grids of light probes that the renderer captures, when they capture again, grids whose rays follow a world that changes, light that comes around corners, grids that meet, probes with light of the app and what they cost. | [`light-probes.md`](light-probes.md) |
| Large point clouds | Clouds of millions of points, such as the scan of a street: the octree that splits them, streaming the points from their file, how many points a view draws and how wide they are, light with and without normals, the eye-dome lighting, picking, memory and limits. | [`point-clouds.md`](point-clouds.md) |
| Lighting | The lights of a 3D world in physical units, directional, point, spot, ambient, hemisphere, rectangle and disk, the profiles of real lamps and the pictures that lights throw, lights on nodes, the lights that a view takes and cuts, and shadows: the atlas with its cascades and tiles, the filters that soften their edges, the shadows and caustics of transparent surfaces, stencil volumes and planar shadows. | [`lighting.md`](lighting.md) |
| Lightmaps | The light of a place that stands still in images: what baked and real-time light are, the command that bakes the scene of a glTF file, what takes a lightmap and what stays out, one image for many copies and what lightmaps cost. | [`lightmaps.md`](lightmaps.md) |
| Lines and points | Lines and points in the world: widths in points of the screen or in meters, joints, caps, dashes, colors and sizes for each point, points that move in every frame, picking them near a finger, the `lines3d` and `points3d` components of nodes and the lines and points of glTF files. | [`lines-and-points.md`](lines-and-points.md) |
| Material graphs | Materials made of nodes in `.materialgraph` files: parameters, links, the outputs for surfaces, particles, skies, fog and post materials, how a graph compiles and reloads, and graphs that an editor inside an app builds and saves while the app runs. | [`material-graphs.md`](material-graphs.md) |
| Materials | The base color, metal, roughness and textures of a surface, how it reflects light, the models that shade it, contours, the layers of cloth, lacquer, wax and films, textures along the world, relief, details, baked light and displacement, transparency with its order, hashed alpha, transmission and refraction, clip planes that cut a surface open, and material files. | [`materials.md`](materials.md) |
| Meshes | What a mesh is, the attributes of its vertices from lists and from bytes, indices of 16 and 32 bits, submeshes and levels of detail, the checks of a mesh, normals by a smoothing angle and tangents in the MikkTSpace convention, the layouts of the GPU, bounds, draw ranges and dynamic meshes. | [`meshes.md`](meshes.md) |
| Model atlases | Models of 3D as pictures for a game of 2D: the atlas that draws each model into a cell of a texture, the sprite of a model with its pivot and blend, clips and turns, the size of a picture, the light of the models, their shadows on themselves, what a cell keeps out and what redraws. | [`model-atlases.md`](model-atlases.md) |
| Models | The asset `model3d` of glTF files, loading from the package and from bytes, models of other formats that every build converts through Blender, placing a model in a tree of 3D nodes with its skinned meshes, bones and animator, the materials of glTF with their extensions, textures and samplers, and what a model draws. | [`models.md`](models.md) |
| Navigation | What a navigation mesh is, baking a world in tiles from meshes, shapes and terrain, areas with costs and filters, paths that answer full, partial or none, obstacles that carve tiles while the app runs, links across gaps, crowds that avoid each other on the plane of the mesh, agents on nodes, volumes for agents that fly or swim, graphs of waypoints, steering, teleport arcs and what each part costs. | [`navigation.md`](navigation.md) |
| Nodes | What a 3D node tree is, local and world transforms in meters, which parts of the parent a node inherits, how a tree computes only the subtrees that changed and spreads them over the job system, visibility, the enabled state, layers, render order, static nodes and tags, finding, moving and cloning nodes, node events with owners, the data of a node, components that run in bulk in the phases of the frame and what an update costs. | [`nodes.md`](nodes.md) |
| Particles | Emitters and effect files, the shapes they emit from, how particles are born, move, collide and look, observers, sub-emitters, the particles of nodes, trails, liquids, cloth, the modules of plugins, the simulation on the GPU and what particles cost. | [`particles.md`](particles.md) |
| Path tracing | Views that follow the light through their world for soft shadows, light between surfaces and true reflections: the samples and bounces of an image, how it gathers over the frames and tells its progress, saving a finished image, what the paths see and leave out, and what it costs. | [`path-tracing.md`](path-tracing.md) |
| Paths and followers | Components of 3D nodes that relate them to other things: paths through points with tilts and an up that a loop carries, followers with a speed, a loop and a turn, nodes that keep the place of another node, markers of places with their debug drawings and the events of a node that comes on the screen and leaves it. | [`paths.md`](paths.md) |
| Performance | How to find what holds a frame of 3D up, which tool fits which problem, what a view skips, draw distances and levels of detail, occluders, culling on the GPU, moving many instances, pipelines that compile in the background, a world that is ready before it shows and what reaches the GPU. | [`performance.md`](performance.md) |
| Physics | 3D worlds in meters: their settings in `haylen.json`, steps and their passes, sleeping, threads on the job system, the memory of a step and the limits a world reports, a state that repeats to the bit, saves and restores, shapes, bodies, joints, articulations, collision filters, characters, vehicles, soft bodies, ragdolls, the physics of glTF files, contacts, rays and other queries, fracture, the common problems with their solutions, and backends that plugins register in place of the built-in Jolt Physics. | [`physics.md`](physics.md) |
| Pointers over nodes | How the things of a world hear the mouse, fingers, pens and other aims through the `pointer3d` component: clicks, hovers and long presses, drags along an axis or a plane with steps, pinches with two fingers, how the camera and the gameplay share the input, and the behavior graphs of models. | [`pointer.md`](pointer.md) |
| Post-processing | What a view does with its image: automatic exposure, tone mapping with displays of high dynamic range, color grading, bloom, flares, light shafts, depth of field, motion blur, the post materials of an app, and the effects that read the screen, ambient occlusion, contact shadows, reflections and bounced light. | [`post-processing.md`](post-processing.md) |
| Procedural | Content from rules and a seed that repeats to the bit on every platform: solids that players dig, pile up and paint, worlds of blocks and of regions that build again only where something changed, ground that rain wears, forests, trees that grow, buildings of tiles, cities of streets and houses, metaballs, booleans of meshes, textures of noise, how the results reach the renderer, the physics and the navigation, and what each generator costs. | [`procedural.md`](procedural.md) |
| Raw shaders | Shaders of 3D that write their own vertex and fragment stages on the library `haylen/3d/raw3d.glsl` and draw their color as it is in every pass, the functions of each stage, the normal and the depth they give the G-buffer and the shadow maps, shapes that a ray marches through, their variants and the options of their materials. | [`raw-shaders.md`](raw-shaders.md) |
| Reflection probes | What the surfaces of a room mirror instead of the sky: placing a probe by its box, when it captures the world again, reflections that meet the walls, probes that blend into each other, probes that ride on nodes and what they cost. | [`reflection-probes.md`](reflection-probes.md) |
| Render worlds | What the 3D renderer draws: render worlds, mesh instances with handles that outlive removals, picking what lies under the pointer by a ray or through the GPU, the meshes of nodes, things that keep instances of their own, and skinned and morphed instances. | [`render-worlds.md`](render-worlds.md) |
| Rendering | How the 3D renderer draws a render world through a camera: views and their order among the canvases of 2D, render targets, scene transitions, the features of 3D that an app carries, the queues of draws with the depth prepass and render state, light in linear space and color formats, smooth edges, antialiasing and resolution scale, captures and panoramas, gaussian splats, outlines, passes, debug drawings, depth and the renderer from plugins and C++. | [`rendering.md`](rendering.md) |
| Shaders | Which kind of shader fits which look of 3D, from the options of a material to surface shaders, light hooks, material graphs, raw shaders, post materials and compute programs, with the smallest example of a surface shader and of a post material. | [`shaders.md`](shaders.md) |
| Spatial | Which spatial structure suits which task, culling by the camera, queries that allocate nothing, batches of many objects, building and refitting, exact ray casts against meshes, walking a voxel grid and what each costs. | [`spatial.md`](spatial.md) |
| Surface shaders | The surface contract that gives a material its own look in every pass of the renderer, the vertex and surface hooks, the shells of a material, the uniforms and textures of a material, variants, soft and additive surfaces, the time of a world, batches that draw many copies in one call, and the surfaces of the engine for water, foliage with its wind, fur, crowds, impostors, terrains, particles and trails. | [`surfaces.md`](surfaces.md) |
| Terrain | Terrains of heights in meters with holes, a component that draws them at nodes with their colliders, a quadtree level of detail whose chunks meet without cracks, brushes with undo, paint layers and density maps that scatter instances, the surface that paints the layers with blends by height, textures along the axes on slopes and stochastic tiling, the heightfield of physics and the geometry of navigation, and tiles that stream large worlds. | [`terrain.md`](terrain.md) |
| Tile maps | Levels built out of a library of meshes in the cells of a 3D grid: tilesets from the nodes of a model, the 24 orientations of a tile, the component that draws and collides with a map, edits while the app runs, saves, the walkable tiles for navigation and joining a finished map into meshes with lightmaps. | [`tile-maps.md`](tile-maps.md) |
| Volumes | Boxes of values that rays march through, such as scans, heat and fire: the values and their files, from a value to a color, cuts, light, noise, values that change, the `volume3d` component of nodes, picking, limits and cost. | [`volumes.md`](volumes.md) |
| World cells | Worlds too large to load at once, made of cells that load around the viewers and leave behind them: distances and margins, far views that fade into the nodes, changes that come back, loading views, content in groups, servers with several players and worlds of many kilometers. | [`world-cells.md`](world-cells.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.animation3d` | Tracks of every type and interpolation, clips sampled into one float buffer, the clips of glTF documents, clip players with loop modes, negative speeds and events with owners, timelines, animators with layers, transitions and groups, skeleton modifiers, edits of clips, skeletons, poses, skins with matrix and dual quaternion palettes, skin weights of 4 or 8 influences, skinning on the CPU, pose batches for crowds, morph targets and the names of face expressions. | [`lua-api/animation3d.md`](../lua-api/animation3d.md) |
| `haylen.gltf` | Reading glTF 2.0 files into a read-only document whose objects form one graph of tables, accessors read as float buffers and lists of integers, images decoded on the frame thread or the task pool, and documents written as one GLB file. | [`lua-api/gltf.md`](../lua-api/gltf.md) |
| `haylen.graphics3d` | Cameras of 3D with perspective, orthographic, frustum and screen projections, stereo eyes, physical cameras, viewports, scissors, layers, clears, oblique planes, samples and jitter, points projected, unprojected and cast as rays through a destination, meshes on the GPU from lists or bytes with generated normals and tangents, submeshes, levels of detail, draw ranges and dynamic updates, models of glTF files placed in trees of nodes, atlases that draw models as pictures for sprites, lit and unlit materials with metallic shares, roughness and alpha modes, render worlds of mesh instances moved one by one or from float buffers, of sprites, texts, lines and points that face the camera, of volumes of values and of directional, point, spot, ambient, hemisphere and rectangle lights with their shadows, materials with surface shaders of their own and the surfaces of water, foliage, impostors, terrains, particles and trails, batches of many copies in one draw call, the time of a world, and the views that draw them. | [`lua-api/graphics3d.md`](../lua-api/graphics3d.md) |
| `haylen.lighting3d` | Fogs and environments of 3D worlds and cameras: skies of one color, panoramas, cubes, gradients, atmospheres with clouds and stars that follow the sun and the moon of the world, shaders of the app, a studio and debug faces, with their intensity and rotation, the time of day, ambient light from the sky, a color, a hemisphere or harmonics, reflections filtered by roughness and a background with its own blur, the light of light probes, and the light profiles of IES files. | [`lua-api/lighting3d.md`](../lua-api/lighting3d.md) |
| `haylen.navigation3d` | The geometry that navigation meshes bake from, the bake in tiles, `.navmesh3d` files, paths, nearest points, rays, walls and random points, filters of areas, obstacles, links, rebuilds of tiles, crowds of agents read and steered in float buffers, navigation volumes for agents that fly or swim, waypoint graphs and steering agents. | [`lua-api/navigation3d.md`](../lua-api/navigation3d.md) |
| `haylen.nodes3d` | Retained trees of 3D nodes in meters with local and world transforms, parts of the parent that each node inherits, visibility, enabled states, layers and tags, moves that keep the world place, clones, listeners of node events with owners, bulk moves in float buffers, updates of the changed subtrees only on the job system, native properties for tweens, paths with their followers, components of registered types that run in bulk in the phases of the frame and the cells of large worlds that load around their viewers. | [`lua-api/nodes3d.md`](../lua-api/nodes3d.md) |
| `haylen.particles3d` | Particle emitters of 3D with their options, their simulation on the GPU, observers, composite systems, trails, shapes of meshes, grounds of heights, vector fields, liquids, cloth and `.particles3d` effect files. | [`lua-api/particles3d.md`](../lua-api/particles3d.md) |
| `haylen.physics3d` | 3D physics worlds in meters with their settings, steps, statistics, state hashes, owners and backends, their bodies, joints and collision filters, the collision shapes of the bodies, rays and shape casts, characters, vehicles, soft bodies, ragdolls, articulations, force fields, fracture and the senses of agents. | [`lua-api/physics3d.md`](../lua-api/physics3d.md) |
| `haylen.procedural3d` | Content from rules and a seed, the same on every platform and with asynchronous versions: solids that players dig and paint, worlds of blocks, worn ground, things spread over surfaces, trees, buildings of tiles, cities with their houses, metaballs, booleans of meshes and textures of noise that repeat. | [`lua-api/procedural3d.md`](../lua-api/procedural3d.md) |
| `haylen.spatial3d` | Spatial hashes, loose octrees, dynamic AABB trees, bounding volume hierarchies and k-d trees with box, sphere, point, frustum, ray and nearest queries and batches of many objects, the bounding volume hierarchy of a mesh for exact ray casts and closest points, and the walk of the cells of a voxel grid. | [`lua-api/spatial3d.md`](../lua-api/spatial3d.md) |
| `haylen.terrain3d` | Terrains of heights with height, normal and ray queries, the terrains of nodes with their files and colliders, holes, brushes with undo, paint layers, density maps and scatter, chunks of a level of detail without cracks and their meshes, the surface that paints the layers, the heightfield shape of physics, the geometry of navigation, the streaming of tiles, and tilesets with the tile maps that draw them. | [`lua-api/terrain3d.md`](../lua-api/terrain3d.md) |
