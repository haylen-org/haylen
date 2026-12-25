// A surface shader of an app as a person writes it and then edits it while the app runs, where the edit puts a new uniform before the color, so its block lays the color out at another place.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=6) uniform glow3d_material {
    vec4 glow_color;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = glow_color.rgb;
}
@end

@variants surface3d [uv] [color] [worldeffects]
