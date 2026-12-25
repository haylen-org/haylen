// A surface shader of the GPU tests that shows what the hooks of the surface contract read of the scene behind them: soft surfaces the normal of the surface behind along x and z, from 0 to 1, and its distance in tens of meters, and transmissive ones the light of the view mirrored from left to right.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(0.0);
    s.roughness = 1.0;
#ifdef HAYLEN_SOFT
    vec3 behind = haylen_scene_normal() * 0.5 + 0.5;
    s.base_color = vec3(behind.x, behind.z, haylen_scene_distance() * 0.1);
#endif
#ifdef HAYLEN_TRANSMISSION
    vec2 place = haylen_scene_place();
    s.emission = haylen_scene_color(vec2(1.0 - place.x, place.y));
#endif
}
@end

@variants surface3d [normal] [uv] [soft] [worldeffects]
@variants surface3d (lit) (normal) [uv] (shadows) (occlusion) (transmission) [worldeffects]
@variants surface3d (gbuffer) [normal] [uv] [motion]
@variants surface3d (caster) [uv]
