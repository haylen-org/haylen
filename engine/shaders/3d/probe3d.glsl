// The programs that fill the layers of half floats of the light that the reflection probes share with the shadows, each drawing one triangle that covers what it writes: `probe3d_level` draws a level of a probe from the reflection cube of its light, folded over an octahedron into a square, and `probe3d_layer` copies a layer into the larger image that takes its place.
@include haylen/screen.glsl

@fs probe3d_level_fs
// The corner of the level in its page and its side, in texels, with the mip level of the cube that it reads, the inverse of the rotation of the light as a quaternion, and the intensity of the light in its first number.
layout(binding=0) uniform probe3d_level_params {
    vec4 level_place;
    vec4 level_turn;
    vec4 level_light;
};

layout(binding=0) uniform textureCube light_cube;
layout(binding=0) uniform sampler light_sampler;

out vec4 frag_light;

// The direction of a place of the square, from 0 to 1 along each side, as `haylen_probe_place` of `haylen/3d/lighting3d.glsl` folds it. A place past an edge of the square comes back mirrored across the middle of that edge, where the octahedron goes on.
vec3 probe3d_direction(vec2 place) {
    vec2 folded = place * 2.0 - 1.0;
    if (abs(folded.x) > 1.0) {
        folded = vec2((folded.x > 0.0 ? 2.0 : -2.0) - folded.x, -folded.y);
    }
    if (abs(folded.y) > 1.0) {
        folded = vec2(-folded.x, (folded.y > 0.0 ? 2.0 : -2.0) - folded.y);
    }

    float height = 1.0 - abs(folded.x) - abs(folded.y);
    vec2 side = vec2(folded.x >= 0.0 ? 1.0 : -1.0, folded.y >= 0.0 ? 1.0 : -1.0);
    vec2 across = height >= 0.0 ? folded : (1.0 - abs(folded.yx)) * side;
    return normalize(vec3(across.x, height, across.y));
}

void main() {
    vec2 place = (gl_FragCoord.xy - level_place.xy - 1.0) / (level_place.z - 2.0);
    vec3 direction = probe3d_direction(place);
    vec3 turned = direction + 2.0 * cross(level_turn.xyz, cross(level_turn.xyz, direction) + level_turn.w * direction);
    frag_light = vec4(textureLod(samplerCube(light_cube, light_sampler), turned, level_place.w).rgb * level_light.x, 1.0);
}
@end

@fs probe3d_layer_fs
// The layer that the copy reads.
layout(binding=0) uniform probe3d_layer_params {
    vec4 layer_settings;
};

layout(binding=0) uniform texture2DArray kept_layers;
layout(binding=0) uniform sampler kept_sampler;

out vec4 frag_value;

void main() {
    frag_value = texelFetch(sampler2DArray(kept_layers, kept_sampler), ivec3(ivec2(gl_FragCoord.xy), int(layer_settings.x + 0.5)), 0);
}
@end

@program probe3d_level screen_vs probe3d_level_fs
@program probe3d_layer screen_vs probe3d_layer_fs
