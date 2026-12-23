// The wind of the scene in the vertex stage, which a surface shader pastes into its `surface_vertex` block with `@include_block haylen_wind3d`: the block of the wind, which `Wind3D` of C++ and `graphics3d.setSceneWind` of Lua write into the parameters of the renderer, takes the binding 1, so the surface keeps the bindings 6 and 7 for blocks of its own. Its functions give the gust and the flutter of a place at a time, so every surface that calls them sways in one wind, in the image, in the shadows and in the motion of the frame before alike.
@block haylen_wind3d
// The direction on the ground with the strength, the meters that the wind moves the top of a plant 1 meter tall. Then the frequency in gusts per second, the length of a gust in meters, the share of the strength that comes and goes with the gusts and the share of the flutter. Then where the gusts stand along and across the wind and where the flutter stands at the zero of the world, with the count of the benders. Last the benders, each the center of a sphere in the world with its radius in meters. A scene without a wind reads zeros, which hold everything still.
layout(binding=1) uniform scene_haylen_wind {
    vec4 wind_direction;
    vec4 wind_settings;
    vec4 wind_phase;
    vec4 wind_benders[16];
};

// The share of its strength that the wind blows with at a place at a time, from 1 less the share of the gusts up to 1. Three waves of other lengths, turned against each other and moving at speeds of their own, roll along the wind, so the gusts come in groups with calms between them and never repeat in step. Each wave turns a multiple of an eighth of a turn for each length of a gust, so the phase keeps its place as the origin of the world moves.
float haylen_wind_gust(vec3 place, float time) {
    float gust_length = max(wind_settings.y, 1e-3);
    float along = dot(place.xz, wind_direction.xz) / gust_length + wind_phase.x;
    float across = dot(place.xz, vec2(-wind_direction.z, wind_direction.x)) / gust_length + wind_phase.y;
    float beat = time * wind_settings.x;
    vec3 waves = sin(6.2831853 * vec3(beat - along + 0.25 * across, 0.587 * beat - 0.625 * along - 0.5 * across + 0.21, 0.331 * beat - 0.375 * along + 0.375 * across + 0.64));
    float gust = smoothstep(-0.7, 0.8, dot(waves, vec3(0.45, 0.33, 0.22)));
    return 1.0 - wind_settings.z * (1.0 - gust);
}

// The flutter of a point at a time, from its share below zero to its share above, whose waves `fine` times as short as those of leaves, a whole number, move the thin strands of fur.
float haylen_wind_flutter(vec3 point, float time, float fine) {
    return sin(time * wind_settings.x * 9.0 + (dot(point, vec3(3.1, 1.7, 2.3)) + wind_phase.z) * fine) * wind_settings.w;
}

int haylen_wind_bender_count() {
    return int(wind_phase.w);
}
@end
