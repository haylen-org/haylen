// A surface shader of the tests that reads the attributes of each instance or copy: the first moves its vertices in meters, the second is its color in linear light, and a place past the last one adds nothing.
@include haylen/3d/surface3d.glsl
@include haylen/3d/attributes3d.glsl

@block surface_vertex
@include_block haylen_attributes3d

void haylen_vertex(inout HaylenVertex v) {
    v.world_position += haylen_instance_attribute(0).xyz + haylen_instance_attribute(8).xyz;
    v.custom0 = haylen_instance_attribute(1);
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.custom0.rgb;
}
@end

@variants surface3d [normal] [uv] [skin] [worldeffects]
@variants surface3d (lit) [normal] [uv] [shadows] [worldeffects]
@variants surface3d (gbuffer) [normal] [uv] [motion]
@variants surface3d (caster) [uv]
