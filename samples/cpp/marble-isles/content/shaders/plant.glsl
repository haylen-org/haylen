// The trees, the bushes and the grass, which sway in the wind that blows over the islands. A copy sways by its height over the ground, and each one takes a tone of its own from its place.
@include haylen/3d/surface3d.glsl

@block surface_vertex
layout(binding=6) uniform plant_wind {
    // How far a point one meter over the ground sways, how fast, and how much the share of the height counts.
    vec4 plant_sway;
};

void haylen_vertex(inout HaylenVertex v) {
    vec3 root = v.model[3].xyz;
    float height = max(v.world_position.y - root.y, 0.0);
    float gust = sin(v.time * plant_sway.y + root.x * 0.45 + root.z * 0.30) + 0.4 * sin(v.time * plant_sway.y * 2.3 + root.x * 1.9);
    v.world_position.xz += vec2(0.9, 0.43) * gust * plant_sway.x * pow(height, plant_sway.z);
    v.custom0.x = fract(root.x * 1.37 + root.z * 2.71);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.color.rgb * (0.90 + 0.18 * f.custom0.x);
    s.roughness = 0.88;
}
@end

@variants surface3d (lit) (normal) (color) [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (normal) (color) [motion]
@variants surface3d (caster) (color)
