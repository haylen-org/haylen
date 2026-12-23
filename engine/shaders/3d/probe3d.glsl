// The programs that fill the layers of half floats of the light that the reflection probes and the grids of light probes share with the shadows, each drawing one triangle that covers what it writes: `probe3d_level` draws a level of a probe from the reflection cube of its light, folded over an octahedron into a square, `probe3d_gather` turns the faces of a capture into a texel of a light probe, `probe3d_copy` copies the texels of baked light probes, and `probe3d_layer` copies a layer into the larger image that takes its place.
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

@fs probe3d_gather_fs
// The inverse of the rotation of the grid as a quaternion, and the texel of the probe, from 0 to 6, with the count of the lookups along a side of a face.
layout(binding=0) uniform probe3d_gather_params {
    vec4 gather_turn;
    vec4 gather_settings;
};

layout(binding=0) uniform texture2D face_right;
layout(binding=1) uniform texture2D face_left;
layout(binding=2) uniform texture2D face_up;
layout(binding=3) uniform texture2D face_down;
layout(binding=4) uniform texture2D face_back;
layout(binding=5) uniform texture2D face_front;
layout(binding=0) uniform sampler face_sampler;

out vec4 frag_light;

// The largest light that a half float holds.
const float kLargestLight = 65504.0;

// The nine spherical harmonics along a direction, each times the scale that turns the light into the illuminance of a surface, in the order of `LightHarmonics3D`.
void probe3d_harmonics(vec3 d, out float harmonics[9]) {
    harmonics[0] = 0.282095 * 3.14159265;
    harmonics[1] = 0.488603 * 2.09439510 * d.y;
    harmonics[2] = 0.488603 * 2.09439510 * d.z;
    harmonics[3] = 0.488603 * 2.09439510 * d.x;
    harmonics[4] = 1.092548 * 0.78539816 * d.x * d.y;
    harmonics[5] = 1.092548 * 0.78539816 * d.y * d.z;
    harmonics[6] = 0.315392 * 0.78539816 * (3.0 * d.z * d.z - 1.0);
    harmonics[7] = 1.092548 * 0.78539816 * d.x * d.z;
    harmonics[8] = 0.546274 * 0.78539816 * (d.x * d.x - d.y * d.y);
}

// The light of a texel of the faces along the direction from the probe through it, for each texel of the probe: the harmonic of its place in its color, and in its alpha a channel of the eighth harmonic for the first three, a channel of the ninth for the next three and the weight of the probe for the last one.
vec4 probe3d_share(int texel, vec3 light, vec3 direction, float inverse_square, float samples) {
    vec3 unit = direction * sqrt(inverse_square);
    vec3 turned = unit + 2.0 * cross(gather_turn.xyz, cross(gather_turn.xyz, unit) + gather_turn.w * unit);
    float harmonics[9];
    probe3d_harmonics(turned, harmonics);
    float solid_angle = 4.0 * inverse_square * sqrt(inverse_square) / (samples * samples);
    vec3 held = min(light, vec3(kLargestLight)) * solid_angle;
    float extra = texel == 6 ? 0.0 : held[texel % 3] * harmonics[texel < 3 ? 7 : 8];
    return vec4(held * harmonics[texel], extra);
}

// Each face is the image of a camera that looks along an axis of the world, with its right across and its up toward the first row.
void main() {
    int texel = int(gather_settings.x + 0.5);
    int samples = int(gather_settings.y + 0.5);
    vec4 sum = vec4(0.0);
    for (int row = 0; row < samples; ++row) {
        for (int column = 0; column < samples; ++column) {
            vec2 place = (vec2(float(column), float(row)) + 0.5) / float(samples);
            vec2 side = place * 2.0 - 1.0;
            float inverse_square = 1.0 / (1.0 + dot(side, side));
            sum += probe3d_share(texel, textureLod(sampler2D(face_right, face_sampler), place, 0.0).rgb, vec3(1.0, -side.y, side.x), inverse_square, float(samples));
            sum += probe3d_share(texel, textureLod(sampler2D(face_left, face_sampler), place, 0.0).rgb, vec3(-1.0, -side.y, -side.x), inverse_square, float(samples));
            sum += probe3d_share(texel, textureLod(sampler2D(face_up, face_sampler), place, 0.0).rgb, vec3(-side.x, 1.0, side.y), inverse_square, float(samples));
            sum += probe3d_share(texel, textureLod(sampler2D(face_down, face_sampler), place, 0.0).rgb, vec3(-side.x, -1.0, -side.y), inverse_square, float(samples));
            sum += probe3d_share(texel, textureLod(sampler2D(face_back, face_sampler), place, 0.0).rgb, vec3(-side.x, -side.y, 1.0), inverse_square, float(samples));
            sum += probe3d_share(texel, textureLod(sampler2D(face_front, face_sampler), place, 0.0).rgb, vec3(side.x, -side.y, -1.0), inverse_square, float(samples));
        }
    }
    sum = clamp(sum, vec4(-kLargestLight), vec4(kLargestLight));
    frag_light = vec4(sum.rgb, texel == 6 ? 1.0 : sum.a);
}
@end

@fs probe3d_copy_fs
// The corner of the block that the copy fills, in texels.
layout(binding=0) uniform probe3d_copy_params {
    vec4 copy_corner;
};

@sample_type baked_probes unfilterable_float
layout(binding=0) uniform texture2D baked_probes;
@sampler_type baked_sampler nonfiltering
layout(binding=0) uniform sampler baked_sampler;

out vec4 frag_light;

void main() {
    vec4 light = texelFetch(sampler2D(baked_probes, baked_sampler), ivec2(gl_FragCoord.xy - copy_corner.xy), 0);
    frag_light = clamp(light, vec4(-65504.0), vec4(65504.0));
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
@program probe3d_gather screen_vs probe3d_gather_fs
@program probe3d_copy screen_vs probe3d_copy_fs
@program probe3d_layer screen_vs probe3d_layer_fs
