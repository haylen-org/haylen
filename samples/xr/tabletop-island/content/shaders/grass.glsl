// The meadow: thousands of tufts that stand still in their places and grow by themselves where the soil under them turned green, so the scripts never touch them again.
@include haylen/3d/surface3d.glsl
@include library/fields.glsl

@block surface_vertex
@include_block island_spline
@include_block island_ground
@include_block island_soil

void haylen_vertex(inout HaylenVertex v) {
    vec3 root = v.model[3].xyz;
    IslandPlace place = island_place(root.xz);
    vec3 soil = island_soil_at(place);
    vec3 ground = island_ground_at(place);
    float seed = v.custom_data.x;
    float grown = smoothstep(0.42 + 0.34 * seed, 0.66 + 0.34 * seed, soil.x) * (1.0 - smoothstep(0.1, 0.3, soil.z));
    vec3 reach = (v.world_position - root) * grown;
    float share = clamp(v.object_position.y / 0.011, 0.0, 1.0);
    float gust = sin(v.time * 2.0 + root.x * 27.0 + root.z * 19.0) + 0.4 * sin(v.time * 5.1 + seed * 6.28);
    v.world_position = vec3(root.x, ground.x - 0.0006, root.z) + reach;
    v.world_position.xz += vec2(0.9, 0.42) * gust * share * share * grown * 0.0011;

    // The blades take the light of the ground under them, so a meadow shades as one soft surface.
    v.world_normal = normalize(vec3(-ground.y, 1.0, -ground.z));
    v.custom0 = vec4(soil.y, seed, share, 0.0);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float lush = smoothstep(0.55, 0.95, f.custom0.x);
    vec3 straw = vec3(0.66, 0.62, 0.20);
    s.base_color = mix(mix(f.color.rgb, straw, 0.35), f.color.rgb, lush) * (0.88 + 0.24 * fract(f.custom0.y * 5.7));
    s.roughness = 0.95;
}
@end

@variants surface3d (lit) (normal) (uv) (color) [shadows] [worldeffects]
@variants surface3d (stereo) (lit) (normal) (uv) (color) [shadows] [worldeffects]
