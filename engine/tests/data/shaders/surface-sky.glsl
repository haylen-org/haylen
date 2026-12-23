// A sky of the tests on the sky dome contract, whose color rises from the horizon to the zenith and whose variants draw no depth alone.
@include haylen/3d/skydome3d.glsl

@block surface_vertex
@include_block haylen_skydome3d_vertex

void haylen_vertex(inout HaylenVertex v) {
    haylen_skydome(v);
}
@end

@block surface_fragment
@include_block haylen_skydome3d_fragment

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = mix(vec3(0.6, 0.8, 1.0), vec3(0.1, 0.3, 0.8), max(haylen_sky_direction(f).y, 0.0));
}
@end
