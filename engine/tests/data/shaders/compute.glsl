// A compute program of the tests that reads a uniform block, a storage buffer and a texture and writes a storage buffer and a storage image, with a render program beside it, which no dispatch runs.
@cs scatter_cs
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding=0) uniform scatter_params {
    vec4 scale;
};
layout(binding=0) readonly buffer weights {
    float weight[];
};
layout(binding=1) buffer results {
    uint total;
    float values[];
};
layout(binding=0, rgba16f) uniform writeonly image2D painted;
layout(binding=0) uniform texture2D source_texture;
layout(binding=0) uniform sampler source_sampler;

void main() {
    ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
    vec4 color = textureLod(sampler2D(source_texture, source_sampler), vec2(pixel) / 8.0, 0.0) * scale;
    uint index = gl_GlobalInvocationID.y * 8u + gl_GlobalInvocationID.x;
    values[index] = weight[index] * color.r;
    atomicAdd(total, 1u);
    imageStore(painted, pixel, color);
}
@end

@vs flat_vs
in vec3 position;

void main() {
    gl_Position = vec4(position, 1.0);
}
@end

@fs flat_fs
out vec4 frag_color;

void main() {
    frag_color = vec4(1.0);
}
@end

@program scatter scatter_cs
@program flat flat_vs flat_fs
