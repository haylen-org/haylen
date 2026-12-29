// The programs of the conformance tests of the GPU devices, which draw flat colors, sample every type of texture and write several colors, so each test reads back what a device made of one feature of the contract.

// Triangles of the vertex buffer, moved and tinted by the uniforms of each draw, at the depth of each vertex.
@vs color_vs
layout(binding=0) uniform color_params {
    vec4 offset;
    vec4 tint;
};

in vec3 position;
in vec4 color0;
out vec4 color;

void main() {
    color = color0 * tint;
    gl_Position = vec4(position.xy + offset.xy, position.z, 1.0);
}
@end

// The same triangles, placed again by the offset of each instance.
@vs instanced_vs
in vec3 position;
in vec4 color0;
in vec2 instance_offset;
out vec4 color;

void main() {
    color = color0;
    gl_Position = vec4(position.xy + instance_offset, position.z, 1.0);
}
@end

// Vertices that light green where the value that a vertex format feeds them lies on the expected one, and red anywhere else, for the formats of floats and of whole numbers with and without a sign.
@vs checked_vs
layout(binding=0) uniform checked_params {
    vec4 expected;
    vec4 tolerance;
};

in vec2 position;
in vec4 value;
flat out vec4 color;

void main() {
    bool near = all(lessThanEqual(abs(value - expected), tolerance));
    color = near ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);
    gl_Position = vec4(position, 0.5, 1.0);
}
@end

@vs checked_unsigned_vs
layout(binding=0) uniform checked_params {
    vec4 expected;
    vec4 tolerance;
};

in vec2 position;
in uvec4 value;
flat out vec4 color;

void main() {
    bool near = all(lessThanEqual(abs(vec4(value) - expected), tolerance));
    color = near ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);
    gl_Position = vec4(position, 0.5, 1.0);
}
@end

@vs checked_signed_vs
layout(binding=0) uniform checked_params {
    vec4 expected;
    vec4 tolerance;
};

in vec2 position;
in ivec4 value;
flat out vec4 color;

void main() {
    bool near = all(lessThanEqual(abs(vec4(value) - expected), tolerance));
    color = near ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);
    gl_Position = vec4(position, 0.5, 1.0);
}
@end

@fs checked_fs
flat in vec4 color;
out vec4 frag_color;

void main() {
    frag_color = color;
}
@end

// Points of one pixel, whose size a vertex stage writes for the graphics APIs that ask for it.
@vs points_vs
in vec3 position;
in vec4 color0;
out vec4 color;

void main() {
    color = color0;
    gl_Position = vec4(position, 1.0);
    gl_PointSize = 1.0;
}
@end

// Small triangles placed by the storage buffer of the vertex stage, one record of offsets for each instance after a scale for all of them, and colored by the storage buffer of the fragment stage, one color for each instance. A device without storage buffers runs the code that reads none.
@vs stored_vs
#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=0) readonly buffer stored_offsets {
    vec4 stored_scale;
    vec4 offsets[];
};
#endif

in vec3 position;
flat out int drawn_instance;

void main() {
    drawn_instance = gl_InstanceIndex;
#ifdef HAYLEN_STORAGE_BUFFERS
    gl_Position = vec4(position.xy * stored_scale.xy + offsets[gl_InstanceIndex].xy, position.z, 1.0);
#else
    gl_Position = vec4(position, 1.0);
#endif
}
@end

@fs stored_fs
#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=1) readonly buffer stored_colors {
    vec4 colors[];
};
#endif

flat in int drawn_instance;
out vec4 frag_color;

void main() {
#ifdef HAYLEN_STORAGE_BUFFERS
    frag_color = colors[drawn_instance];
#else
    frag_color = vec4(0.0);
#endif
}
@end

@fs color_fs
in vec4 color;
out vec4 frag_color;

void main() {
    frag_color = color;
}
@end

// The same triangles, moved by a block of the vertex stage and tinted by a block of the fragment stage, so each draw reads a block of each stage.
@vs moved_vs
layout(binding=0) uniform move_params {
    vec4 move;
};

in vec3 position;
in vec4 color0;
out vec4 color;

void main() {
    color = color0;
    gl_Position = vec4(position.xy + move.xy, position.z, 1.0);
}
@end

@fs tinted_fs
layout(binding=1) uniform tint_params {
    vec4 shade;
};

in vec4 color;
out vec4 frag_color;

void main() {
    frag_color = color * shade;
}
@end

// Flat triangles of two coordinates for each vertex, moved by a uniform of the vertex stage and colored by one of the fragment stage.
@vs solid_vs
layout(binding=0) uniform solid_place {
    vec4 solid_offset;
};

in vec2 position;

void main() {
    gl_Position = vec4(position + solid_offset.xy, 0.5, 1.0);
}
@end

@fs solid_fs
layout(binding=1) uniform solid_paint {
    vec4 solid_color;
};

out vec4 frag_color;

void main() {
    frag_color = solid_color;
}
@end

// One triangle that covers the viewport in one color at one depth, without a vertex buffer.
@vs plane_vs
layout(binding=0) uniform plane_params {
    vec4 plane_color;
    vec4 plane_depth;
};

out vec4 tint;

void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, plane_depth.x, 1.0);
    tint = plane_color;
}
@end

// Draws the instance of a pass of two views over the left or the right half of the target in the color of its view, at full strength for the first instance and at half for the second, with the corners of two triangles from arithmetic.
@vs views_vs
@requires multiview
layout(binding=0) uniform views_params {
    vec4 view_colors[2];
};

out vec4 tint;

void main() {
    int corner = gl_VertexIndex;
    float x = float(corner == 1 || corner == 3 || corner == 4);
    float y = float(corner == 2 || corner == 4 || corner == 5);
    gl_Position = vec4(float(gl_InstanceIndex) + x - 1.0, y * 2.0 - 1.0, 0.0, 1.0);
    float strength = gl_InstanceIndex == 0 ? 1.0 : 0.5;
    tint = vec4(view_colors[gl_ViewIndex].rgb * strength, 1.0);
}
@end

@fs plane_fs
in vec4 tint;
out vec4 frag_color;

void main() {
    frag_color = tint;
}
@end

// Writes no color, so the plane reaches only the depth attachment of a pass without colors, as a shadow map takes it.
@fs depth_fs
in vec4 tint;

void main() {
}
@end

// One triangle that covers the viewport with texture coordinates whose origin is the top-left corner.
@vs fullscreen_vs
out vec2 uv;

void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
    uv = vec2(corner.x, 1.0 - corner.y);
}
@end

// The texture parameters: x is the mip level to read, y the layer of an array, the slice of a volume or the face of a cube, z the depth a comparison tests, and w the scale of the texture coordinates of a flat texture, which reach past 1 to show how the sampler wraps.
@block sample_params
layout(binding=0) uniform sample_params {
    vec4 lookup;
};
@end

@fs textured_fs
@include_block sample_params
layout(binding=0) uniform texture2D color_texture;
layout(binding=0) uniform sampler color_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = textureLod(sampler2D(color_texture, color_sampler), uv * lookup.w, lookup.x);
}
@end

// Reads two textures at a mip level, the first in the upper half of the viewport and the second in the lower one.
@fs paired_fs
@include_block sample_params
layout(binding=0) uniform texture2D upper_texture;
layout(binding=1) uniform texture2D lower_texture;
layout(binding=0) uniform sampler paired_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    vec4 upper = textureLod(sampler2D(upper_texture, paired_sampler), uv, lookup.x);
    vec4 lower = textureLod(sampler2D(lower_texture, paired_sampler), uv, lookup.x);
    frag_color = uv.y < 0.5 ? upper : lower;
}
@end

// Samples a stream frame at its base level, with the coordinates scaled by w.
@fs frame_fs
@include_block sample_params
layout(binding=0, chroma=1, conversion=1) uniform textureFrame frame_texture;
layout(binding=0) uniform sampler frame_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = haylen_sampleFrame(frame_texture, frame_sampler, uv * lookup.w);
}
@end

// Samples with the level of detail that the derivatives of the texture coordinates give, which the sampler biases and filters anisotropically, with the coordinates scaled by w across and by y down the viewport.
@fs implicit_fs
@include_block sample_params
layout(binding=0) uniform texture2D implicit_texture;
layout(binding=0) uniform sampler implicit_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = texture(sampler2D(implicit_texture, implicit_sampler), vec2(uv.x * lookup.w, uv.y * lookup.y));
}
@end

@fs array_fs
@include_block sample_params
layout(binding=0) uniform texture2DArray layers_texture;
layout(binding=0) uniform sampler layers_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = textureLod(sampler2DArray(layers_texture, layers_sampler), vec3(uv, lookup.y), lookup.x);
}
@end

@fs volume_fs
@include_block sample_params
layout(binding=0) uniform texture3D volume_texture;
layout(binding=0) uniform sampler volume_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = textureLod(sampler3D(volume_texture, volume_sampler), vec3(uv, lookup.y), lookup.x);
}
@end

// Reads the middle of the face of a cube in the order +X, -X, +Y, -Y, +Z and -Z. The direction comes from arithmetic and not from a constant array, since the OpenGL ES translator of the Android emulator on SwiftShader reads one element of a constant array whatever index a shader computes.
@fs cube_fs
@include_block sample_params
layout(binding=0) uniform textureCube cube_texture;
layout(binding=0) uniform sampler cube_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    int face = int(lookup.y + 0.5);
    float facing = face % 2 == 0 ? 1.0 : -1.0;
    vec3 direction = vec3(face / 2 == 0 ? facing : 0.0, face / 2 == 1 ? facing : 0.0, face / 2 == 2 ? facing : 0.0);
    frag_color = textureLod(samplerCube(cube_texture, cube_sampler), direction, lookup.x);
}
@end

// Reads the base level of a cube in the direction of x, y and z.
@fs cube_direction_fs
@include_block sample_params
layout(binding=0) uniform textureCube direction_texture;
layout(binding=0) uniform sampler direction_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = textureLod(samplerCube(direction_texture, direction_sampler), lookup.xyz, 0.0);
}
@end

// Reads the middle of a face of a cube of a cube array, with the face in the order of the cube program and the cube in z.
@fs cube_array_fs
@include_block sample_params
layout(binding=0) uniform textureCubeArray cubes_texture;
layout(binding=0) uniform sampler cubes_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    int face = int(lookup.y + 0.5);
    float facing = face % 2 == 0 ? 1.0 : -1.0;
    vec3 direction = vec3(face / 2 == 0 ? facing : 0.0, face / 2 == 1 ? facing : 0.0, face / 2 == 2 ? facing : 0.0);
    frag_color = textureLod(samplerCubeArray(cubes_texture, cubes_sampler), vec4(direction, lookup.z), lookup.x);
}
@end

@fs unfilterable_fs
@include_block sample_params
@sample_type float_texture unfilterable_float
@sampler_type float_sampler nonfiltering
layout(binding=0) uniform texture2D float_texture;
layout(binding=0) uniform sampler float_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    frag_color = textureLod(sampler2D(float_texture, float_sampler), uv, 0.0);
}
@end

// Reads the sample that x of the parameters names at each pixel of a multisampled texture of the size of the target.
@fs samples_fs
@include_block sample_params
@sampler_type samples_sampler nonfiltering
layout(binding=0) uniform texture2DMS samples_texture;
layout(binding=0) uniform sampler samples_sampler;

out vec4 frag_color;

void main() {
    frag_color = texelFetch(sampler2DMS(samples_texture, samples_sampler), ivec2(gl_FragCoord.xy), int(lookup.x));
}
@end

// Writes white where the depth of the texture passes the comparison of the sampler against the depth of the parameters, and black elsewhere.
@fs shadow_fs
@include_block sample_params
@sample_type depth_texture depth
layout(binding=0) uniform texture2D depth_texture;
layout(binding=0) uniform samplerShadow depth_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    float lit = texture(sampler2DShadow(depth_texture, depth_sampler), vec3(uv, lookup.z));
    frag_color = vec4(lit, lit, lit, 1.0);
}
@end

// Writes white where the depth of the layer y of an array of depths passes the comparison of the sampler against the depth z of the parameters, and black elsewhere, as the cascades of a shadow map read.
@fs shadow_layers_fs
@include_block sample_params
@sample_type cascades_texture depth
layout(binding=0) uniform texture2DArray cascades_texture;
layout(binding=0) uniform samplerShadow cascades_sampler;

in vec2 uv;
out vec4 frag_color;

void main() {
    float lit = texture(sampler2DArrayShadow(cascades_texture, cascades_sampler), vec4(uv, lookup.y, lookup.z));
    frag_color = vec4(lit, lit, lit, 1.0);
}
@end

// Writes a color of its own into each of four targets.
@fs targets_fs
out vec4 first_color;
out vec4 second_color;
out vec4 third_color;
out vec4 fourth_color;

void main() {
    first_color = vec4(1.0, 0.0, 0.0, 1.0);
    second_color = vec4(0.0, 1.0, 0.0, 1.0);
    third_color = vec4(0.0, 0.0, 1.0, 1.0);
    fourth_color = vec4(1.0, 1.0, 1.0, 1.0);
}
@end

// Writes the index of each invocation times the factor of the uniforms after the count of the storage buffer, which every invocation adds one to with an atomic.
@cs fill_cs
layout(local_size_x = 64) in;
layout(binding=0) uniform fill_params {
    ivec4 factor;
};
layout(binding=0) buffer filled {
    uint count;
    uint values[];
};

void main() {
    uint index = gl_GlobalInvocationID.x;
    values[index] = index * uint(factor.x);
    atomicAdd(count, 1u);
}
@end

// Two programs whose one buffer holds an array alone at the same binding, of a word and of four words for each element.
@cs words_cs
layout(local_size_x = 4) in;
layout(binding=0) buffer counted {
    uint word[];
};

void main() {
    word[gl_GlobalInvocationID.x] = gl_GlobalInvocationID.x + 1u;
}
@end

@cs vectors_cs
layout(local_size_x = 4) in;
layout(binding=0) buffer placed {
    uvec4 vector[];
};

void main() {
    vector[gl_GlobalInvocationID.x] = uvec4(gl_GlobalInvocationID.x * 4u) + uvec4(1u, 2u, 3u, 4u);
}
@end

// Writes a color into each pixel of the storage image, with the red and the green of its column and its row.
@cs paint_cs
layout(local_size_x = 4, local_size_y = 4) in;
layout(binding=0, rgba8) uniform writeonly image2D painted;

void main() {
    ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
    imageStore(painted, pixel, vec4(float(pixel.x) / 3.0, float(pixel.y) / 3.0, 0.0, 1.0));
}
@end

// The constants of the variants of the specialized programs, which the vertex stage reads for the green and the fragment and compute stages for the red, so each stage takes only the constants that its code declares.
@constant green HAYLEN_GREEN
@constant red HAYLEN_RED

// One triangle that covers the viewport with a green that the constant of the vertex stage turns on.
@vs specialized_vs
out vec4 tint;

void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
    tint = vec4(0.0, HAYLEN_GREEN ? 1.0 : 0.0, 0.0, 1.0);
}
@end

// Adds the red that the constant of the fragment stage turns on, and the blue of a variant without it.
@fs specialized_fs
in vec4 tint;
out vec4 frag_color;

void main() {
    frag_color = vec4(HAYLEN_RED ? 1.0 : 0.0, tint.g, HAYLEN_RED ? 0.0 : 1.0, 1.0);
}
@end

// Writes 1 into the storage buffer where the constant of the compute stage is on and 2 where it is off.
@cs marked_cs
layout(local_size_x = 1) in;
layout(binding=0) buffer marked {
    uint mark;
};

void main() {
    mark = HAYLEN_RED ? 1u : 2u;
}
@end

@program color color_vs color_fs
@program instanced instanced_vs color_fs
@program checked checked_vs checked_fs
@program checked_unsigned checked_unsigned_vs checked_fs
@program checked_signed checked_signed_vs checked_fs
@program points points_vs color_fs
@program stored stored_vs stored_fs
@program tinted moved_vs tinted_fs
@program solid solid_vs solid_fs
@program plane plane_vs plane_fs
@program depth plane_vs depth_fs
@program views views_vs plane_fs
@program textured fullscreen_vs textured_fs
@program paired fullscreen_vs paired_fs
@program frame fullscreen_vs frame_fs
@program implicit fullscreen_vs implicit_fs
@program array fullscreen_vs array_fs
@program volume fullscreen_vs volume_fs
@program cube fullscreen_vs cube_fs
@program cube_direction fullscreen_vs cube_direction_fs
@program cube_array fullscreen_vs cube_array_fs
@program unfilterable fullscreen_vs unfilterable_fs
@program samples fullscreen_vs samples_fs
@program shadow fullscreen_vs shadow_fs
@program shadow_layers fullscreen_vs shadow_layers_fs
@program targets fullscreen_vs targets_fs
@program fill fill_cs
@program paint paint_cs
@program words words_cs
@program vectors vectors_cs
@program specialized specialized_vs specialized_fs
@program marked marked_cs
@variants specialized [green] [red]
@variants marked [red]
