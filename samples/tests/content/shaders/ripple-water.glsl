// Draws a pool from the heights of its water: the tiles of its floor bend with the slope of the surface, the light gathers on the floor under the crests, and the slopes that face the lamp shine.
@include haylen/material.glsl

@fs ripple_water_fs
@include_block haylen_fragment
layout(binding=1) uniform ripple_water_params {
    // The size of the heights in texels, and the count of tiles along each side of the floor.
    vec2 heights_size;
    vec2 tiles;
};
layout(binding=1) uniform texture2D heights;
layout(binding=1) uniform sampler heights_sampler;

float height_at(vec2 point) {
    return texture(sampler2D(heights, heights_sampler), point).r;
}

// The color of the floor at a point: two blues in turn, with a light joint between the tiles.
vec3 floor_color(vec2 point) {
    vec2 place = point * tiles;
    vec2 cell = floor(place);
    vec2 edge = abs(fract(place) - 0.5);
    float joint = smoothstep(0.44, 0.47, max(edge.x, edge.y));
    float turn = mod(cell.x + cell.y, 2.0);
    return mix(mix(vec3(0.10, 0.52, 0.80), vec3(0.14, 0.60, 0.86), turn), vec3(0.46, 0.82, 0.95), joint);
}

void main() {
    vec2 texel = 1.0 / heights_size;
    float middle = height_at(uv);
    float left = height_at(uv - vec2(texel.x, 0.0));
    float right = height_at(uv + vec2(texel.x, 0.0));
    float top = height_at(uv - vec2(0.0, texel.y));
    float bottom = height_at(uv + vec2(0.0, texel.y));
    vec2 slope = vec2(right - left, bottom - top);
    float bend = left + right + top + bottom - 4.0 * middle;

    vec3 tile = floor_color(uv - slope * 0.12);
    float light = clamp(1.0 - bend * 2.2, 0.55, 1.7);
    vec3 normal = normalize(vec3(-slope * 3.0, 1.0));
    float shine = pow(max(dot(normal, normalize(vec3(-0.45, -0.6, 0.9))), 0.0), 60.0);
    haylen_output(vec4(tile * light + vec3(0.9, 0.97, 1.0) * shine * 0.7, 1.0) * color);
}
@end

@program ripple_water haylen_vs ripple_water_fs
