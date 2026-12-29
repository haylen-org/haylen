# 🖌️ Surface shaders

This page explains surface shaders, the shaders that give a material of 3D its own look: the surface contract that they follow, the two hooks they write, the uniforms and textures of their materials, the variants they compile into, soft and additive surfaces, the time of a world, the batches that draw many copies in one call and the surfaces that the engine brings for water, foliage, meshes that bend along a curve, impostors, terrains, particles and trails.

## What a surface shader is

A material of 3D draws with the standard surface of the engine, the metallic and roughness model of glTF with its factors and textures, unless it names a surface shader. A surface shader decides two things in its place: where each vertex goes, and what each point of the surface shows, its color, alpha, normal, metallic share, roughness, occlusion, emission and transmission. Everything else stays the work of the renderer: the lights, the shadows, the effects of the screen, the transparency, the G-buffer and the shadow maps.

A surface shader is a source in the [Haylen shader language](../graphics/shaders.md#the-haylen-shader-language) that includes `haylen/3d/surface3d.glsl`, the surface contract. The contract declares one program, `surface3d`, with a variant for every pass, mesh and material, so a surface shader of an app or a plugin draws in every pass that the surfaces of the engine draw in: the depth prepass, the G-buffer, the lit and unlit passes, weighted transparency, transmission and the shadow maps. The surfaces of the engine use the same contract, so an app reaches everything they do.

## Writing a surface shader

A source includes the contract and defines two blocks. The block `surface_vertex` defines `void haylen_vertex(inout HaylenVertex v)`, which may move each vertex, and the block `surface_fragment` defines `void haylen_surface(HaylenFragment f, inout HaylenSurface s)`, which fills the surface of each point. Each block declares the uniform blocks and textures it reads. A hook that a surface does not need stays empty: an empty vertex hook keeps the vertex as the mesh places it, and an empty surface hook keeps the surface that the contract starts with, white and opaque.

This source makes a surface of lava that flows and glows:

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=6) uniform lava_material {
    vec4 lava_hot;
    vec4 lava_flow;
};

layout(binding=0) uniform texture2D lava_noise;
layout(binding=0) uniform sampler lava_noise_sampler;

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec2 uv = f.uv + lava_flow.xy * f.time;
    float heat = texture(sampler2D(lava_noise, lava_noise_sampler), uv).r;
    s.base_color = vec3(0.05, 0.02, 0.01);
    s.roughness = 0.8;
    s.emission = lava_hot.rgb * heat * lava_hot.a;
}
@end
```

The tooling compiles every source under `content/shaders/` that includes `haylen/3d/surface3d.glsl` into a `.shader` package, as the [shader guide](../graphics/shaders.md#compiling) explains, and a material takes the shader in its `shader` option. Its uniforms and textures take their values through `material:set`:

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local lava = graphics3d.newMaterial({shader = assets.shader('shaders/lava.shader')})
lava:set('lava_hot', {r = 4, g = 1.2, b = 0.2, a = 1})
lava:set('lava_flow', {0.02, 0.01, 0, 0})
lava:set('lava_noise', assets.texture('textures/noise.png', {colorSpace = 'linear'}))
```

A source that declares a `@program` of its own next to the contract stops the command with `The surface shader <file> declares a "@program", while "haylen/3d/surface3d.glsl" declares the program of every surface shader. Remove its "@program" line.`, and a shader that is neither a surface shader nor a [raw shader](raw-shaders.md) raises `The shader "<name>" is neither a surface shader nor a raw shader of 3D. Compile it from a source that includes "haylen/3d/surface3d.glsl" and declares no program of its own, or that includes "haylen/3d/raw3d.glsl" and declares the program "raw3d".` in `graphics3d.newMaterial`.

The renderer fills the uniform blocks, textures, samplers and storage buffers of the shader library itself, so a surface shader works only with the library that the engine was built with. Before the renderer makes a program of a variant of a surface shader, it checks that every binding of the library that the code of the variant for the GPU device declares is one that the standard surface or a surface shader of the engine declares with the same slot, size and type, or, for a block that none of them reads, such as the attributes of instances, the small package that the engine embeds for this check, which a renderer of a plugin checks the same way with `Shader::sharesLibraryWith`. Only the code that the device runs counts, since the library binds a data image in place of storage buffers for a device without them, such as WebGL2, and the shaders of the engine carry only the languages of the devices of their build. A shader that another version of the library compiled, such as one whose lights take another slot, fails at its first draw with `The shader "<name>" was compiled with another version of the shader library. Run the app with "haylen app run", which compiles its shaders again.`, and nothing of it reaches the GPU device.

## The vertex hook

The vertex hook takes a `HaylenVertex` and changes the fields it wants to change. The renderer calls it once for the vertex of the frame and once for the vertex of the frame before when the G-buffer draws its motion, so a surface that the hook moves, such as waves, shows its motion to the effects that read it.

| Field | Type | Meaning |
| --- | --- | --- |
| `object_position` | `vec3` | The position in the space of the mesh as the mesh was made, before a skin or morph targets move it, which only reads. |
| `world_position` | `vec3` | The position in the world in meters, in the pose of a skinned or morphed mesh, which the hook may move. |
| `world_normal` | `vec3` | The normal in the world, which the hook may turn. |
| `world_tangent` | `vec4` | The tangent in the world with its sign, which the hook may turn. |
| `uv` | `vec2` | The first texture coordinates. |
| `uv1` | `vec2` | The second texture coordinates, the first ones of a mesh without a second set, or zero for a mesh without texture coordinates. |
| `color` | `vec4` | The color of the vertex in linear light. |
| `custom0`, `custom1` | `vec4` | Two values of the hook's own, zero by default, which reach the surface hook. |
| `model` | `mat4` | The world matrix of the instance, or of the copy of a batch. |
| `normal_matrix` | `mat3` | The matrix that takes a normal of the space of the mesh into the world, not of unit length, which reaches the surface hook of a lit surface in the variants of `extensions`. It holds the turn and the scale of the instance alone, and `haylen_deform_turn(v.previous)` gives the turn of the skin of the vertex. |
| `tint` | `vec4` | The tint of the instance in linear light. |
| `custom_data` | `vec4` | The [custom data](#custom-data-of-instances) of the instance, or of the copy of a batch that gives each one its own. |
| `shell` | `float` | The place of the copy among the [shells](#shells) of its material, from 0 on the skin to 1 on the outermost shell, in the variants of `shells`, and 0 elsewhere. |
| `barycentric` | `vec3` | The [barycentric coordinates](#edges-of-the-triangles) of the vertex in the variants of `barycentric`, and 1 in all three elsewhere. |
| `time` | `float` | The time of the world in seconds, or its time in the frame before. |
| `eye`, `right`, `up` | `vec3` | The position of the camera and its right and up axes in the world. |
| `previous` | `bool` | Whether this is the vertex of the frame before. |

A surface that turns toward the camera takes the line to it from `haylen_toward_camera(point)`, a `vec3` that is not of length 1. It runs from the point to the `eye`, or straight against the look of an `orthographic` camera, whose rays run parallel, so equal things turn alike wherever they stand in the view.

A shadow map draws from the camera of the view it serves, so a surface that turns toward the camera, such as particles and impostors, casts the shadow of what the camera sees.

## The surface hook

The surface hook takes a `HaylenFragment`, which only reads, and fills a `HaylenSurface`. The tint of the instance multiplies the base color and the alpha after the hook.

| Field of `HaylenFragment` | Type | Meaning |
| --- | --- | --- |
| `world_position` | `vec3` | The point in the world in meters. |
| `face_normal` | `vec3` | The normal of the mesh, or of its face for a mesh without normals, turned toward the side the camera sees. |
| `world_tangent` | `vec4` | The tangent in the world with its sign. |
| `uv` | `vec2` | The first texture coordinates. |
| `uv1` | `vec2` | The second texture coordinates, as the vertex hook left them. |
| `color` | `vec4` | The color of the vertices in linear light. |
| `custom0`, `custom1` | `vec4` | The two values that the vertex hook wrote. |
| `barycentric` | `vec3` | The [barycentric coordinates](#edges-of-the-triangles) of the point in the variants of `barycentric`, and 1 in all three elsewhere. |
| `tint` | `vec4` | The tint of the instance in linear light. |
| `view_direction` | `vec3` | The direction from the point to the camera, which is one direction for every point of the view of an `orthographic` camera. |
| `ray_direction` | `vec3` | The direction in which the pass sees the point, from the camera of a view or from the light of a shadow map, along which a shape that a ray marches through lies. |
| `view_depth` | `float` | The distance of the point along the camera in meters. |
| `object_position` | `vec3` | The point in the space of the mesh, in the variants of `mask` and `extensions`. |
| `object_normal` | `vec3` | The normal of the front of the surface in the space of the mesh, not of unit length, in the variants of `extensions`. A draw without normals takes the normal of each face. |
| `normal_matrix` | `mat3` | The matrix that takes a normal of the space of the mesh into the world, up to its length, in the lit variants of `extensions`, and the identity elsewhere. |
| `instance_scale` | `float` | The mean scale of the axes of the instance, which the lengths of a material follow, in the lit variants of `extensions`, and `1` elsewhere. |
| `time` | `float` | The time of the world in seconds. |

| Field of `HaylenSurface` | Type | Starts at | Meaning |
| --- | --- | --- | --- |
| `position` | `vec3` | `world_position` | The point of the world that the pixel shows, which only a source that writes its depth moves, as [Shapes that a ray marches through](#shapes-that-a-ray-marches-through) describes. |
| `base_color` | `vec3` | white | The base color in linear light. |
| `alpha` | `float` | `1` | The alpha, which the alpha mode of the material reads. |
| `metallic` | `float` | `0` | The metallic share. |
| `roughness` | `float` | `0.5` | The roughness. |
| `normal` | `vec3` | `face_normal` | The normal in the world. |
| `occlusion` | `float` | `1` | The share of the light from every side that reaches the point. |
| `emission` | `vec3` | black | The light the point gives off in linear light. |
| `transmission`, `ior`, `thickness` | `float` | `0`, `1.5`, `0` | The light that passes through, as the options of a material describe it. Only the transmissive pass draws it, so the other passes light the surface as if its share were 0. |
| `refraction` | `int` | `kHaylenRefractionThin` | The volume that the light crosses, `kHaylenRefractionThin`, `kHaylenRefractionSphere` or `kHaylenRefractionPlanar`, as the `refraction` of a material describes it. A surface shader sets it itself, since the options of its material keep only the model, the alpha and the faces. |
| `attenuation_color`, `attenuation` | `vec3`, `float` | white, `0` | The color that light takes inside the volume, and 1 over the meters after which it takes it, 0 for light that keeps its color. |
| `additive` | `float` | `0` | The share of the light of a blended surface that adds to what lies behind it instead of covering it, as fire and sparks do. |
| `dispersion` | `float` | `0` | How far the transmitted light of a volume splits into its colors, as the `dispersion` of a material describes it. |
| `specular`, `specular_color` | `float`, `vec3` | `1`, white | The strength and the color of the reflection of a surface that is not metal. |
| `clearcoat`, `clearcoat_roughness`, `clearcoat_normal` | `float`, `float`, `vec3` | `0`, `0`, `face_normal` | The clear coat over the surface, its roughness and its normal in the world. |
| `sheen_color`, `sheen_roughness` | `vec3`, `float` | black, `0` | The sheen of cloth at grazing angles in linear light and its roughness. |
| `iridescence`, `iridescence_ior`, `iridescence_thickness` | `float` | `0`, `1.3`, `400` | The share of the thin film over the surface, its index of refraction and its thickness in nanometers. |
| `anisotropy`, `anisotropy_direction` | `float`, `vec3` | `0`, zero | How far the highlight stretches and the direction in the world that it stretches along. |
| `diffuse_transmission`, `diffuse_transmission_color` | `float`, `vec3` | `0`, white | The share of the diffuse light that passes through a thin surface from its back, such as a leaf, and the color it takes. |
| `transmission_scatter`, `transmission_scatter_color`, `transmission_scatter_anisotropy` | `float`, `vec3`, `float` | `0`, white, `0` | The share of the transmission that scatters into diffuse light, its color in linear light and where it goes, from -1 back toward the light to 1 through the surface. |
| `shading` | `int` | `kHaylenShadingStandard` | The shading model that the lights reflect with, `kHaylenShadingStandard`, `kHaylenShadingToon`, `kHaylenShadingHair` or `kHaylenShadingShadowOnly`, as [Shading models](#shading-models) describe. |
| `toon_bands`, `toon_softness` | `float` | `3`, `0.05` | The number of flat bands of light of a toon surface and the share of a band that the edge between two bands softens over. |
| `hair_shift` | `float` | `0.1` | How far the two highlights of hair move along the strand, toward the normal and away from it. |
| `retroreflection` | `float` | `0` | The share of the reflection of the base that goes back toward the light, from 0 to 1, as the `retroreflection` of a material describes it. |
| `subsurface`, `subsurface_color`, `subsurface_radius`, `subsurface_anisotropy` | `float`, `vec3`, `vec3`, `float` | `0`, white, `(0.01, 0.005, 0.0025)`, `0` | The share of the diffuse light that scatters under the surface, the color it takes times the base color, how far in meters each color wanders, and how the light that passes through turns, as the [layers of materials](materials.md#layers-of-materials) describe. The light behind the surface crosses its `thickness` at least. |
| `baked_light` | `vec4` | zero | The light from every side that a light map baked for the point in linear light, in the same units as the light of an ambient light, and in its alpha the share of the light of the ambient and hemisphere lights that it takes the place of, as the [light map of a material](materials.md#relief-details-and-baked-light) does. |
| `shadow_mask` | `vec4` | one | The share of its light that each of up to four [mixed lights](lightmaps.md#mixed-lights) keeps past its baked shadows, in the channel that the `shadowMask` of the light names. |
| `reflection` | `vec4` | zero | The light in linear light that the surface mirrors, and in its alpha the share of the sky, the reflection probes and the reflections of the screen that it takes the place of, such as what `haylen_scene_reflection` finds. The roughness and the Fresnel term weigh it as they weigh the sky. |

The fields from `specular` to `subsurface_anisotropy` are the [layers of a material](materials.md#layers-of-materials), which the lights reflect only in the variants of `extensions`, while `dispersion` splits the light of the transmissive pass. A surface hook sets the layers it draws, and the renderer picks a variant of `extensions` for every lit draw of a surface shader whose `@variants surface3d` lines take it, such as `@variants surface3d (lit) (extensions) [normal|normal tangent] [uv] [shadows] [occlusion] [logdepth]`, while the variants that the contract declares for a source without lines of its own leave the layers out, so its package stays small.

### Shading models

The field `shading` picks how the lights reflect from the surface, and only the variants of `extensions` read it, so a source that sets it declares those variants, while every other variant lights the surface with the standard model. The standard model is the metallic and roughness model of glTF with the layers above. A toon surface, `kHaylenShadingToon`, lights its base color in `toon_bands` flat bands from dark to the full light, whose edges soften over `toon_softness` of a band, and its highlight is one flat spot where the highlight of its roughness is brighter than half its peak, so a cartoon reads the same under every light. A hair surface, `kHaylenShadingHair`, treats `anisotropy_direction` as the direction of its strands and lights them with two highlights across them, a white one moved by `hair_shift` toward the normal and one in its base color moved the other way, over a diffuse light that wraps past the edge of the light, as hair and fur that light passes through do. A rectangle or disk light lights both from its center. A surface of `kHaylenShadingShadowOnly` shows its base color with an alpha that grows with the light that its shadows hold back, so a blended one darkens only what lies behind its shadows.

A toon surface takes its shades from the hook `vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness)`, which answers the shade for the cosine between the normal and a light, from 0 to 1. A source that defines `HAYLEN_TOON_RAMP` writes the hook itself, such as one that reads a ramp texture, and calls `haylen_toon_steps` with the same numbers for the plain bands. Without that define the hook answers those bands.

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.shading = kHaylenShadingToon;
    s.base_color = vec3(0.9, 0.4, 0.2);
    s.toon_bands = 4.0;
}
@end

@variants surface3d [normal] [uv] [logdepth] [worldeffects]
@variants surface3d (lit) (extensions) [normal] [uv] [shadows] [occlusion] [logdepth] [worldeffects]
@variants surface3d (gbuffer) [normal] [uv] [motion] [logdepth]
@variants surface3d (caster)
```

A view whose antialiasing [upscales](rendering.md#upscaling) shows more detail than its own pixels hold, so its textures need the mip level of the larger image. The function `haylen_texture_scale()` gives the share of the slopes of texture coordinates that finds that level, below 1 in such a view and 1 in every other, and the surfaces of the engine take it. A surface shader of an app takes it through `textureGrad`:

```glsl
vec4 color = textureGrad(sampler2D(paint_texture, paint_sampler), f.uv, dFdx(f.uv) * haylen_texture_scale(), dFdy(f.uv) * haylen_texture_scale());
```

The library `haylen/3d/sampling3d.glsl`, which the contract includes, gives surfaces two lookups that hide the tiles of a texture. Triplanar mapping, `haylen_triplanar` with `haylen_triplanar_blend` and `haylen_triplanar_normal`, takes a texture along the three axes of the world and blends the projections by the normal, so steep faces and caves show no stretched texels. An image on a wall stands with its top up, seen from outside and never mirrored, and on a floor its top points toward negative `z` and its right toward positive `x`, seen from above. The fields `x`, `y` and `z` of the lookup hold the places on the planes, and `haylen_triplanar_normal` takes the normals read there as a normal texture holds them. Stochastic tiling, `haylen_stochastic` with `haylen_stochastic_blend`, samples a texture at three shifted places of a grid of hexagons and blends them, so a texture repeated over a large surface shows no pattern. Each function gives the places to sample and the weights to blend, and the surface samples its own textures there, since the shader languages pass no texture to a function. Textures of several sizes share one grid: `haylen_stochastic_grid(point, start, cell, period)` finds the place of a point on a grid in meters, and `haylen_stochastic_at(grid, scale)` gives the lookup of a texture that repeats `scale` times in each meter, so every texture shifts over its whole tile. The function `haylen_coordinate_frame(f, normal, coordinates)` gives the frame in the world of any two coordinates that run over the surface, such as the coordinates of one plane of a triplanar lookup, so a normal texture read along them tilts the normal the right way, as `haylen_map_normal` does along the texture coordinates.

### Textures along the world in a surface shader

A large world moves its [origin](world-cells.md), and the positions that a surface shader reads then count from the new place. A pattern that reads `f.world_position` alone would jump. The function `haylen_world_start()` gives the place that the origin stands at now, in meters without its whole repeats of `kHaylenWorldRepeat`, 1000 meters. A texture along the world adds its share of a repeat, and stochastic tiling takes it as the start of its grid through `haylen_stochastic_from(uv, start, cell, period)`:

```glsl
vec2 uv = f.world_position.xz * repeats;
vec2 start = haylen_world_start().xz * repeats;

vec4 plain = texture(sampler2D(moss_texture, moss_sampler), uv + fract(start));

HaylenStochastic tile = haylen_stochastic_from(uv, start, 1.0, vec2(kHaylenWorldRepeat * repeats));
vec4 first = textureGrad(sampler2D(moss_texture, moss_sampler), tile.first, tile.slope_x, tile.slope_y);
```

The start stays apart from the coordinates of the point, so a surface far from the origin keeps the precision of its texture. The pattern stays in place while `repeats`, the repeats in each meter, has up to three decimals.

## Uniforms and textures of a material

The uniform blocks of a surface shader take the bindings 1, 6 and 7, and its textures with their samplers take the bindings 0 to 4, since the renderer keeps the others for the view, the draw, the lights, the shadows and the light of the screen. A uniform keeps zeros until the material sets it, and a texture that the material lacks, of any kind, reads as white.

The method `material:set(name, value)` takes a number for a `float` or `int`, a `Vec2` or `Vec3` for a `vec2` or `vec3`, a `Color` for a `vec3` or `vec4`, a `Mat4` for a `mat4`, a list of numbers for an array or any uniform at once, and a texture or `nil` for a texture. The method `material:get(name)` answers in the same forms, as the [reference](../lua-api/graphics3d.md#materialsetname-value) lists. A material keeps the bytes of its blocks between frames, so a frame that changes no value sends nothing.

### Parameters that materials share

Some numbers belong to the whole scene and not to one material: the wind that bends every plant, the points that push the grass away or the hour of the day. A collection of parameters keeps such numbers under one name, and every surface that names the collection reads it, so one call changes them all for the cost of writing one uniform block.

A uniform block whose name starts with `scene_` reads the collection of the rest of its name from the renderer, and a block whose name starts with `view_` reads it from the camera of the view. The uniforms of the block take the values of the collection by their names. The blocks keep the bindings 1, 6 and 7, so a shader mixes them with a block of the material.

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The wind of the whole scene.
layout(binding=1) uniform scene_wind {
    vec3 wind_push;
    float wind_time;
    vec3 wind_push_before;
    float wind_time_before;
};

void haylen_vertex(inout HaylenVertex v) {
    vec3 push = v.previous ? wind_push_before : wind_push;
    float time = v.previous ? wind_time_before : wind_time;
    v.world_position += push * sin(time + v.world_position.x) * v.uv.y;
}
@end

@block surface_fragment
// The point that the walls open around, for each camera.
layout(binding=7) uniform view_reveal {
    vec4 reveal_sphere;
};

float haylen_coverage(HaylenFragment f) {
    return smoothstep(0.8, 1.0, distance(f.world_position, reveal_sphere.xyz) / max(reveal_sphere.w, 0.001));
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(0.4, 0.5, 0.3);
}
@end

@variants surface3d [lit] (coverage) (normal) (uv) [shadows] [worldeffects]
@variants surface3d (gbuffer) (coverage) (normal) (uv) [motion]
@variants surface3d (caster) (coverage) (uv)
```

The function [`graphics3d.setParameters`](../lua-api/graphics3d.md#graphics3dsetparametersname-values) sets the parameters of the scene, and [`camera:updateParameters`](../lua-api/graphics3d.md#cameraupdateparametersname-values) those of a camera, so two views of one world open the walls around two players. A call keeps the uniforms that it leaves out.

A uniform of a `scene_` block whose name ends in `_before` holds what the frame before drew of the parameter without that ending. Haylen fills it by itself, however often the app sets the parameter in a frame, and the app never sets it. A surface that moves its vertices by a parameter reads it where `v.previous` is true, as `wind_push_before` above, so temporal antialiasing and motion blur know how far each point moved. In the first frame of a parameter, and in a frame in which the [origin of the world](physics.md#moving-the-origin) moved, both uniforms hold the value of now, so a parameter may hold a place of the world.

```lua
function MyScene:update(dt)
    self.time = self.time + dt
    graphics3d.setParameters('wind', {wind_push = m.vec3(0.3 + 0.2 * math.sin(self.time * 0.4), 0, 0), wind_time = self.time})

    local player = self.player.position
    self.camera:updateParameters('reveal', {reveal_sphere = {player.x, player.y + 1, player.z, 2}})
end
```

In C++, `Renderer3D::setParameters` sets those of the scene, and the field `parameters` of a `Camera3D` holds those of its views.

```cpp
#include <array>

#include "haylen/3d/graphics/Renderer3D.hpp"

void moveWind(haylen::graphics3d::Renderer3D& renderer, haylen::graphics3d::Camera3D& camera, float time, haylen::math::Vec3 player) {
    renderer.setParameters("wind", "wind_push", std::array{0.3F, 0.0F, 0.0F});
    renderer.setParameters("wind", "wind_time", std::array{time});
    camera.parameters.set("reveal", "reveal_sphere", std::array{player.x, player.y, player.z, 2.0F});
}
```

A block whose collection was never set reads zeros. A collection that is set holds every uniform of the blocks that read it, with as many numbers as each one takes, and a draw raises a sentence that names what is missing otherwise. A material does not set a uniform of a shared block. The shadow maps of the lights read the parameters of the camera of the view that draws them. [Raw shaders](raw-shaders.md) and [post materials](post-processing.md#post-materials) read the same collections, and plugins of any language set those of the scene through `haylen.graphics3d.Parameters3D` of the plugin contract.

### What the options of the material keep

The options of the material still decide how the surface draws: its model, lit or unlit, its alpha mode with its cutoff, its depth write, its faces, the overlay queue and a transmission above 0, which draws it in the transmissive pass, whose share the shader gives. The factors and textures of the standard surface stay unread.

## Variants

The contract declares the variants of a source that declares none of its own: unlit and lit surfaces with or without texture coordinates, vertex colors, a mask, normals and tangents, shadows with the soft filters of their lights and the light of the screen, transmission, the G-buffer with its motion, weighted transparency, the shadow maps with the moments of the variance filters and the transmittance of transparent surfaces, soft surfaces, the blended surfaces of views that clear only their depth, skinned and morphed meshes, the mask of [outlines](rendering.md#outlines) and every one of them again for the passes that draw both eyes of an XR session at once, but the shadow maps, whose casters of planar shadows they take without the moments and the transmittance. The renderer picks the variant of each draw by its mesh, its material and its view, so a source compiles everything it may need once, except the variants of the [features of 3D](rendering.md#features-of-3d) that the app leaves out, which the tooling never compiles.

A source that only draws some of them declares them with `@variants surface3d`, as the surfaces of the engine do, so its package stays small. The features of the contract are `gbuffer`, `caster`, `reveal`, `lit`, `extensions`, `normal`, `tangent`, `uv`, `color`, `mask`, `shadows`, `pcss`, `moments`, `depthmoments`, `transmittance`, `caustics`, `occlusion`, `transmission`, `additive`, `motion`, `logdepth`, `soft`, `skin`, `morph`, `preskinned`, `outline`, `stereo`, `fragdepth`, `coverage`, `lighting`, `shells`, `barycentric`, `worldeffects` and `lampshadows`, and each one defines its macro, such as `HAYLEN_UV`, which the hooks test to read what only some meshes have, besides `pcss`, `moments`, `worldeffects` and `lampshadows`, which are the [constants](../graphics/shaders.md#constants) `HAYLEN_PCSS`, `HAYLEN_MOMENTS`, `HAYLEN_WORLD_EFFECTS` and `HAYLEN_LAMP_SHADOWS` that code reads. The feature `worldeffects` holds the fog, the decals, the probes, the area lights and the cookies and profiles of lights, and a surface that one of them reaches [draws with it](rendering.md#two-programs-for-the-effects-of-the-world), so a source lists `[worldeffects]` in each line that draws color without `transmission` and `additive`, whose variants always hold them, and one that leaves it out draws in no view with fog and on no surface that such an effect reaches. The feature `lampshadows` reads the shadow maps of point and spot lights without those effects, for a view where such a light casts a shadow. The variants of `worldeffects` read them too, so a source whose lit lines take `[shadows]` and `[worldeffects]` draws those shadows as it is, and one that adds a line with `(shadows)` and `(lampshadows)` in place of `[worldeffects]` draws them faster. The variants of `transmission`, `transmittance` and `reveal` cut the alpha of a masked or hashed material without `mask`, so a source leaves `mask` out of their lines. A surface that a [clip plane](materials.md#cutting-surfaces-with-planes) crosses draws with `mask` whatever its alpha mode. The feature `stereo` draws the two eyes of an [XR session](../xr/rendering.md#drawing-a-session) in one pass of two views, where `ray_direction`, the lights, the light of the screen, the depth that a soft surface fades over and the light behind a transmissive surface follow the eye that draws each pixel, so a source that leaves it out of its `@variants surface3d` lines, or whose variants take `fragdepth`, draws each eye in a pass of its own. The function `haylen_draw_eye_index()` gives the eye that sees each pixel, 0 for the left and 1 for the right, the eye of its view in a pass of two views and the [`stereoEye`](cameras.md#panoramas-around-the-view) of the camera otherwise, so a shader that reads a stereo image picks the half of that eye. The features `pcss` and `moments` read the [soft shadow filters](lighting.md#shadow-filters) of the lights of a view, which a lit surface with `shadows` takes whenever one of those lights uses them, so a source that leaves them out of its `@variants surface3d` lines draws no lit surface in such a view. The feature `caster` draws the depth of a surface alone, which the shadow maps, the [depth that a render target keeps](rendering.md#views-into-render-targets) and the culling of copies on the GPU take. A surface whose shader leaves it out, such as a sky, leaves no depth in such a target and hides no copy, and its instances set `castsShadows` to `false`. The feature `depthmoments` with `caster` writes the moments of the depth that the variance filters read, so a source that leaves it out raises the sentence of a missing variant at its first shadow of a light with such a filter. The feature `transmittance` with `caster` writes what a blended or transmissive surface lets through into the [transmittance map](lighting.md#shadows-of-transparent-surfaces), so a source of such a surface that leaves it out of its `@variants surface3d` lines raises the sentence of a missing variant at its first shadow, unless its instances set `castsShadows` to `false`. The feature `caustics` with `caster` and `transmittance` brightens that light where a volume focuses it, for a material with [caustics](lighting.md#caustics), and the contract declares its variants with the normals and tangents of the mesh, which bend the light. A caster variant takes the normals and tangents of the mesh where the source declares them with `caster`, as the trail, whose strip turns along its tangents, does, and leaves them out otherwise. The features `skin` and `morph` bend and move the vertices of a [skinned or morphed mesh](meshes.md#skinned-and-morphed-meshes) before the vertex hook runs, in every pass, so a surface shader of an app draws such meshes in their pose without code of its own, and a source that leaves them out of its `@variants surface3d` lines draws no such mesh:

```glsl
// Water takes the normals of its grid, blends or transmits the light behind it, and draws in the revealage of weighted transparency, the G-buffer and the shadow maps.
@variants surface3d (lit) (normal) [shadows] [occlusion] [logdepth] [worldeffects]
@variants surface3d (lit) (normal) (shadows) (occlusion) (transmission) [logdepth]
@variants surface3d (reveal) (normal) [logdepth]
@variants surface3d (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (caster)
@variants surface3d (caster) (transmittance)
```

A blended surface in a view whose camera clears only its depth draws with the variant of `additive`, which also writes the light that the surface adds to what lies behind the view, as [views over 2D](rendering.md#views-and-2d-canvases) describe. It takes what the other variants of the view take but a mask, so a source that declares its own variants and draws blended surfaces in such views adds `(additive)` only to the lines of its blended surfaces, next to `transmission` where it transmits, such as `@variants surface3d (additive) (lit) (normal) [shadows] [occlusion] [logdepth]`. The feature `transparentViews` of `graphics3d.features` keeps these variants.

An instance with an outline draws its mask with the variant of `outline`, which takes what the G-buffer takes but the motion, so a source that declares its own variants and draws outlined instances declares it too, such as `@variants surface3d (outline) [normal] [uv] [mask] [logdepth]`.

A skinned or morphed caster of depth draws with the variant of `preskinned` in the place of `skin` and `morph` on a device that bends such instances for the shadow maps in a compute program, as [skinned and morphed instances](render-worlds.md#skinned-and-morphed-instances) describe, which reads the positions that the program bent and runs the vertex hook on them. A source that declares its own caster lines takes it next to the skin and the morph targets, such as `@variants surface3d (caster) [mask] [skin|morph|skin morph|preskinned]`, and a source whose variants leave it out bends its casters in every shadow map.

The build leaves out the variants of the features that [`graphics3d.features`](rendering.md#features-of-3d) of `haylen.json` does not list. The package of a source still tells the renderer when its code reads the vertex colors or the tangents of the mesh, because the shader compiler follows what each hook reads, with or without `@variants surface3d` lines in the source. When the list of the app leaves that attribute out and the mesh has it, the first draw fails with a sentence that names the shader and the feature to add, such as `vertexColors`. A mesh that lacks the attribute still draws, white where the hook reads a color.

A source with its own `@variants surface3d` lines may also read one of these attributes and list it in none of them. Its first draw of a mesh that has the attribute fails with `The shader "<name>" reads the vertex colors of its mesh, which none of its variants takes, so the surface would draw without them. Add "[color]" to its "@variants surface3d" lines.`, or with the same sentence about `tangents` and `[tangent]`. List the attribute in every line whose pass reads it: when only some of the lines take it, the other passes draw the mesh without it and no error appears.

A draw that needs a variant the package lacks raises `The shader "<name>" has no variant with the features <features>, which a draw of its material needs. Add them to its "@variants surface3d" lines, or leave those lines out to take the variants of "haylen/3d/surface3d.glsl".` at its first draw. A surface whose shader declares no variant of `caster` stops the first shadow map that it would cast into with the same sentence, which then also says `If the surface should cast no shadow, such as a sky, set "castsShadows" to "false" on its instance.`

The surfaces that the engine ships draw in fewer ways than a surface of an app can, and an app cannot change their variants. A draw that none of them serves fails with what its material, its mesh or its instance lacks, such as `The surface shader "fur" of the engine needs a material of the alpha mode "mask" or "hashed", which this draw does not have.`

## Shapes that a ray marches through

A surface shader can draw a shape that no mesh holds, such as a field of signed distances, a cloud of metaballs or a fractal, inside a simple mesh around it, such as a cube. Its hook marches from `world_position` along `ray_direction` until it reaches the shape, which the block `haylen_march3d` of the [library of signed distances](../graphics/shaders.md#the-shader-library) does for the field that the source defines as `haylen_distance`, sets `position` to the point it reached and its normal there, and discards the pixels whose ray misses the shape. A source that declares `fragdepth` in every one of its `@variants surface3d` lines writes the depth of that point in every pass, so the shape meets other surfaces where it really lies, and its lights and its shadows take that point too. In a shadow map, `ray_direction` runs along the rays of the light, so the shape casts its own shadow and not the shadow of the mesh around it.

```glsl
@include haylen/3d/surface3d.glsl
@include haylen/3d/distance3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
// The center of the rounded box in the world, its half size and the radius of its edges in meters.
layout(binding=6) uniform box_material {
    vec4 box_center;
    vec4 box_size;
};

@include_block haylen_distance3d

float haylen_distance(vec3 point) {
    return haylen_sdf_round_box(point - box_center.xyz, box_size.xyz, box_size.w);
}

@include_block haylen_march3d

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    HaylenMarch march = haylen_march(f.world_position, f.ray_direction, 10.0);
    if (!march.hit) {
        discard;
    }

    s.position = march.point;
    s.normal = haylen_distance_normal(march.point, 1e-3);
}
@end

@variants surface3d [normal] [worldeffects] (fragdepth)
@variants surface3d (lit) [normal] [shadows] [occlusion] [worldeffects] (fragdepth)
@variants surface3d (gbuffer) [normal] [motion] (fragdepth)
@variants surface3d (caster) [normal] (fragdepth)
```

A surface that writes its depth turns off the early depth test of the GPU for its pixels, so its mesh should stay close around the shape. The renderer gives it the depth of the pass, its distance along the camera and the eye of the pass through the draw, and a source that leaves `fragdepth` out keeps the depth of its mesh. The motion of the G-buffer takes the shape as fixed to its mesh, so a shape that moves with its mesh or that a camera moves past keeps its image sharp under temporal antialiasing.

## Shells

A source draws the surface of its mesh several times in one draw, each copy a little farther out, when it declares the feature `shells` in its `@variants surface3d` lines. The option `shells` of the material counts the copies, from 1 to 64, and the vertex hook reads the place of each one in `v.shell`, 0 on the skin and 1 on the outermost, and moves it out as far as it wants. The surface hook then cuts each shell by its alpha, so the slices read as a volume, such as fur, moss, a carpet or a thick layer of dust. The renderer draws every shell of every instance of a mesh in one draw, in the views and in the shadow maps, and asks for the feature in every draw of the source, as it does for `fragdepth`.

```glsl
// Snow that lies 5 centimeters thick, melts toward its edge and thins out upward.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    v.world_position += normalize(v.world_normal) * (0.05 * v.shell);
    v.custom0 = vec4(v.shell);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float left = 1.0 - length(f.uv * 2.0 - 1.0);
    s.alpha = step(f.custom0.x, left);
    s.base_color = vec3(0.9, 0.95, 1.0);
}
@end

@variants surface3d (shells) (lit) (normal) (uv) (mask) [shadows] [occlusion] [worldeffects]
@variants surface3d (shells) (gbuffer) (normal) (uv) (mask) [motion]
@variants surface3d (shells) (caster) (normal) (uv) (mask)
```

```lua
local snow = graphics3d.newMaterial({shader = assets.shader('shaders/snow.shader'), alphaMode = 'mask', shells = 12})
```

Every shell draws the triangles of the mesh again, so the cost grows with the shells and with the pixels they cover. Fewer shells do for a mesh that is small on the screen. A material of a shader without the feature takes 1 shell alone. The mesh reaches past its bounds by the distance that the hook moves its shells, so an app grows the bounds with [`mesh:setBounds`](../lua-api/graphics3d.md#meshsetboundsbox), or the renderer leaves the mesh out while its shells still show at the edge of a view.

## Edges of the triangles

A source that declares the feature `barycentric` in each of its `@variants surface3d` lines reads in `f.barycentric` where a point lies in its triangle. Each of the three coordinates is 1 at one corner and falls to 0 on the side across from it, so the smallest one tells how near the closest edge is. The mesh takes the coordinates from [`meshTools.addBarycentrics`](../lua-api/graphics3d.md#mesh-tools) or from the option `barycentrics` of its model. This surface glows along the edges:

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 near = f.barycentric / max(fwidth(f.barycentric), vec3(1e-6));
    float edge = 1.0 - clamp(min(min(near.x, near.y), near.z) - 1.0, 0.0, 1.0);
    s.base_color = vec3(0.02);
    s.emission = vec3(0.1, 0.8, 1.0) * edge;
}
@end

@variants surface3d (barycentric) (lit) [normal] [shadows] [occlusion] [worldeffects]
@variants surface3d (barycentric) (gbuffer) [normal] [motion]
@variants surface3d (barycentric) (caster)
```

A mesh without the coordinates raises `The shader "<name>" reads the barycentric coordinates of its mesh, which the mesh lacks. Give them to the data of the mesh with "meshTools.addBarycentrics", or load its model with the option "barycentrics".` at its first draw.

## Coverage and light hooks

Two more hooks let a source cut its shape and light it its own way. A source turns each one on by declaring its feature in its `@variants surface3d` lines, and the renderer then asks for that feature in every draw of the source, as it does for `fragdepth`.

| Hook | Feature | What it does |
| --- | --- | --- |
| `float haylen_coverage(HaylenFragment f)` | `coverage` | Gives how much of each point the surface covers. A point under one half draws in no pass, so the cut holds in the shadows, the depth prepass, the G-buffer and the light of every material, opaque ones too. The cut comes after the surface hook, so the points at its edge keep the mip levels of their textures, which a `discard` in the surface hook would break. |
| `vec3 haylen_light(HaylenFragment f, HaylenSurface s, HaylenLight light)` | `lighting` | Gives the light that the surface reflects toward the eye from one direct light, in place of the standard model. It runs for every sun, point, spot, rectangle and disk light that reaches the point, and only in the lit variants, so its feature goes next to `lit`. |

The struct `HaylenLight` holds the `direction` from the point toward the light, the `color` of the light times its intensity in linear light, the `attenuation`, the share of the light that its distance, its cone and its shadows leave, tinted by the surfaces that let light through, and `specular`, the factor that the light asks its highlights to take. A rectangle or disk light reaches the hook from its middle, with the light that its whole area gives the point. The light of the sky, of the environment, of baked light and of the screen keeps the standard model, so a cartoon surface still sits in the light of its scene:

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=6) uniform toon_material {
    vec4 toon_color;
};

// Cuts a round hole in the middle of the texture coordinates.
float haylen_coverage(HaylenFragment f) {
    return length(f.uv - 0.5) > 0.2 ? 1.0 : 0.0;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = toon_color.rgb;
}

// Lights the surface in two bands, lit and shaded.
vec3 haylen_light(HaylenFragment f, HaylenSurface s, HaylenLight light) {
    float band = dot(s.normal, light.direction) > 0.3 ? 1.0 : 0.25;
    return s.base_color * light.color * light.attenuation * band;
}
@end

@variants surface3d (coverage) [normal] [uv] [worldeffects]
@variants surface3d (lit) (lighting) (coverage) [normal] [uv] [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (coverage) [normal] [uv] [motion]
@variants surface3d (caster) (coverage) [uv]
```

The library `haylen/3d/brdf3d.glsl` gives a light hook the terms of the standard model, such as the distribution of GGX and the Fresnel term of Schlick, as [shaders](../graphics/shaders.md) describe, so a hook can change one term and keep the others.

## Reading the scene

A hook can read what the opaque surfaces of its view drew behind each pixel, which the G-buffer of the view keeps:

| Function | Variants | What it gives |
| --- | --- | --- |
| `float haylen_scene_distance()` | `soft`, `transmission` | The distance in meters along the camera of the opaque surface behind the pixel, or -1 where only the sky lies behind it. |
| `vec3 haylen_scene_normal()` | `soft` | The normal in the world of the opaque surface behind the pixel. |
| `vec2 haylen_scene_place()` | `transmission` | The place of the pixel on the view, from 0 at the top-left corner to 1 at the bottom-right one. |
| `vec3 haylen_scene_color(vec2 place)` | `transmission` | The light of the view behind the surface at a place, in linear light. |
| `vec4 haylen_scene_reflection(vec3 point, vec3 direction, float reach, float roughness)` | `transmission` | The light of the opaque scene that a ray from a point of the world meets within a reach in meters, blurred by the roughness, for the field `reflection`. Its alpha is 0 where the ray leaves the view or meets nothing that the view shows. |

A blended surface with `softDistance` reads the distance and the normal, as a decal that follows the ground behind it does, and a transmissive surface reads the distance and the light behind it, as a heat haze that shifts the scene does.

## Soft and additive surfaces

A blended surface with a surface shader fades where it meets the opaque surfaces behind it when its material sets `softDistance`, the meters over which it fades, so its edge never cuts through the ground, as soft particles, smoke and fog do. A soft surface makes its view draw a G-buffer, whose depth it reads, and its hook reads that depth too with `haylen_scene_distance()`, the distance in meters along the camera of the opaque surface behind the pixel, or -1 where only the sky lies behind it, with the other reads of [the scene](#reading-the-scene). Only a material with a surface shader and without transmission fades softly, and any other raises `Only a material with a surface shader and without transmission fades softly, so give it a shader, such as the particles of "graphics3d.surfaceShader", or set its soft distance to 0.`

A surface that sets `additive` in its hook adds that share of its light to what lies behind it instead of covering it, so fire, sparks and magic glow without a second material.

## Particles, skies and fog

Three libraries of the shader library build contracts of their own on the surface contract, each with its vertex code and its variants, so a surface shader of an app or a plugin that includes one draws that kind of surface with the code of its own hooks. Each includes `haylen/3d/surface3d.glsl` and declares the variants that its kind of surface draws with, so a source that includes it declares no `@variants surface3d` lines of its own.

| Library | What it draws | What a source does | What its material needs |
| --- | --- | --- | --- |
| `haylen/3d/particles3d.glsl` | Particles, each copy of a batch of a quad from -0.5 to 0.5 along `x` and `y`, placed and sized by its matrix, turned by the facing in its custom data and cut from the texture by the frame after it, as the emitters of `haylen.particles3d` write them and as the `'particle'` surface of the engine draws them. | Pastes `haylen_particle3d_vertex` into its `surface_vertex` block, calls `haylen_particle_billboard(v)` from its vertex hook and gives each point its color, its alpha and its `additive` share. | The settings of particles, as the [particles guide](particles.md) explains. |
| `haylen/3d/skydome3d.glsl` | A sky on a closed mesh around the camera, such as a sphere larger than the world and inside the far end of the view, which stays centered on the eye, so it never comes closer as the camera moves. | Pastes `haylen_skydome3d_vertex` into its `surface_vertex` block and calls `haylen_skydome(v)` from its vertex hook, and pastes `haylen_skydome3d_fragment` into its `surface_fragment` block and reads the direction of each point of the sky with `haylen_sky_direction(f)`. | The `unlit` model, faces that the camera sees from inside, such as `doubleSided`, and `castsShadows` set to `false` on its instance, as the example below does, since a sky has no variants for the shadow maps. |
| `haylen/3d/fog3d.glsl` | A volume of fog inside a box mesh from -0.5 to 0.5 along each axis, such as the box of `graphics3d.primitives.box()`, which the matrix of its instance places, scales and turns, seen from outside or from within. | Pastes `haylen_fog3d_vertex` into its `surface_vertex` block and calls `haylen_fog_volume(v)` from its vertex hook, and pastes `haylen_fog3d_fragment` into its `surface_fragment` block, finds the part of the ray of the pixel inside the box and in front of the opaque surfaces with `haylen_fog_segment(f)`, marches its density along it, sets `position` to the start of the segment and its alpha to the share of the light that the fog hides. | The `blend` alpha mode, the `unlit` model, `doubleSided`, a `softDistance` above 0, which gives the fog the depth of the surfaces behind it, and `castsShadows` set to `false` on its instance. |

A sky gives each direction its color, and its instance casts no shadow.

```glsl
@include haylen/3d/skydome3d.glsl

@block surface_vertex
@include_block haylen_skydome3d_vertex

void haylen_vertex(inout HaylenVertex v) {
    haylen_skydome(v);
}
@end

@block surface_fragment
@include_block haylen_skydome3d_fragment

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float height = max(haylen_sky_direction(f).y, 0.0);
    s.base_color = mix(vec3(0.6, 0.8, 1.0), vec3(0.1, 0.3, 0.8), height);
}
@end
```

```lua
local sky = graphics3d.newMaterial({shader = assets.shader('shaders/sky.shader'), model = 'unlit', doubleSided = true})
local dome = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 450}))
world:add({mesh = dome, materials = {sky}, castsShadows = false})
```

A fog marches the ray of each pixel through its box.

```glsl
@include haylen/3d/fog3d.glsl

@block surface_vertex
@include_block haylen_fog3d_vertex

void haylen_vertex(inout HaylenVertex v) {
    haylen_fog_volume(v);
}
@end

@block surface_fragment
@include_block haylen_fog3d_fragment

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    HaylenFogSegment segment = haylen_fog_segment(f);
    float optical = 0.0;
    for (int index = 0; index < 16; ++index) {
        vec3 point = mix(segment.start, segment.end, (float(index) + 0.5) / 16.0);
        optical += clamp(0.5 - point.y, 0.0, 1.0);
    }

    s.base_color = vec3(0.75, 0.8, 0.85);
    s.position = segment.start;
    s.alpha = 1.0 - exp(-optical * segment.meters / 16.0);
}
@end
```

A fog draws each pixel once, through the faces that face the camera from outside the box and through the faces behind the camera from within it, and moves the depth of the pixel to the start of its segment, so it covers what lies inside the fog and nothing in front of it. The material graphs of [the shader compiler](../tools/build.md#the-shader-compiler) write these contracts from nodes, with the outputs `particle`, `sky` and `fog`, and the shading models with the outputs `toon` and `hair`.

## The light inside a medium

A medium, such as fog, smoke, a cloud or water, does two things to the light along a ray: it hides a share of what lies behind it, and it scatters light of its own toward the eye. The library `haylen/3d/media3d.glsl` gives a shader the math of both in its block `haylen_media3d`, which binds nothing. A surface shader and a raw shader already hold it in their fragment stage, where they take the [fog of the view](fog.md) through it, and any other stage of any program pastes it. Lengths are in meters, densities are the share of the light lost in a meter, and a part of a ray is a `vec4` that holds the light it scatters toward the eye and, in its alpha, the share of the light behind it that comes through.

| Function | What it gives |
| --- | --- |
| `vec4 haylen_media_step(vec4 gathered, vec3 light, float scattering, float extinction, float meters)` | The next step of a march from the eye, which starts at `vec4(0.0, 0.0, 0.0, 1.0)`. An even medium gives the same result for any count of steps. |
| `void haylen_media_step(inout vec3 gathered, inout vec3 through, vec3 source, vec3 extinction, float meters)` | The same step for a medium that takes away a share of its own of each color, whose `source` is already times what it scatters. |
| `float haylen_media_phase(float cosine, float anisotropy)` | The share of the light scattered toward the eye, by the cosine between the ray and the direction to the light. An anisotropy above 0 glows around the light. |
| `float haylen_media_phases(float cosine, vec3 lobes)` | The same with two lobes, the anisotropy of each and the share of the second. |
| `vec4 haylen_media_join(vec4 front, vec4 behind)` | Two parts of one ray as one. |
| `vec3 haylen_media_cover(vec3 light, vec4 medium)` | The light of an opaque surface seen through a medium. |
| `vec4 haylen_media_blend(vec4 color, vec4 medium, float covers, bool multiplies)` | The color of a blended surface seen through a medium, over an image whose surfaces already have it. The number `covers` is 1 for a surface that covers what lies behind it and 0 for one that adds its light. |
| `float haylen_media_density(float height, vec2 fall)` | How dense a medium that thins out with the height is, as a share of its density at the height `fall.x`, where `fall.y` is how fast it thins out in a meter. |
| `float haylen_media_height(float height, float climb, float meters, vec2 fall)` | The meters of that medium that a ray crosses, as dense as at the height `fall.x`, from a height over a length, where `climb` is how far each meter of the ray rises. |
| `float haylen_media_endless(float height, float climb, vec2 fall)` | The same for a ray that never ends, such as one to the sky. |
| `float haylen_media_slice(float depth, vec2 slices)` | The slice of a grid along the depth of a view that holds a depth, whose slices grow with the distance. |
| `float haylen_media_depth(float slice, vec2 slices)` | The depth where a slice of that grid starts. |

A bank of smoke that glows on the side of the sun marches with them. Its light already carries its alpha, so its material takes the `'premultiplied'` blend.

```glsl
@include haylen/3d/fog3d.glsl

@block surface_vertex
@include_block haylen_fog3d_vertex

void haylen_vertex(inout HaylenVertex v) {
    haylen_fog_volume(v);
}
@end

@block surface_fragment
@include_block haylen_fog3d_fragment

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    HaylenFogSegment segment = haylen_fog_segment(f);
    vec3 to_sun = normalize(vec3(0.4, 0.5, -0.7));
    vec3 light = vec3(9.0, 8.0, 6.5) * haylen_media_phase(dot(-f.view_direction, to_sun), 0.6);

    vec4 smoke = vec4(0.0, 0.0, 0.0, 1.0);
    for (int index = 0; index < 16; ++index) {
        vec3 point = mix(segment.start, segment.end, (float(index) + 0.5) / 16.0);
        float density = clamp(1.5 - point.y, 0.0, 1.0);
        smoke = haylen_media_step(smoke, light, density * 0.9, density, segment.meters / 16.0);
    }

    s.base_color = smoke.rgb;
    s.position = segment.start;
    s.alpha = 1.0 - smoke.a;
}
@end
```

## Custom data of instances

Each mesh instance holds four numbers of the app, its `customData`, which its vertex hook reads as `custom_data` and a raw shader as `haylen_raw_custom_data()`, so one material shows each instance its own way without a material for each, such as the damage of a car, the health of a unit or a random seed that varies the color of each rock. The numbers travel in the record of the instance with its matrix and its tint, so a change sends only that record, and the copies of a batch share the numbers of their instance unless the [batch](#batches) gives each copy its own. The fragment stage reads them through `custom0` or `custom1`, which the vertex hook fills, since every number that reaches the fragment stage takes a slot between the stages, and an app passes only the ones it needs.

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    v.custom0 = v.custom_data;
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float damage = f.custom0.x;
    s.base_color = mix(s.base_color, vec3(0.1), damage);
    s.roughness = mix(s.roughness, 1.0, damage);
}
@end
```

```lua
local car = world:add({mesh = body, materials = {paint}, customData = m.vec4(0, 0, 0, 0)})
car.customData = m.vec4(0.6, 0, 0, 0)
```

The `mesh3d` component of a node takes the same `customData`, which tweens animate.

## Attributes of instances

A shader that needs more than those four numbers reads the attributes of the instance, up to 8 vectors of four numbers that the app gives each instance or each copy of a batch, such as two colors, a place in an atlas and a bend. The surface shader includes `haylen/3d/attributes3d.glsl` after the surface contract and pastes its block `haylen_attributes3d` into `surface_vertex`, and the function `haylen_instance_attribute(place)` returns an attribute by its place from 0 on, or zeros past the last one of the instance. The vertex hook passes what the fragments need through `custom0` and `custom1`, as it passes the custom data. A raw shader pastes the block after `haylen_raw3d_vertex` and calls `haylen_raw_model()` before it reads an attribute.

```glsl
@include haylen/3d/surface3d.glsl
@include haylen/3d/attributes3d.glsl

@block surface_vertex
@include_block haylen_attributes3d

void haylen_vertex(inout HaylenVertex v) {
    v.world_position += haylen_instance_attribute(1).xyz * v.uv.y;
    v.custom0 = haylen_instance_attribute(0);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.custom0.rgb;
    s.roughness = f.custom0.a;
}
@end
```

```lua
-- The first attribute is a color with a roughness, and the second leans the top of the banner by meters.
local banner = world:add({mesh = cloth, materials = {paint}, attributes = {m.vec4(0.8, 0.1, 0.1, 0.6), m.vec4(0.2, 0, 0, 0)}})
banner.attributes = {m.vec4(0.1, 0.4, 0.8, 0.6), m.vec4(-0.2, 0, 0, 0)}
```

The attributes of a world travel in one image of floats that the vertex stage reads on every graphics API, so they take no vertex attribute of the mesh, a frame sends only the rows of the image that changed, and a shader that reads none pays nothing for them. The renderer culls an instance by the bounds of its mesh, so a shader that moves vertices far keeps `culled` off, as with every vertex hook.

## The time of a world

Every render world keeps its own time in seconds, which the hooks read as `time`. The renderer moves it once for each frame that draws the world, by the time of the frame times the `timeScale` of the world, so a scale of 0 holds grass and waves still, as a paused game or a capture of many frames needs, and 1 follows the real time. A shader that reads the time keeps its view moving: the view draws again in every frame while the time goes on, also in an app whose [`redraw`](../reference/haylen-json.md) is `onChange`, so its ambient occlusion, its other effects that gather the noise of many frames and its temporal antialiasing never settle on one image. A shader that never reads the time, which the compiler tells by the code that reaches the output of each program, lets its view hold still once nothing else moves, and the effects of a still view keep the image they gathered, so a still view shows a still image. An app sets `world.time` to start it anywhere, and a time or a scale that is not finite, or a scale below 0, raises `The time of a render world must be a finite number of seconds.` or `The time scale of a render world must be a finite number of 0 or more.`

## Batches

A batch draws the mesh of one instance many times in one draw call, as grass, rocks, trees, crowds and particles do. The method `world:setBatch(instance, copies, lists)` takes the matrices of the copies, 16 floats each by columns in a float buffer, in the space of the instance, so moving the instance moves the whole batch. The renderer keeps the matrix, the tint and the custom data of each copy joined with those of the instance, so a change of one of them on the instance sends every copy to the GPU again, while `setBatch` sends the copies that changed alone. The optional table `lists` gives each copy a tint, custom data, attributes and whether it shows, each in a float buffer of its own that a script fills in one pass and hands over without a call for each copy, and a hidden copy leaves the draws, the shadows and the bounds of the batch without moving the others. The renderer culls a batch as one sphere around every copy, and [on the GPU](performance.md#culling-on-the-gpu) each copy of a large batch by the sphere of the mesh around it, draws the batch once in every pass, or a few times for each [level of detail](performance.md#levels-of-a-batch) that its copies show, and hands each copy to the hooks as `model` and `tint`. The copies of a skinned or morphed mesh take the palette and the morph weights of their instance, so they move in step as a crowd that dances together, and the sphere of the batch grows with the pose. A copy whose scale is negative on one axis, or on three, is a mirror image of the mesh and shows its outside like the others, and a batch that mixes both draws in two draw calls, one for each side. A batch holds at most 65536 copies, and an empty batch draws nothing. The method `world:clearBatch(instance)` draws the instance once again at its own transform.

```lua
local collections = require('haylen.collections')

-- A grid of 1000 tufts half a meter apart, each matrix the identity moved to its place.
local copies = collections.newFloatBuffer(16 * 1000)
for copy = 0, 999 do
    local first = copy * 16
    for axis = 0, 3 do
        copies[first + axis * 5 + 1] = 1
    end
    copies[first + 13] = (copy % 40) * 0.5
    copies[first + 15] = (copy // 40) * 0.5
end
world:setBatch(grass, copies)

-- Every tuft in its own green with a random phase for the wind, and those of the first row cut away.
local tints = collections.newFloatBuffer(4 * 1000, 1)
local customData = collections.newFloatBuffer(4 * 1000)
local visible = collections.newFloatBuffer(1000, 1)
for copy = 0, 999 do
    tints[copy * 4 + 1] = 0.6 + math.random() * 0.4
    customData[copy * 4 + 1] = math.random() * 6.28
    visible[copy + 1] = copy < 40 and 0 or 1
end
world:setBatch(grass, copies, {tints = tints, customData = customData, visible = visible})
```

The list `lightMapPlaces` gives each copy its part of a lightmap, as the [lightmaps guide](lightmaps.md#one-material-for-many-copies) explains, and takes none of the attributes of the copy.

In C++ the same lists come in a `Copies3D`, which holds the matrices with them:

```cpp
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

void placeLamps(haylen::graphics3d::RenderWorld3D& world, haylen::graphics3d::MeshInstance3D lamps, std::vector<haylen::math::Mat4> places, std::size_t broken) {
    haylen::graphics3d::Copies3D copies{.transforms = std::move(places)};
    copies.visible.assign(copies.transforms.size(), 1);
    copies.visible.at(broken) = 0;
    world.setBatch(lamps, copies);
}
```

### Batches written by compute programs

A batch that moves on the GPU takes its copies from a buffer that a [compute program](../graphics/shaders.md#compute-programs) writes, so no number of them ever passes through the CPU. The library `haylen/3d/copies3d.glsl` holds the block `haylen_copies3d`, which writes the records: `haylen_write_copy(number, model, previous, tint, custom_data, identity)` writes one copy with its matrix in the world, its matrix in the frame before, which the motion vectors of the view read, its tint in linear light, its custom data and a number above 0 and at most 1 that tells it from the copies around it, and `haylen_clear_copy(number)` writes a record that draws nothing. The program names the binding of the buffer in `HAYLEN_COPIES_BINDING`.

```glsl
@include haylen/3d/copies3d.glsl

@cs ring_cs
#define HAYLEN_COPIES_BINDING 0
@include_block haylen_copies3d
layout(local_size_x=64) in;

layout(binding=0) uniform ring_params {
    vec4 ring_time;
};

mat4 place(float number, float time) {
    float angle = number * 0.0063 + time;
    mat4 model = mat4(0.05);
    model[3] = vec4(cos(angle) * 5.0, sin(angle * 9.0), sin(angle) * 5.0, 1.0);
    return model;
}

void main() {
    uint copy = gl_GlobalInvocationID.x;
    haylen_write_copy(copy, place(float(copy), ring_time.x), place(float(copy), ring_time.y), vec4(1.0), vec4(0.0), 0.5);
}
@end

@program ring ring_cs
```

The app dispatches the program in each frame and hands the buffer to the batch, with the count of its records and a box in the world that holds every copy. A record holds a place in the world, so the transform of the instance moves nothing. The copies take the materials, the shadows and the culling of any batch, while rays, picks and frustum queries pass through them. A batch of records draws up to 16777216 copies.

```lua
local graphics = require('haylen.graphics')
local m = require('haylen.math')

local kCopies = 64 * 1024
self.program = graphics.newComputeProgram(assets.shader('shaders/ring.shader'), 'ring')
self.params = graphics.newBuffer(16, {usage = {'uniform'}, update = 'dynamic'})
self.records = graphics.newBuffer(144 * kCopies, {usage = {'storage', 'vertex'}, update = 'dynamic'})
self.time = 0

function Ring.update(self, dt)
    local before = self.time
    self.time = before + dt
    self.params:write(0, string.pack('<ffff', self.time, before, 0, 0))
    graphics.dispatch(self.program, {groups = {kCopies // 64}, bindings = {ring_params = self.params, haylen_copies = self.records}})
    self.world:setBatch(self.beads, self.records, {count = kCopies, bounds = m.box3d(m.vec3(-6, -2, -6), m.vec3(6, 2, 6))})
end
```

A world of many kilometers moves its [origin](world-cells.md#worlds-of-many-kilometers), and the box of the batch moves with it. The records lie on the GPU, where only the program changes them. In the frame in which the origin moves, the program writes every record again with both `model` and `previous` around the new origin, so the motion vectors hold no jump. The listener of `originShifted` keeps the `offset` of the move, and the program takes it away from the places that it keeps itself, those of the frame before included:

```lua
events.on('originShifted', function(event)
    self.center = event.offset:rebase(self.center)
    self.centerBefore = event.offset:rebase(self.centerBefore)
end, {owner = self})
```

A device without compute programs, such as WebGL2 and OpenGL ES 3.0, writes no records. The app asks `graphics.capabilities().compute` before it makes the program and the buffer, and elsewhere draws a batch of float copies, whose matrices it writes on the CPU, so it takes fewer of them. The ring of the example above picks between the two as it starts:

```lua
local collections = require('haylen.collections')

if graphics.capabilities().compute then
    self.records = graphics.newBuffer(144 * kCopies, {usage = {'storage', 'vertex'}, update = 'dynamic'})
else
    self.copies = collections.newFloatBuffer(16 * 2048)
    Ring.writeCopies(self.copies, self.time)
    self.world:setBatch(self.beads, self.copies)
end
```

Where the graphics API has no storage buffers, `graphics.newBuffer` raises `The graphics API "<api>" has no storage buffers.` for the buffer of the records, and `graphics.newComputeProgram` raises an error that names `compute`.

## Surfaces of the engine

The function `graphics3d.surfaceShader(name)` returns a surface shader of the engine, which a material takes like any other. Each one comes with its helpers, which write its uniforms from the types of the engine.

| Name | What it draws | Helpers |
| --- | --- | --- |
| `'bend'` | A mesh that lies along a curve, such as a pipe, a rope, a road or the wagons of a train, and that moves along it without a new mesh. Its color is `bend_color` in linear light times the texture `bend_texture` and the colors of the vertices, and `bend_settings` holds its roughness, its metallic share and 1 when the texture holds sRGB values. | [`graphics3d.setBend`](../lua-api/graphics3d.md#graphics3dsetbendmaterial-box-curve-options) |
| `'effects'` | The patterns and effects of the [ready materials](materials.md#ready-materials): checker, wood, marble, brick, lava, color maps, dissolve, cut, an opening around what the camera follows and wet surfaces. A mask or a hash cuts it. | The option `preset` of [`graphics3d.newMaterial`](../lua-api/graphics3d.md#graphics3dnewmaterialoptions) |
| `'energy'` | The [holograms and shields](materials.md#holograms-and-shields) of the ready materials, which take no light, so their material has the model `'unlit'`. | [`graphics3d.addShieldHit`](../lua-api/graphics3d.md#graphics3daddshieldhitmaterial-point-time) |
| `'foliage'` | Grass, bushes and trees that bend in the wind, with gusts that roll across the world, a flutter of the leaves and benders that push the plants away, such as characters that walk through the grass. Its color is `foliage_color` in linear light times the texture `foliage_texture` and the colors of the vertices, and a mask cuts its leaves. | [`graphics3d.setSceneWind`](../lua-api/graphics3d.md#graphics3dsetscenewindwind) |
| `'fur'` | The fur of an animal, a carpet, plush or moss, in the [shells](#shells) of its material, with strands that hang, lean in the wind of the scene and reflect the light as hair does. | [`graphics3d.setFur`](../lua-api/graphics3d.md#graphics3dsetfurmaterial-fur), [`graphics3d.setSceneWind`](../lua-api/graphics3d.md#graphics3dsetscenewindwind) |
| `'impostor'` | A far model as a quad that stands upright and turns around its vertical axis toward the camera, showing the frame of the atlas `impostor_atlas` that faces the camera most, so a far tree costs two triangles. The first number of the uniform `impostor_frames` holds the count of the frames, which lie in one row, the first seen from the positive `z` axis of the model and the next ones turning counter-clockwise seen from above. | [`graphics3d.newImpostorMesh`](../lua-api/graphics3d.md#graphics3dnewimpostormesh) |
| `'particle'` | Particles, each copy of a batch a quad that turns by its facing, as the [particles guide](particles.md#look) explains. | [`haylen.particles3d`](../lua-api/particles3d.md) |
| `'retro'` | A mesh as an old console drew it: its vertices land on a coarse grid of the view, so its edges tremble as the camera moves, and its texture stretches without perspective, so it swims. The uniform `retro_grid` holds the cells of the grid across and down the view, 0 for vertices that stay where they are, and how far the texture leaves its perspective, from 0 to 1. Its color is `retro_color` in linear light times the texture `retro_texture` and the colors of the vertices, and `retro_settings` holds its roughness, its metallic share and 1 when the texture holds sRGB values. | |
| `'terrain'` | A terrain with up to 16 paint layers that blend by their heights, take their textures along the axes of the world on steep slopes, grow their tiles with the distance and hide their repeats with stochastic tiling, as the [terrain guide](terrain.md#surfaces) explains. | [`terrain3d.newSurface`](../lua-api/terrain3d.md#terrain3dnewsurfaceoptions) |
| `'trail'` | Trails and ribbons, a strip that turns toward the camera or lies across its alignment, as the [particles guide](particles.md#trails) explains. | [`haylen.particles3d`](../lua-api/particles3d.md) |
| `'vertexAnimation'` | A [crowd](#crowds), instances of one mesh that each play a clip at their own time from frames in a texture, such as the people of a stadium, birds or fish. Its color is `crowd_color` in linear light times the texture `crowd_texture`, the colors of the vertices and the tint of the instance, and a mask cuts it. | [`animation:newMaterials`](../lua-api/graphics3d.md#animationnewmaterialsmaterials) |
| `'water'` | [Water](#water), a flat grid that waves move, with ripples, foam on the sharp crests and the light that passes through it. | [`world:addWater`](../lua-api/graphics3d.md#worldaddwateroptions) |

An unknown name raises an error that lists the names of these surfaces.

### Water

The water of a render world moves a flat grid of the app, such as a plane of many cells or the mesh of a pool. The app gives the grid a material with the water surface and hands that material to `world:addWater`, which returns a [`Water3D`](../lua-api/graphics3d.md#water3d). The water then writes its waves, what pushes it and the boxes that keep it out into the material by itself in every frame. A material belongs to one water, and several meshes may share it, such as the two halves of a lake.

The waves are the same Gerstner waves that the water of [3D physics](physics.md) floats bodies on, up to 16 of them, so what floats rides the waves that show. Everything that moves in the water, its waves, ripples, foam, current, wake and caustics, follows the time of its world, or the `time` that the app gives it, such as the time of the water of the physics. So the water stands still as a whole while that time does, as in a paused game. An app whose [`redraw`](../reference/haylen-json.md) is `onChange` draws every frame while a view shows water, and it rests once the `timeScale` of the world is 0. The uniforms `water_color`, `water_foam`, `water_surface`, `water_transmission` and `water_grid` of the material give its color, its foam, its roughness with its ripples, the light that passes through it and the cells of its grid. The preset `'water'` starts the material with numbers that suit a sea, and the app changes the ones it wants. A material made with `graphics3d.surfaceShader('water')` starts with the same numbers. In a [large world](world-cells.md), the sea stays in place as the origin of the tree moves.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local waves = m.gerstnerWaves3d({{direction = {1, 0.3}, wavelength = 12, amplitude = 0.4}, {direction = {-0.4, 1}, wavelength = 5, amplitude = 0.15}})
local surface = graphics3d.newMaterial({preset = 'water'})
surface:set('water_color', {0.02, 0.12, 0.16, 0.85})
surface:set('water_foam', {0.9, 0.95, 1, 0.3})
surface:set('water_surface', {0.05, 0.2, 2, 0.5})

local Lake = {}

function Lake:enter()
    local world = graphics3d.renderWorld(scene.world(self))
    local grid = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(100, 100), widthSegments = 96, depthSegments = 96}))
    world:add({mesh = grid, materials = {surface}, castsShadows = false})
    self.water = world:addWater({material = surface, waves = waves})
end

return Lake
```

#### Clear water and its shore

Water whose material has a `transmission` above 0 lets the light of its bed through. The uniform `water_transmission` says how: the share of the light that deep water lets through, the thickness of the water in meters and the distance in meters at which the light keeps the share of its color.

```lua
local clear = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), transmission = 1})
clear:set('water_color', {0.05, 0.3, 0.4, 1})
clear:set('water_transmission', {0.9, 1, 2, 0})
```

At the shore the water is almost invisible, so wet sand keeps its color. The deeper the bed lies, the more the water takes on its own color. Once the view crosses the thickness, 1 meter here, the water shows its full color, and deeper water looks the same. Give a pool a small thickness and a lagoon with a wide clear edge a larger one. Water whose first number is 0 lets no light through, at the shore neither. Add the mesh with `castsShadows = false`, since the shadow of clear water tints its whole bed in the color of the water, at the shore too.

#### The sea of a wind

A few waves by hand make a calm lake. An open sea holds thousands, from the long swell down to the chop that glitters in the sun, and their heights follow the wind. The function [`m.waveSpectrum3d`](../lua-api/math.md#wavespectrum3d) makes such a sea from the speed of the wind in meters per second and its direction, by the JONSWAP spectrum that sailors and harbor builders use. A light breeze of 4 meters per second gives small waves, and a gale of 20 gives a rough sea. The `fetch` is the open water that the wind blew over, so a lake of 2000 meters stays flatter than the ocean under the same wind.

```lua
local wind = m.waveSpectrum3d({direction = {1, 0.4}, windSpeed = 11})
local sea = world:addWater({material = surface, spectrum = wind})
local field = physics:addForceField({kind = 'buoyancy', position = {0, -10, 0}, size = {400, 20, 400}, waves = wind.waves})

function Scene:update(dt)
    sea.time = field.time -- The waves that show stand where the bodies float on them.
end
```

The water draws the 16 longest waves of the wind and adds the shorter ones on the GPU, with three squares of waves of different lengths that repeat without a pattern that shows. Their crests foam where they break, and the foam fades over the `foamLife` of the water. The floating bodies of the physics follow the 16 long waves alone, since the short ones live only on the GPU. The property `detailHeight` of the water tells how high those short waves are, about 6 centimeters in a light breeze of 4 meters per second, 25 at 8 and 57 in a gale of 20.

The short waves need a device with compute programs that write images of half floats. Elsewhere, such as in WebGL2, the water draws the long waves with the ripples of its material, `water:support()` answers `fallback` for `detail` with the reason, and the log says it once. The option `detailSize` gives the texels along each square, 256 by default, 128 for a phone, 64 for a distant lake and 0 for the long waves alone. The squares take about 19 MB of the memory of the GPU at 256 texels, 4.7 MB at 128 and 1.2 MB at 64. A sea whose time stands still computes nothing.

#### Reflections

Water mirrors the light of the sky and of the [reflection probes](reflection-probes.md) by itself. Rippled water far away blurs that mirror, which takes in some of the ground of the sky near the horizon, so a ground much darker than the horizon darkens such water a little. A pier, a cliff or a boat shows in the water once the property `reflections` asks for more:

| `reflections` | What the water mirrors | What it costs | Where it runs |
| --- | --- | --- | --- |
| `'sky'`, the default | The sky and the reflection probes. | Nothing more. | Everywhere. |
| `'screen'` | Also the opaque surfaces that the view already shows. What stands outside the view or hides behind something is missing, and the sky takes its place. | A search of up to 32 steps over the screen for each pixel of water. | On water that transmits light, a material with a `transmission` above 0. |
| `'planar'` | The whole world, as still water mirrors it, tilted by the waves. | The world draws once more for each view, at the `reflectionScale` of its size. | On every device that blends into textures of half floats and filters them. |

A lake with a village on its shore looks best with `'planar'`, and an open sea with a few boats does well with `'screen'` or `'sky'`. The `reflectionScale`, 0.5 by default, makes the mirrored view smaller, and `reflectionLayers` holds the bits of the layers that it draws, such as 1 for the first layer alone while the grass of the shore stands in the second. The mirrored view leaves the water itself out and draws without the effects of the screen. It draws only for a view that reaches a visible mesh of the water, so a lake behind the camera costs no second view.

```lua
local surface = graphics3d.newMaterial({preset = 'water', alphaMode = 'opaque', transmission = 1})
surface:set('water_transmission', {0.85, 1.5, 4, 0})
local lake = world:addWater({material = surface, waves = waves, level = 12, reflections = 'planar', reflectionScale = 0.5, reflectionLayers = 1})
```

The property `level` is the height of the still water in the world, around which the waves rise and sink. The planar reflections mirror the world at that height, so give the water the height of its grid. Up to 4 views of a frame see planar reflections, such as the halves of a split screen, and further ones mirror the sky. The eyes of a stereo camera, of a headset and of a group camera mirror the sky too, since one mirrored view fits one eye. Water that cannot mirror what it was asked to mirrors the sky, `water:support()` answers `unsupported` for `reflections` with the reason, and the log says it once.

#### Caustics

On the bed of a sunny pool, the waves gather the light into a net of bright lines that never rests. The property `caustics` turns it on, here with the material and the waves of the [lake](#water):

```lua
local pool = world:addWater({material = surface, waves = waves, level = 1.2, caustics = true, causticsArea = 4, causticsDepth = 1.5})
```

Every directional light that shines down then draws the net on whatever its light reaches under the lowest wave, times its color and with its shadows, so a fish under a boat stays dark. The lines are sharpest `causticsDepth` meters down, 2 by default, and blur above and below that depth. The net is one square of `causticsArea` meters, 6 by default, that repeats, so a small pool takes a small one and a lagoon a larger one. The option `causticsSize` gives the texels along the square, 128, 256 by default, or 512. The water draws the square once for each frame in which its time moves and a view reaches under its `level`. The net comes from ripples of its own and not from the waves that show.

Keep these in mind:

- The height alone tells what lies under the water. A dry valley or a cellar below the `level` takes the lines too, so leave `caustics` off in a world with land under the level of its water.
- The suns of a world shine through the caustics of one water at a time. Another water that asks for them answers `unsupported` for `caustics` in `water:support()`, with the reason, and the log says it once.
- A directional light with a [cookie](lighting.md#light-cookies) of its own keeps that cookie and draws no caustics, and one that comes in almost level with the water draws none either.
- They need a device that blends into textures of half floats and filters them, and they share the texture array of the light cookies.

#### Under water

A camera that dives sees through the water by itself. The view fades with the distance into the color that the deep water gives off, bluer or greener by `water_color`, and that color gets darker the deeper the camera goes, since the light of the sky and the suns fades on its way down. The third number of `water_transmission`, the distance at which the water keeps the share of its color, tells how clear the water is. It starts at 4 meters, and a material that sets it to 0 sees 10 meters that way. A camera half under water shows both sides, with the line between them where the waves cross the lens. In a world with [grids of light probes](light-probes.md), the light of the probes takes the place of the light of the sky, so a pool in a dark cave stays dark while the sky outside is bright. The view under water takes the light of every grid at the camera, whatever the `layers` of the grid, while the surface takes only the grids that reach its own layers.

```lua
surface:set('water_color', {0.05, 0.45, 0.55, 1})
surface:set('water_transmission', {0.85, 1.5, 12, 0})
```

The water fills the views whose camera stands lower than its surface and over whose place its mesh lies, so give the water its `level`, and not inside the boxes of its `exclusions`. Set `underwater` to `false` for a camera that never gets wet, such as one inside a glass tunnel. The water leaves these views as they are:

- A view that draws over another one, with a camera whose `clear` is `'depth'` or `'none'`, such as the hands of the player, since the view under it already shows the water.
- A view of an orthographic camera.
- A view on a device that samples no depth of the views. The water answers `unsupported` for `underwater` there, with the reason, and the log says it once.

The water lies over the light of the finished scene, so a blended surface, such as a bubble or a particle, fades by the distance of the opaque surface behind it. From the dry hold of a boat, a window shows what lies outside as through air.

#### The surface from below

A diver who looks up sees the sky only through a round window overhead, since water bends light. Around that window, about 49 degrees from straight up, the surface turns into a mirror. The water draws both: inside the window it shows the bent sky, and around it the `water_color` under the light that falls on the water. When the material transmits light, the window shows what the view draws above the water instead, its surfaces and its background, so a world without a sky shows the `clearColor` of the camera there, as it does above the water. The grid of the water needs a material with `doubleSided` to show from below.

#### Foam and far water

Foam shows only on sharp crests. The sharpness of the water at a point is the steepness of each wave where its crest passes there, averaged over the waves, so it reaches the mean steepness of the waves where all their crests meet and stays at 0 on a flat sea. The first three numbers of `water_foam` give the color of the foam, and the fourth gives the sharpness where the foam starts. Crests sharper than that foam, and a lower number gives more foam. The preset `'water'` starts it at 0.3. The foam starts as a thin film that the water shows through. A noise that drifts with the ripples breaks it into threads around open cells, which grow opaque as the crest sharpens, and only the sharpest crests close most of their cells. The threads stand over the water, so the light shades them as a rough surface. The foam ends soon in front of the crest and trails behind it, where it opens into cells again and fades. Far foam, whose web is finer than a pixel, shows as an even tone, so it never flickers. A swell whose crests never pass that sharpness never foams, however large its waves are, so a calm sea stays clear while a storm, whose waves are steeper, foams on many crests.

A grid draws a wave only where it has more than two cells along the length of the wave, and a pixel shows a ripple only where the ripple spans more than a few pixels. Past that point the wave or the ripple turns into false lines and specks. The water fades each wave out where the cells of its grid grow past a quarter of its length, and it is gone where they reach half of it. It fades each ripple out where a pixel spans too much of it in any direction, as a texture takes a smaller level of its mipmap, so ripples whose crests run away from the eye fade with the others and never form a fan of straight lines on far water. Far water therefore shows the long swell that its cells follow and reflects the sky smoothly. Water that leans away from a low eye mirrors the sky just over the horizon, since real waves and ripples hide behind each other there, so it neither turns gray nor shows the ground color of the sky. The uniform `water_grid` describes the cells: the size in meters of a cell under the camera, and how much it grows for each meter away from the camera, followed by two zeros. A grid whose cells grow with the distance, such as rings around the camera whose spacing grows by the same share each time, reaches the horizon with few vertices. On a calm sea, whose waves are far lower than the eye, the far rings lie edge on and many of them share one pixel, so let the spacing grow faster there, to about four pixels of a view 1080 pixels high: the square of the distance times 0.0034, divided by the height of the eye. Such a sea reaches the horizon with 10,000 to 20,000 triangles. Waves that rise near the height of the eye still show far out, so keep the cells of a rough sea square up to the horizon. Without `water_grid`, every wave shows at every distance. The fade changes only what shows, and the water of the physics floats bodies on every wave. The short waves of a wind fade the same way with the cells, and far water where they no longer show keeps a wider highlight in their place, as real water does.

```lua
-- Rings around the camera, 64 cells around each ring, so a cell spans 2 pi over 64 of its distance.
surface:set('water_grid', {0, 2 * math.pi / 64, 0, 0})
```

Keep the cells of the grid several pixels apart as far as the water shows. Water is the costliest surface of most views, and a GPU works out its light again for each triangle that touches a pixel, up to once for each sample of the pixel. Toward the horizon the eye sees the water at a low angle, so the rings around the camera lie closer together on the screen the farther they are: from an eye 4 meters over the water, in a view 1080 pixels high, rings of 64 cells lie about 4 pixels apart at 100 meters, and rings of 160 cells less than 2. On an Apple TV 4K of 2017 with 4 samples in each pixel, a sea of rings of 160 cells took 68 milliseconds more in every frame than the same sea of rings of 16. So use the fewest cells that still carry the longest waves, 48 to 64 around each ring for an open sea, and let the water fade the shorter ones out.

#### Shores, boats and dry holds

Water reads as water by its depth as much as by its waves. A water material with a `softDistance` fades by the depth of the water over what lies under it, measured along the camera: over a bed a few centimeters down it shows the bed, over deep water it keeps its own color, and the line where it meets a hull, a rock or a quay is soft instead of a hard cut. The fade reads the depth of the opaque surfaces of the view, so a soft water material makes its view draw a G-buffer, as soft particles do. A soft material takes no transmission.

```lua
local surface = graphics3d.newMaterial({preset = 'water', softDistance = 1.5})
```

The water never shows inside the boxes that keep it out, such as the dry hold of a boat whose floor lies under the water line. The property `exclusions` of the water takes up to 8 `Obb3D` boxes, and the shader cuts away every point of the water inside one of them in every pass, so the floor of the hold shows through the waves around it at any angle of the boat. The exclusions of the water of [3D physics](physics.md#gravity-water-and-wind) give these boxes where they lie now with `field:exclusionBoxes()`, so what the eye sees dry is what the physics keeps dry.

A boat, a duck or a person who wades pushes the water. The property `pushers` takes up to 8 pushers, each with its center in the world, its radius and how deep the water sinks under it. The water sinks under a pusher and rises in a ring around it, where it foams. The pushers move only what shows, so what floats on the water of the physics keeps to the waves, and a grid needs cells smaller than the radius to show them.

#### Wakes and splashes

A pusher that comes, moves or leaves sends waves out, so a boat pulls a wake behind it and a stone that falls into a pond leaves a ring that grows. The water runs these waves on the GPU, in a square of `wakeArea` meters with `wakeSize` texels along its side. The square follows the camera of the first view of the world in each frame, or the `wakeCenter` that the app gives, such as the boat of the player. It moves by whole texels, so a wake stays in its place while the camera travels. Waves die away at the edges of the square, over the `wakeLife` of the water and with the distance they run. A pusher that dips the water by more than about 15 centimeters in a second also leaves foam behind, which the `wakeLife` fades.

The first pusher of the water starts the wake, and one that is there from the first frame lies in the water without a splash. The property `depth` makes a splash too: a pusher whose depth grows over a few frames, such as a foot that steps in, sinks the water faster than it can flow away. Six lives after the last push, the water stops running the wake until something pushes it again.

| Water | `wakeArea` | `wakeSize` | Memory of the GPU |
| --- | --- | --- | --- |
| A sea with a boat | 40, the default | 512, the default | 4 MB |
| A lake on a phone | 30 | 256 | 1 MB |
| A bowl or a fountain | 1.6 | 128 | 256 KB |

The pixels show wakes as small as a few texels, and the vertices of the grid follow them where its cells span less than about an eightieth of the `wakeArea`, which `water_grid` tells. A `wakeSize` of 0 leaves the wakes out. Wakes run on every device that draws into textures of half floats and filters them, and elsewhere `water:support()` answers `fallback` for `wake` with the reason, and the water only sinks under its pushers. The pond below takes the material and the waves of the [lake](#water), and a duck swims in it:

```lua
local pond = world:addWater({material = surface, waves = waves, wakeArea = 12, wakeSize = 256, wakeCenter = {4, 0, -3}})

function Scene:update(dt)
    pond.pushers = {{center = duck.position, radius = 0.25, depth = 0.06}}
end
```

#### Rivers and currents

The property `flow` gives the water a current, whose `velocity` along `x` and `z` is in meters per second. The current carries the ripples, the foam and the wakes, so a leaf that floats on it moves with the pattern under it. A river runs faster in its middle than along its banks, so a flow also takes a `map`: rows of `columns` velocities, two numbers for each place, over an area of the `size` around a `center`. The map adds to the `velocity`, a point between places blends the four nearest, and a point outside the area takes the nearest edge.

The map holds the same numbers as the `flowMap` of the water of [3D physics](physics.md#gravity-water-and-wind), so one list moves what shows and what floats. The waves travel by themselves, and a current does not carry them: neither the long waves, since the physics floats bodies on them where they are, nor the short waves of a wind.

```lua
-- A river along `x` that runs at 2 meters per second in its middle and stands still at its banks.
local banks = {0, 0, 0, 0, 2, 0, 2, 0, 0, 0, 0, 0}
local river = world:addWater({material = surface, flow = {map = banks, columns = 2, center = {0, 0, 0}, size = {40, 8}}})
physics:addForceField({kind = 'buoyancy', position = {0, -2, 0}, size = {40, 4, 8}, flowMap = banks, flowMapColumns = 2})
```

One hook keeps the water that shows and the water that floats bodies together, here the `sea` and the `field` of the [sea of a wind](#the-sea-of-a-wind) with a hero who wades in it:

```lua
function Scene:update(dt)
    sea.time = field.time
    sea.exclusions = field:exclusionBoxes()
    sea.pushers = {{center = hero.position, radius = 0.6, depth = 0.12}}
end
```

In C++, `graphics3d::Graphics3DPlugin::createWater` makes a `graphics3d::Water3D` from its `Options`, `graphics3d::RenderWorld3D::addPart` adds it to a world, and `math::WaveSpectrum3D` makes the sea of a wind.

### Foliage and wind

A scene has one wind, which `graphics3d.setSceneWind(wind)` sets for every surface that reads it, the foliage and the [fur](#fur) alike. The table gives its direction, its strength and the flutter of the leaves, and the gusts that roll along it. The strength is the distance in meters that the wind moves the top of a plant 1 meter tall. The gusts come in groups with calms between them, and `gustStrength` gives the share of the strength that comes and goes with them, so 0 blows a steady wind.

Each material of the foliage surface keeps how it answers the wind in the four numbers of `foliage_bend`:

| Number | Meaning |
| --- | --- |
| First | The bend height in meters of the mesh, where the plant bends in full, such as the length of a blade of grass or the height of a tree. |
| Second | The share it takes of the strength of the wind: 1 for grass and less for a stiff tree. |
| Third | The share it takes of the flutter of the leaves. |
| Fourth | The share it takes of the push of the benders: 1 for grass and 0 for a tree that nobody pushes aside. |

Each vertex sways by the square of its height over the bend height, as a stem bends more toward its tip, and the top comes down as it leans. The four numbers start at 1, and a plant whose second and fourth numbers are 0 or a scene without a wind stands still. A batch of foliage copies moves as one field, since every copy reads the gust at its own place, and a larger copy sways farther. A view leaves out the copies whose bounds it does not see, so widen the bounds of the mesh with `mesh:setBounds`. A plant never leans farther than its bend height, and without benders it leans by the bend height times the strength and its share.

A bender is a sphere in the world, such as a character that walks through the grass, and a wind takes up to 16 of them. It pushes the plants whose stem it touches away from its center, so a character that passes over a bridge leaves the grass under it alone. Every plant pays for each bender of the wind, so set only those near the camera, and a material that takes no push pays for none. In a [large world](world-cells.md), `graphics3d.shiftWind(wind, offset)` keeps the gusts and the benders in place as the origin of the tree moves.

```lua
local grassMaterial = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), alphaMode = 'mask', doubleSided = true})
grassMaterial:set('foliage_color', {0.35, 0.6, 0.2, 1})
grassMaterial:set('foliage_bend', {0.5, 1, 1, 1})
grassMesh:setBounds(m.box3d({-0.6, 0, -0.6}, {0.6, 0.6, 0.6}))

local treeMaterial = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), alphaMode = 'mask', doubleSided = true})
treeMaterial:set('foliage_color', {0.2, 0.45, 0.15, 1})
treeMaterial:set('foliage_bend', {6, 0.3, 0.8, 0})

function Scene:update(dt)
    graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = 0.2, gustLength = 15, benders = {{center = player.position, radius = 0.8}}})
end
```

A surface shader of an app sways in the same wind through the library `haylen/3d/wind3d.glsl`. It pastes the block `haylen_wind3d` into its vertex block, which takes the uniform binding 1. Every function takes the vertex `v`, so the shadows and the motion of the surface follow its image. The function `haylen_wind_direction(v)` gives the direction with the strength in `w`, `haylen_wind_gust(v, place)` the share of its strength that the wind blows with at a place and `haylen_wind_flutter(v, point, fine)` the flutter of the leaves, whose waves are `fine` times as short. The function `haylen_wind_bender_count(v)` counts the benders, and `haylen_wind_bender(v, index)` gives the center of each one with its radius in `w`.

```glsl
@include haylen/3d/surface3d.glsl
@include haylen/3d/wind3d.glsl

@block surface_vertex
@include_block haylen_wind3d

// A flag hangs from the pole at x 0 of its mesh and swings farther toward its free end.
void haylen_vertex(inout HaylenVertex v) {
    vec4 wind = haylen_wind_direction(v);
    float reach = max(v.object_position.x, 0.0) * wind.w * haylen_wind_gust(v, v.model[3].xyz);
    v.world_position += wind.xyz * reach + v.world_normal * reach * haylen_wind_flutter(v, v.world_position, 1.0);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(0.8, 0.1, 0.1);
}
@end

@variants surface3d (lit) (normal) [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (normal) [motion]
@variants surface3d (caster)
```

### The surfaces of an old console

The retro surface gives a mesh, skinned or not, the look of the first consoles of 3D. An app that lists its [features of 3D](rendering.md#features-of-3d) names `readyMaterials` for it. Draw it with a small texture and the filter `'nearest'`, give the grid the resolution of such a console, and set the `samples` of the camera to 1, since the antialiasing would soften the trembling edges. The effects [`'pixelation'` and `'posterize'`](post-processing.md#looks-of-old-screens-and-prints) add the low resolution and the dither of its picture.

```lua
local graphics3d = require('haylen.graphics3d')

local crate = graphics3d.newMaterial({shader = graphics3d.surfaceShader('retro')})
crate:set('retro_grid', {320, 240, 1, 0})
crate:set('retro_color', {1, 1, 1, 1})
crate:set('retro_settings', {1, 0, 0, 0})
crate:set('retro_texture', crateTexture)
world:add({mesh = crateMesh, materials = {crate}})
```

### Bending along a curve

The bend surface lays a mesh along a [`Spline3D`](../lua-api/math.md#spline3d) in the vertex stage. The length of the mesh along `-z` follows the curve, `x` goes along the binormal of the curve and `y` along its normal, as the tool [`meshTools.bend`](meshes.md#mesh-tools) does on the CPU. The function `graphics3d.setBend(material, box, curve, options)` writes the curve and the place of the mesh on it into the material, a few hundred numbers and no vertex, so an app calls it every frame to move a mesh along its curve. Split a long mesh across its length first, such as with `meshTools.tessellate`, since only its vertices follow the curve.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local track = m.spline3d({{0, 0, 0}, {10, 1, -8}, {20, 0, 0}, {10, 0, 8}}, {closed = true})
local wagon = graphics3d.meshTools.tessellate(graphics3d.primitives.box({size = m.vec3(1.2, 1, 6), tangents = false}), 0.25)
local mesh = graphics3d.newMesh(wagon)
local paint = graphics3d.newMaterial({shader = graphics3d.surfaceShader('bend')})
paint:set('bend_color', {0.8, 0.2, 0.1, 1})
paint:set('bend_settings', {0.4, 0, 0, 0})
world:add({mesh = mesh, materials = {paint}})

function Scene:update(dt)
    self.distance = (self.distance or 0) + 5 * dt
    mesh:setBounds(graphics3d.setBend(paint, wagon.box, track, {offset = self.distance}))
end
```

The function returns the box around the bent mesh, which `mesh:setBounds` takes, so the view and the shadows never drop a mesh that left its own box. The matrix of the instance places the curve in the world. The copies of a batch share the curve of their material, and the first number of the [custom data](#custom-data-of-instances) of each instance moves it that many meters along the curve, such as the wagons of one train. The surface reads the vertices as the mesh was made, so a skin and morph targets do not move a bent mesh, and picking meets the straight one.

A surface shader of an app bends its vertices the same way through the library `haylen/3d/bend3d.glsl`. It pastes the block `haylen_bend3d` into its vertex block and calls `haylen_bend`. The uniforms of the bend take the binding 1, and `graphics3d.setBend` writes them.

```glsl
@include haylen/3d/surface3d.glsl
@include haylen/3d/bend3d.glsl

@block surface_vertex
@include_block haylen_bend3d

void haylen_vertex(inout HaylenVertex v) {
    haylen_bend(v);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(0.9, 0.6, 0.1);
}
@end

@variants surface3d (lit) [normal] [uv] [shadows|shadows pcss] [occlusion] [worldeffects]
@variants surface3d (caster) [uv]
```

### Fur

The fur surface grows a coat out of a mesh with normals and texture coordinates. Its material draws the mesh in shells, and each shell shows one slice of the strands, so 24 to 48 shells read as hairs. The function `graphics3d.setFur(material, fur)` writes the coat: the length of its strands in meters, how many grow along each texture coordinate, how thick they are, how far they hang, their color and a texture. The material takes the alpha mode `'mask'`, or `'hashed'` for the softest edges, since the shells show the strands by what they cut away.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local coat = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask', shells = 32})
graphics3d.setFur(coat, {length = 0.05, density = m.vec2(160, 160), color = {0.75, 0.5, 0.3, 1}, droop = 0.6})

local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.3, widthSegments = 64, heightSegments = 32}))
ball:setBounds(m.box3d({-0.35, -0.35, -0.35}, {0.35, 0.35, 0.35}))
world:add({mesh = ball, materials = {coat}})
```

The alpha of the texture gives the length of the strands at each point as a share of `length`, 0 for bare skin, so one image paints the colors of a cat and leaves its nose and its paws bare. The colors of the vertices do the same. A strand keeps its length when it bends and never enters the skin. Where the camera is so far that a pixel holds more than one strand, the coat turns into a smooth body as thick as its strands on average, so it never shimmers.

Every coat leans in the [wind of the scene](#foliage-and-wind), which `graphics3d.setSceneWind(wind)` sets for the foliage too. Its benders comb the fur they touch, such as a hand that strokes a cat. The option `windInfluence` of a coat tells how much of that wind it takes, and a scene without a wind keeps the strands still.

```lua
function Scene:update(dt)
    graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.2), strength = 0.4, frequency = 0.6, gustLength = 3, benders = {{center = hand.position, radius = 0.12}}})
end
```

An app that lists its [features of 3D](rendering.md#features-of-3d) keeps `alphaMask` for fur, and `materialExtensions` for fur that takes light.

### Crowds

A crowd is thousands of copies of one animated model, such as the people of a stadium, a flock of birds or a school of fish. A skeleton for each one costs time on the CPU in every frame. A vertex animation costs none: a tool bakes the clips of the model into frames once, the place and the normal of every vertex at every frame, and the vertex stage reads them from a texture. The instances that share the mesh and the materials draw together, whatever clip each one plays.

The command [`haylen app bake vertex-animation`](../reference/commands.md#app-bake-vertex-animation) bakes the clips of a glTF file of the app into a file `.vertexanimation`:

```sh
haylen app bake vertex-animation my-app --model models/fan.glb --output crowds/fan.vertexanimation --clips Idle,Cheer --levels 3
```

The file loads as the asset `vertexAnimation3d`, a [`VertexAnimation3D`](../lua-api/graphics3d.md#vertexanimation3d) with the `mesh` that every instance shows. The method `animation:newMaterials(materials)` makes the materials of the crowd from the materials of the model. What an instance plays is its [custom data](#custom-data-of-instances), which `animation:customData(playback)` makes from the name of a clip, its speed and the second where it starts:

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')

local fan = assets.load('crowds/fan.vertexanimation')
local materials = fan:newMaterials(assets.load('models/fan.glb').materials)
for seat = 0, 9999 do
    world:add({
        mesh = fan.mesh,
        materials = materials,
        transform = m.compose(m.vec3(seat % 100, 0, seat // 100)),
        customData = fan:customData({clip = 'Cheer', speed = 0.9 + math.random() * 0.2, time = math.random() * 2, worldTime = world.time}),
    })
end
```

The clips follow [the time of the world](#the-time-of-a-world), so no Lua and no C++ runs for an instance while it plays, and `world.timeScale` slows, stops or speeds the whole crowd. An instance starts another clip when it takes new custom data, with the time of the world of that moment in `worldTime`:

```lua
instance.customData = fan:customData({clip = 'Idle', worldTime = world.time})
```

A clip changes at once, without a crossfade, so a crowd hides the change best where one clip ends as the other begins. A speed below 0 plays the clip backward and 0 holds it at `time`. A clip that loops blends its last frame into its first one, and a clip named in `--held-clips` plays once and holds its last frame.

The surface `'vertexAnimation'` reads the base color of the material of the model with its texture and the transform of that texture, its roughness, its metallic share, its emissive color and its alpha. It reads no other texture, such as a normal map, and lights every lit model as `'lit'`. A crowd that needs more takes a surface shader of the app that includes the same library, whose block gives the vertex hook its one call. The library takes the uniform block at binding 1 and the texture and the sampler at binding 4, and `animation:writeTo(material)` writes the frames into a material of that shader:

```glsl
@include haylen/3d/surface3d.glsl
@include haylen/3d/vertexanimation3d.glsl

@block surface_vertex
@include_block haylen_vertex_animation3d

void haylen_vertex(inout HaylenVertex v) {
    haylen_vertex_animation(v);
    v.custom0 = vec4(v.custom_data.w);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = mix(vec3(0.8, 0.1, 0.1), vec3(0.1, 0.2, 0.8), f.custom0.x) * f.color.rgb;
}
@end

@variants surface3d (lit) [normal] [color] [shadows] [occlusion] [worldeffects]
@variants surface3d [color] [worldeffects]
@variants surface3d (gbuffer) [normal] [color] [motion]
@variants surface3d (caster) [color]
```

```lua
local shirts = graphics3d.newMaterial({shader = assets.shader('shaders/shirts.shader')})
fan:writeTo(shirts)
```

The fourth number of the custom data belongs to the app, such as the team of a fan above.

The frames take 8 bytes for each vertex, or 12 with the tangents that a normal map needs. A mesh of 1500 vertices with 4 seconds of clips at 30 frames a second takes 1.4 MB. A lower rate, such as 15 frames a second, halves it and still looks smooth, because the vertex stage blends between two frames. Levels of detail, `--levels`, draw the far copies with fewer triangles from the same frames. The file holds at most 64 clips.

An app may also bake while it runs, on a worker, with [`graphics3d.bakeVertexAnimationAsync`](../lua-api/graphics3d.md#graphics3dbakevertexanimationasyncbytes-options), or give the frames itself with [`graphics3d.newVertexAnimationData`](../lua-api/graphics3d.md#graphics3dnewvertexanimationdataoptions), such as the frames of a cloth or a wave that a simulation made. Two frames of a flag that swings:

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local left = graphics3d.primitives.quad({size = m.vec2(1, 0.6)})
local right = graphics3d.meshTools.merge({{mesh = left, transform = m.compose({0, 0, 0}, m.fromAxisAngle(m.up(), 0.4))}})
local data = graphics3d.newVertexAnimationData({mesh = left, clips = {{name = 'Swing', framesPerSecond = 2, frames = {left, right}}}})
local flag = graphics3d.newVertexAnimation(data, 'flag')
world:add({mesh = flag.mesh, materials = flag:newMaterials({}), customData = flag:customData({clip = 'Swing', worldTime = world.time})})
```

Characters near the camera that blend clips, look at things or hold objects keep a skeleton, as the [animation guide](animation.md) explains, and the crowd behind them takes a vertex animation. An app that lists its [features of 3D](rendering.md#features-of-3d) keeps `vertexColors` for a crowd whose mesh has colors and `alphaMask` for one that its texture cuts.

### Impostors

An impostor stands in for a far model, such as a tree of a forest. It shows pictures of the model on two triangles, so a tree of a hundred thousand triangles costs almost nothing once it is small on the screen. The command [`haylen app bake impostors`](../reference/commands.md#app-bake-impostors) bakes one from a glTF file of the app:

```sh
haylen app bake impostors my-app --model models/tree.glb
```

The command writes `models/tree-impostor.glb` beside the model, and an app loads it as a model like any other. The file holds views of the model from every side, 12 along each side of a square grid by default, with the color, the normal, the depth, the roughness and the light of its own at every pixel. The surface shader of the engine blends the three views nearest to the direction of the camera and moves each one to the depth that it saw, so the tree turns without a jump, takes the light and the shadows of the world, casts a shadow of its own and stands at the right place behind and before what is around it.

A [group of levels](performance.md#groups-of-levels) shows the model up close and its impostor from far away:

```lua
local oak = tree:add({name = 'oak'}) -- The variable `tree` is the node tree of the world.
oak:addComponent('lodGroup3d', {screenSizes = {0.15}})
assets.load('models/tree.glb'):instantiate(oak)
local far = assets.load('models/tree-impostor.glb'):instantiate(oak)
far:addComponent('lodGroup3d', {lodGroupLevel = 1}) -- The impostor shows once the tree covers less than 15 percent of the view.
```

The trees that no camera comes near need no model at all, and a [batch](#batches) draws them all in one call:

```lua
local impostor = assets.load('models/tree-impostor.glb')
local forest = world:add({mesh = impostor.meshes[1], materials = impostor.materials})
world:setBatch(forest, copies) -- The matrix of each tree places, turns and scales it as it does the model.
```

- `--view-size` gives the pixels along each side of a view, 128 by default. A good size is what the model spans on the screen where the impostor takes over, and more only costs memory. The images span the views times this size, 1536 pixels by default.
- `--views` gives the views along each side of the grid. More views turn the model in smaller steps, which a model with thin or deep parts needs, such as a crane.
- `--hemisphere` keeps the views from above the horizon alone, so the same count of views lies closer together. It fits a model that no camera sees from below, such as a house on the ground.
- `--node` bakes one node of the file with everything under it, for a file that holds many models.

An impostor shows the model at rest, so a character that moves takes a [vertex animation](#crowds) instead. A part that lets light through, such as glass, covers the share of the pixels that its alpha gives. The profiles of `models` and `textures` of `haylen.json` encode the images of an impostor as they do those of any model, and an app that lists its [features of 3D](rendering.md#features-of-3d) keeps `alphaMask` for its outline.

#### Impostors baked while the app runs

A model that no file holds, such as a tree that the app [grew](procedural.md#trees-that-grow), bakes its impostor while the app runs. The function `graphics3d.bakeImpostorAsync` draws the views of the model on the GPU, a few in each frame, so the app plays on. The tool `meshTools.addImpostorLevel` makes the impostor the last level of detail of the mesh, so one batch draws a whole forest: every tree picks its own level, the near ones show their leaves and the far ones cost two triangles each.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

local Forest = {}

-- Draws the data of a grown tree at the places of a forest, as an impostor once a tree covers less than 12 percent of the view.
function Forest.plant(world, data, materials, copies)
    async.spawn(function()
        local levels, slot = graphics3d.meshTools.addImpostorLevel(data, {screenSize = 0.12})
        local mesh = graphics3d.newMesh(levels)
        local impostor = graphics3d.bakeImpostorAsync(mesh, materials, {viewSize = 128, hemisphere = true}):await()
        materials[slot] = impostor.material
        world:setBatch(world:add({mesh = mesh, materials = materials}), copies)
    end)
end
```

- The bake takes the finest level of the mesh at rest, in still air. The far trees therefore do not sway, which no eye sees at their size.
- Every material must be opaque or have the alpha mode `'mask'`, as leaves on cards do. A material that blends or lets light through stops the call with an error, since an impostor holds one surface at each of its points.
- The images hold the base color, the normal, the depth, the occlusion, the roughness and the metallic share of the model, and not the light that a material gives off. A material with a surface shader of its own, such as the foliage surface, gives its color, its normal and its roughness.
- The views draw with the shaders of `screenEffects` and `alphaMask`, so an app that lists its [features of 3D](rendering.md#features-of-3d) keeps both.
- The images live on the GPU alone. The renderer keeps the mesh and the materials of the model for as long as something uses the impostor, and draws the images again after the system replaced a lost GPU device.
- The bake ends with its owner, and its promise then rejects with the code `cancelled`.

#### An atlas of your own

The surface `'impostor'` draws an atlas of views that the app makes itself, taken in a circle around a model that stands upright. The function `graphics3d.newImpostorMesh()` makes its quad, from `-0.5` to `0.5` along `x` and from `0` to `1` along `y`, and the matrix of each copy gives its width with its `x` axis and its height with its `y` axis. The app renders the views of the atlas, such as through `graphics3d.captureAsync` with a camera that turns around the model, and draws the near models and the far impostors as two batches that a distance splits.

## From C++

A surface shader is a `graphics::Shader` in `graphics3d::Material3D::Options::shader`, and `Material3D::set`, `setTexture`, `get` and `getTexture` take the values. `graphics3d::Shaders3D::getSurface` returns the surfaces of the engine, `graphics3d::Wind3D::writeTo` writes the wind of the scene for a renderer, `graphics3d::Fur3D::writeTo` writes a coat of fur, `graphics3d::Bend3D::write` writes the curve of a bend and returns the box of the bent mesh, `graphics3d::Impostor3D::makeQuad` makes the quad of impostors, `graphics3d::Impostor3D::addLevel` adds an impostor to a mesh as its last level, `graphics3d::Renderer3D::bakeImpostor` bakes it, `graphics3d::VertexAnimationBaker3D::bake` bakes the clips of a `graphics3d::ModelData3D` into the `graphics3d::VertexAnimationData3D` of a crowd, `graphics3d::VertexAnimation3D::create` takes it to the GPU, with its `makeMaterials` and `getCustomData`, and `graphics3d::RenderWorld3D::setBatch`, `setTime` and `setTimeScale` draw batches and move the time.

```cpp
#include <array>
#include <span>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"

void plantGrass(haylen::graphics3d::Renderer3D& renderer, haylen::graphics3d::RenderWorld3D& world, haylen::graphics3d::MeshInstance3D grass, const haylen::graphics::Shader& foliage, std::span<const haylen::math::Mat4> places) {
    haylen::graphics3d::Material3D material = haylen::graphics3d::Material3D::create({.alphaMode = haylen::graphics3d::Material3D::AlphaMode::Mask, .doubleSided = true, .shader = foliage});
    material.set("foliage_color", haylen::math::Color{0.35F, 0.6F, 0.2F, 1.0F});
    material.set("foliage_bend", std::array{0.5F, 1.0F, 1.0F, 1.0F});
    haylen::graphics3d::Wind3D wind;
    wind.strength = 0.2F;
    wind.writeTo(renderer);
    world.setMaterials(grass, {material});
    world.setBatch(grass, places);
}
```

```cpp
#include "haylen/3d/graphics/Fur3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/core/Engine.hpp"

haylen::graphics3d::Material3D makeCoat(haylen::core::Engine& engine) {
    const haylen::graphics::Shader shader = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("fur");
    haylen::graphics3d::Material3D material = haylen::graphics3d::Material3D::create({.alphaMode = haylen::graphics3d::Material3D::AlphaMode::Mask, .shells = 32, .shader = shader});
    haylen::graphics3d::Fur3D fur;
    fur.length = 0.05F;
    fur.color = haylen::math::Color{0.75F, 0.5F, 0.3F, 1.0F};
    fur.writeTo(material);

    haylen::graphics3d::Wind3D wind;
    wind.strength = 0.4F;
    wind.writeTo(engine.getService<haylen::graphics3d::Renderer3D>());
    return material;
}
```
