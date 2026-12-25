// A surface shader of the GPU tests that covers only the points that the camera sees from no side along x, so a camera of parallel rays that looks across x sees it whole wherever it lies.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
float haylen_coverage(HaylenFragment f) {
    return abs(f.view_direction.x) < 0.1 ? 1.0 : 0.0;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = vec3(1.0, 0.0, 0.0);
}
@end

@variants surface3d (coverage) [normal] [worldeffects]
@variants surface3d (gbuffer) (coverage) [normal] [motion]
@variants surface3d (caster) (coverage) [normal]
