// A surface shader of the GPU tests whose gray grows with the time of the world and starts over every second, so a view that shows it never holds still.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(0.2 + 0.6 * fract(f.time));
    s.roughness = 1.0;
}
@end

@variants surface3d [normal] [uv] [worldeffects]
@variants surface3d (lit) [normal] [uv] [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) [normal] [uv] [motion]
@variants surface3d (caster)
