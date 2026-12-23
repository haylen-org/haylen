// The tiles of a board for the sort of the GPU: one program gives each tile a random key and the color of that key, and the other paints the colors of a buffer into an image, row by row.
@block sorting_colors
// The hue of a key from 0 to 1, bright and soft at once.
vec3 color_of(float hue) {
    vec3 wave = abs(fract(vec3(hue) + vec3(0.0, 0.667, 0.333)) * 6.0 - 3.0) - 1.0;
    return mix(vec3(1.0), clamp(wave, 0.0, 1.0), 0.72);
}
@end

@cs sorting_scatter_cs
@include_block sorting_colors
layout(local_size_x=64) in;

layout(binding=0) uniform sorting_params {
    // The number that each shuffle changes.
    ivec4 seed;
};

layout(binding=0) buffer sorting_keys {
    uint keys[];
};

layout(binding=1) buffer sorting_tiles {
    uint tiles[];
};

uint scramble(uint value) {
    uint mixed = (value ^ (value >> 16u)) * 0x45d9f3bu;
    mixed = (mixed ^ (mixed >> 16u)) * 0x45d9f3bu;
    return mixed ^ (mixed >> 16u);
}

void main() {
    uint tile = gl_GlobalInvocationID.x;
    uint key = scramble(tile + uint(seed.x) * 65537u) & 65535u;
    keys[tile] = key;
    // The hue stops before it comes around to the red of the first key.
    uvec3 color = uvec3(color_of(float(key) / 65536.0 * 0.85) * 255.0 + 0.5);
    tiles[tile] = color.r | (color.g << 8u) | (color.b << 16u);
}
@end

@cs sorting_paint_cs
layout(local_size_x=8, local_size_y=8) in;

layout(binding=0) readonly buffer sorting_tiles {
    uint tiles[];
};

layout(binding=0, rgba8) uniform writeonly image2D board;

void main() {
    ivec2 texel = ivec2(gl_GlobalInvocationID.xy);
    uint color = tiles[texel.y * imageSize(board).x + texel.x];
    imageStore(board, texel, vec4(float(color & 255u), float((color >> 8u) & 255u), float((color >> 16u) & 255u), 255.0) / 255.0);
}
@end

@program scatter sorting_scatter_cs
@program paint sorting_paint_cs
