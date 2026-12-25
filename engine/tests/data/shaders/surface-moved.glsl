// A surface shader that moves the points it shows toward the eye of each pass and writes their depth, which declares `fragdepth` in every variant.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.position = f.world_position - f.ray_direction * 0.1;
}
@end

@variants surface3d [normal] [uv] [color] [worldeffects] (fragdepth)
@variants surface3d (caster) [normal] (fragdepth)
