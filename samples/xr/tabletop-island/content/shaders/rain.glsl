// The rain under the cloud: drops that fall from it onto the ground wherever it hangs, one after the other, with no work for the scripts. The first texture coordinate is the seed of a drop and the second one runs along it, and the second pair of texture coordinates is its place in the disc of the cloud.
@include haylen/3d/surface3d.glsl
@include library/fields.glsl

@block surface_vertex
@include_block island_spline
@include_block island_ground

layout(binding=7) uniform rain_fall {
    // The place of the cloud with the radius of the rain, and the share of the drops that fall.
    vec4 rain_cloud;
    vec4 rain_strength;
};

void haylen_vertex(inout HaylenVertex v) {
    float seed = v.uv.x;
    vec2 point = rain_cloud.xz + v.uv1 * rain_cloud.w;
    float ground = max(island_ground_at(island_place(point)).x, 0.0);
    float fall = fract(v.time * (1.5 + 0.5 * seed) + seed * 17.0);
    float height = mix(rain_cloud.y, ground, fall);
    float shown = step(seed, rain_strength.x) * step(0.02, rain_cloud.y - ground);
    float along = (v.uv.y - 0.5) * 0.013 * smoothstep(0.0, 0.15, fall);
    vec3 side = v.right * v.object_position.x;
    v.world_position = vec3(point.x, max(height + along, ground), point.y) + side;
    v.world_position = mix(vec3(rain_cloud.x, rain_cloud.y, rain_cloud.z), v.world_position, shown);
    v.world_normal = vec3(0.0, 1.0, 0.0);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(0.62, 0.84, 0.98);
    s.alpha = 0.75;
    s.roughness = 0.4;
}
@end

@variants surface3d (lit) (normal) (uv) [shadows] [worldeffects]
@variants surface3d (stereo) (lit) (normal) (uv) [shadows] [worldeffects]
