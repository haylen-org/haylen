// A surface of the tests that reads the colors of its mesh while none of its variants takes them, and whose lit variants all read the extensions of the material.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.color.rgb;
}
@end

@variants surface3d [uv] [worldeffects]
@variants surface3d (lit) (extensions) [uv] [worldeffects]
