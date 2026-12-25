// A surface shader of the tests that reads the barycentric coordinates of its mesh in every pass: the corners of each triangle show their coordinates as red, green and blue.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    v.custom0.xyz = v.barycentric;
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.custom0.xyz * f.barycentric;
    s.roughness = 1.0;
}
@end

@variants surface3d (barycentric) [normal] [worldeffects]
@variants surface3d (lit) (barycentric) [normal] [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (barycentric) [normal] [motion]
@variants surface3d (caster) (barycentric)
