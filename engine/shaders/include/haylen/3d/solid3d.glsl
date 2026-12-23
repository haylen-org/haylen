// The solid of a `procedural3d::DistanceField3D` as `particles3d::GpuSimulation3D` packs it: the samples along each axis, their spacing and the place of the first one, then two distances in each word. A program defines `uint solid_word(int index)`, which reads the words, before it pastes the block in with `@include_block haylen_solid3d`.
@block haylen_solid3d
const int kSolidHeader = 8;

// What `haylen_find_solid` tells of a place away from every surface.
const float kNoSolid = 1.0e30;

float haylen_solid_sample(ivec3 at) {
    int place = (at.z * int(solid_word(1)) + at.y) * int(solid_word(0)) + at.x;
    vec2 pair = unpackHalf2x16(solid_word(kSolidHeader + place / 2));
    return place % 2 == 0 ? pair.x : pair.y;
}

// The direction out of the solid at a place that counts from the place of the field, toward where the blend of the samples around it grows, and the distance to the surface in meters, below zero inside. A place outside the box of the samples, or deeper than their band, has no direction and the distance `kNoSolid`.
vec4 haylen_find_solid(vec3 point) {
    ivec3 samples = ivec3(int(solid_word(0)), int(solid_word(1)), int(solid_word(2)));
    if (samples.x < 2) {
        return vec4(0.0, 0.0, 0.0, kNoSolid);
    }

    vec3 lowest = uintBitsToFloat(uvec3(solid_word(4), solid_word(5), solid_word(6)));
    vec3 inside = (point - lowest) / uintBitsToFloat(solid_word(3));
    if (!all(greaterThanEqual(inside, vec3(0.0))) || !all(lessThanEqual(inside, vec3(samples - 1)))) {
        return vec4(0.0, 0.0, 0.0, kNoSolid);
    }

    ivec3 corner = min(ivec3(inside), samples - 2);
    vec3 share = inside - vec3(corner);
    vec4 near = vec4(haylen_solid_sample(corner), haylen_solid_sample(corner + ivec3(0, 1, 0)), haylen_solid_sample(corner + ivec3(0, 0, 1)), haylen_solid_sample(corner + ivec3(0, 1, 1)));
    vec4 far = vec4(haylen_solid_sample(corner + ivec3(1, 0, 0)), haylen_solid_sample(corner + ivec3(1, 1, 0)), haylen_solid_sample(corner + ivec3(1, 0, 1)), haylen_solid_sample(corner + ivec3(1, 1, 1)));
    vec4 rows = mix(near, far, share.x);
    vec2 layers = mix(rows.xz, rows.yw, share.y);
    vec4 across = far - near;
    vec2 across_layers = mix(across.xz, across.yw, share.y);
    vec2 up = rows.yw - rows.xz;
    vec3 slope = vec3(mix(across_layers.x, across_layers.y, share.z), mix(up.x, up.y, share.z), layers.y - layers.x);
    float steepness = length(slope);
    return steepness > 0.0 ? vec4(slope / steepness, mix(layers.x, layers.y, share.z)) : vec4(0.0, 0.0, 0.0, kNoSolid);
}
@end
