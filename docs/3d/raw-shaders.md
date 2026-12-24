# 🧪 Raw shaders

This page explains raw shaders, the shaders of 3D that write their own vertex and fragment stages: when to pick one over a surface shader, the library `haylen/3d/raw3d.glsl` that they include, the functions it gives each stage, the passes a raw shader draws in, the normal and the depth it gives the G-buffer and the shadow maps, its variants, its uniforms and textures and the options of its material.

## What a raw shader is

A [surface shader](surfaces.md) fills in a surface, and the engine lights it. A raw shader writes the whole program instead. Its vertex stage reads the attributes of the mesh it needs and places each vertex, and its fragment stage computes the color of each pixel as it is, in linear light, without the lights of the world. A raw shader suits a look that no lighting model holds, such as a hologram, a field of stars, a force field, a stylized effect or a shape that a ray marches through.

A raw shader is still a material of the renderer. The library `haylen/3d/raw3d.glsl` gives its stages the matrices, the instance, the deformation of skinned and morphed meshes and one function that writes the fragment. So the shader draws in every pass the renderer draws surfaces in: the views, the depth prepass and the G-buffer, weighted transparency, the mask of [outlines](rendering.md#outlines) and the shadow maps. A raw object takes the ambient occlusion, the outlines and the shadows of its view like any surface, and it casts shadows.

## Writing a raw shader

A source includes `haylen/3d/raw3d.glsl`, writes a vertex stage and a fragment stage in the [Haylen shader language](../graphics/shaders.md#the-haylen-shader-language), and pairs them into the program `raw3d`. The vertex stage pastes the block `haylen_raw3d_vertex` with `@include_block`, and the fragment stage pastes `haylen_raw3d_fragment`. Each stage declares its own inputs, outputs, uniform blocks and textures.

This source draws a hologram whose stripes scroll up through the mesh:

```glsl
@include haylen/3d/raw3d.glsl

@vs hologram_vs
@include_block haylen_raw3d_vertex

in vec3 position;
in vec3 normal;

out vec3 hologram_world_position;
out vec3 hologram_object_position;
out vec3 hologram_normal;

void main() {
    mat4 model = haylen_raw_model();
    vec3 moved = position;
    vec3 turned = normal;
    vec3 tangent = vec3(0.0);
    haylen_deform(false, moved, turned, tangent);
    hologram_world_position = (model * vec4(moved, 1.0)).xyz;
    hologram_object_position = position;
    hologram_normal = normalize(haylen_normal_matrix(model) * turned);
    vec3 previous = (haylen_raw_previous_model() * vec4(moved, 1.0)).xyz;
    gl_Position = haylen_raw_clip(hologram_world_position, previous);
}
@end

@fs hologram_fs
@include_block haylen_raw3d_fragment

// The color of the light in linear light with its strength, and the stripes in lines per meter with their speed in meters per second.
layout(binding=6) uniform hologram_material {
    vec4 hologram_color;
    vec4 hologram_stripes;
};

in vec3 hologram_world_position;
in vec3 hologram_object_position;
in vec3 hologram_normal;

void main() {
    float line = fract(hologram_world_position.y * hologram_stripes.x - haylen_raw_time() * hologram_stripes.y);
    vec3 eye = normalize(haylen_raw_eye() - hologram_world_position);
    float rim = 1.0 - abs(dot(normalize(hologram_normal), eye));
    float alpha = clamp(0.25 + rim * 0.75, 0.0, 1.0) * step(0.4, line);
    haylen_raw_write(vec4(hologram_color.rgb * hologram_color.a, alpha), hologram_world_position, hologram_object_position, hologram_normal);
}
@end

@program raw3d hologram_vs hologram_fs
```

The tooling compiles every source under `content/shaders/` that includes `haylen/3d/raw3d.glsl` into a `.shader` package, as the [shader guide](../graphics/shaders.md#compiling) explains. A material takes it in its `shader` option with the `unlit` model, and its uniforms and textures take their values through `material:set`:

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local hologram = graphics3d.newMaterial({model = 'unlit', alphaMode = 'blend', shader = assets.shader('shaders/hologram.shader')})
hologram:set('hologram_color', {r = 0.3, g = 0.9, b = 1, a = 2})
hologram:set('hologram_stripes', {40, 0.5, 0, 0})
```

A raw source that declares no program, more than one program or a program of another name stops the command with `The raw shader <file> must declare exactly one "@program", named "raw3d", that pairs its vertex and fragment stages.`

## The vertex stage

The block `haylen_raw3d_vertex` declares the block of the view, the data of the instance and the deformation of skinned and morphed meshes, and gives the stage these functions:

| Function | Returns | Meaning |
| --- | --- | --- |
| `haylen_raw_model()` | `mat4` | The world matrix of the instance, or of the copy of a batch. It reads the data of the instance, so the stage calls it before the other functions. |
| `haylen_raw_previous_model()` | `mat4` | The world matrix in the frame before, which the motion of the G-buffer reads, and the matrix of this frame in every other pass. |
| `haylen_deform(previous, position, normal, tangent)` | nothing | Bends a position, a normal and a tangent in the space of the mesh by the skin and the morph targets of the instance, in this frame, or in the frame before when `previous` is `true`. It leaves them as they are for a mesh without a skin or targets. |
| `haylen_normal_matrix(model)` | `mat3` | The matrix that turns a normal by a world matrix, which keeps the normals of a mirrored instance facing out. |
| `haylen_raw_tint()` | `vec4` | The tint of the instance in linear light, which a raw shader multiplies where it wants it. |
| `haylen_raw_custom_data()` | `vec4` | The [custom data](surfaces.md#custom-data-of-instances) of the instance, four numbers of the app. |
| `haylen_instance_attribute(int place)` | `vec4` | An [attribute](surfaces.md#attributes-of-instances) of the instance or of the copy, for a source that includes `haylen/3d/attributes3d.glsl` and pastes its block `haylen_attributes3d` after `haylen_raw3d_vertex`. |
| `haylen_raw_time()` | `float` | The time of the world in seconds, which the [time of a world](surfaces.md#the-time-of-a-world) moves. A shader that reads it keeps its view moving in every frame. |
| `haylen_raw_eye()` | `vec3` | The position of the camera of the view. In a shadow map it stays the camera of the view that the map is drawn for, so a card turns the same side to the light as to the camera. |
| `haylen_raw_clip(world_position, previous_world_position)` | `vec4` | The position in clip space of a point of the world, which the stage writes into `gl_Position`. It takes the point of the frame before for the motion of the G-buffer, so a vertex that does not move passes its point twice. |

The stage reads the attributes of the mesh under their names, `position`, `normal`, `tangent`, `uv0`, `uv1` and `color`, and only those that it declares. A mesh that lacks one of them raises `The shader "<name>" reads the attribute "<attribute>", which the mesh lacks. Read only the attributes that the mesh has, or give the mesh that attribute.` at its first draw. The attribute `barycentric` also takes the feature `(barycentric)` in each `@variants raw3d` line, as the [edges of the triangles](surfaces.md#edges-of-the-triangles) of a surface shader do.

## The fragment stage

The block `haylen_raw3d_fragment` declares the block of the draw, the outputs of every pass and the functions that the fragment stage ends with:

| Function | Returns | Meaning |
| --- | --- | --- |
| `haylen_raw_write(color, world_position, object_position, normal)` | nothing | Writes the fragment in the pass that draws it. The color is light in linear light with its alpha, which the alpha mode of the material reads. The point of the world places the fragment, the point in the space of the mesh keeps the noise of hashed alpha on the surface, and the normal in the world goes into the G-buffer. |
| `haylen_raw_write(color, world_position, object_position)` | nothing | Writes the fragment with the normal of the face of its triangle, turned toward the camera, for a shader that keeps no normal of its own, such as one that reads only the positions of its mesh. |
| `haylen_raw_time()` | `float` | The time of the world in seconds. |
| `haylen_raw_eye()` | `vec3` | The position of the camera of the view. In a shadow map it stays the camera of the view that the map is drawn for, so a card turns the same side to the light as to the camera. |
| `haylen_raw_ray(world_position)` | `vec3` | The direction in which the pass sees a point of the world, from the camera, the light of a spot or point light, or along the parallel rays of the sun. |
| `haylen_raw_depth(world_position)` | nothing | Makes the pixel show another point of the world before `haylen_raw_write`, for a source whose variants take `fragdepth`, as [Shapes that a ray marches through](#shapes-that-a-ray-marches-through) explains. |

The function `haylen_raw_write` does what each pass needs. A view draws the color in the light of the view, opaque, masked by the cutoff, hashed or blended as the material says. The [fog](fog.md) of the view lies over it, unless the material sets `fog` or `toneMapped` to `false`. Every pass leaves out what the [clip planes](materials.md#cutting-surfaces-with-planes) cut away. The G-buffer takes the normal with the roughness of a matte surface, the real depth of the fragment and its motion, so the ambient occlusion and the other effects of the screen read the raw object as they read a surface. The revealage of [weighted transparency](materials.md#weighted-transparency), the image that keeps how much shows through the blended surfaces, takes the alpha, the mask of outlines takes the share of the pixel that the object covers in sight, and a shadow map takes the depth, the moments of a variance filter or the light that a blended object lets through. A blended object in a view whose camera clears only its depth adds none of its light to what lies behind the view, so it covers the light that the surfaces behind it add, as [views over 2D](rendering.md#views-and-2d-canvases) describe. A raw shader writes nothing else to its outputs, so it draws right in every pass.

## Shapes that a ray marches through

A raw shader can draw a shape that no mesh holds, such as a field of signed distances, inside a simple mesh around it. Its fragment stage marches from the point of the mesh along `haylen_raw_ray` until it reaches the shape, calls `haylen_raw_depth` with the point it reached and writes that point. Each pass then sees the shape where it lies: the camera, the G-buffer and the shadow maps, so the shape hides behind and in front of other surfaces and casts its own shadow. A source that does this declares `fragdepth` in each of its variants:

```glsl
@include haylen/3d/raw3d.glsl

@vs ball_vs
@include_block haylen_raw3d_vertex

in vec3 position;

out vec3 ball_world_position;

void main() {
    ball_world_position = (haylen_raw_model() * vec4(position, 1.0)).xyz;
    vec3 previous = (haylen_raw_previous_model() * vec4(position, 1.0)).xyz;
    gl_Position = haylen_raw_clip(ball_world_position, previous);
}
@end

@fs ball_fs
@include_block haylen_raw3d_fragment

// The color in linear light, and the center of the ball in the world with its radius in meters.
layout(binding=6) uniform ball_material {
    vec4 ball_color;
    vec4 ball_sphere;
};

in vec3 ball_world_position;

void main() {
    vec3 ray = haylen_raw_ray(ball_world_position);
    vec3 point = ball_world_position;
    for (int march = 0; march < 64; ++march) {
        float gap = length(point - ball_sphere.xyz) - ball_sphere.w;
        if (gap < 1e-4) {
            break;
        }
        point += ray * gap;
    }

    if (length(point - ball_sphere.xyz) - ball_sphere.w > 1e-3) {
        discard;
    }

    haylen_raw_depth(point);
    haylen_raw_write(vec4(ball_color.rgb, 1.0), point, point, normalize(point - ball_sphere.xyz));
}
@end

@program raw3d ball_vs ball_fs

@variants raw3d (fragdepth)
@variants raw3d (gbuffer) [motion] (fragdepth)
@variants raw3d (caster) (fragdepth)
```

A shader that writes its depth turns off the early depth test of the GPU for its pixels, so its mesh should stay close around the shape.

## Variants

The library declares the variants of a source that declares none of its own: the views with a mask, logarithmic depth, a skin and morph targets, the G-buffer with its motion, the revealage, the mask of outlines and the shadow maps with the moments of the variance filters and the transmittance of blended objects, the blended objects of a view whose camera clears only its depth, without a mask, and every one of them again for the passes that draw both eyes of an XR session at once, but the shadow maps, whose casters of planar shadows they take without the moments and the transmittance. A source that draws only some of them declares them with `@variants raw3d`, so its package stays small, and a source that declares its own and draws blended objects in such views adds an `(additive)` line. The features of a raw shader are `gbuffer`, `caster`, `reveal`, `outline`, `mask`, `motion`, `logdepth`, `skin`, `morph`, `depthmoments`, `transmittance`, `additive`, `stereo`, `barycentric` and `fragdepth`, and each one defines its macro, such as `HAYLEN_SKIN`. The feature `stereo` draws the two eyes of an [XR session](../xr/rendering.md#drawing-a-session) in one pass of two views, where `haylen_raw_clip` places each vertex for both eyes and `haylen_raw_ray` follows the eye that draws each pixel, so a source that leaves it out of its `@variants raw3d` lines, or whose variants take `fragdepth`, draws each eye in a pass of its own. A raw shader that reads a stereo image picks the half of each eye through `haylen_draw_eye_index()`, as the [surface shaders](surfaces.md) do.

A raw draw whose variant the package lacks fails at its first draw with `The shader "<name>" has no variant with the features <features>, which a draw of its material needs. Add them to its "@variants raw3d" lines, or leave those lines out to take the variants of "haylen/3d/raw3d.glsl".` For example, a source without `(gbuffer)` variants fails in a view with ambient occlusion. A surface that should cast no shadow sets `castsShadows` to `false` on its instance, as the sentence of a source without `(caster)` variants also says.

## Uniforms, textures and options

The uniform blocks of a raw shader take the bindings 1, 6 and 7, and its textures with their samplers take the bindings 0 to 4, as those of a [surface shader](surfaces.md#uniforms-and-textures-of-a-material) do, since the renderer keeps the others for the view, the draw and the deformation. The methods `material:set` and `material:get` read and write them, as the [reference](../lua-api/graphics3d.md#materialsetname-value) lists. A block named `scene_<collection>` or `view_<collection>` reads the [parameters that materials share](surfaces.md#parameters-that-materials-share) instead.

The options of the material still decide how the object draws: its alpha mode with its cutoff, its depth write, its faces and the overlay queue. A raw shader draws its color without the lights of its world and reads no depth of its view, so its material takes the `unlit` model and a soft distance of 0. A material that shades its faces flat or dithers raises `The raw shader "<name>" writes its color as it is, so it shades no faces flat and dithers nothing. Set the "flatShading" and "dither" of its material to false.`, a lit one raises `The raw shader "<name>" draws its color as it is, without the lights of its world. Set the "model" of its material to "unlit".`, and a soft distance above 0 raises `The raw shader "<name>" reads no depth of its view, so it does not fade softly. Set the "softDistance" of its material to 0.` when the material is made.
