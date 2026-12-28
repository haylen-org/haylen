// The animals: the texture coordinates of their models tell how each vertex swings to the front, at which share of a step, how far it lifts and how far it goes to the side, and each copy carries where it is in its step and how far its limbs go.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    vec4 pace = v.custom_data;
    float turn = sin(6.2831853 * (pace.x + v.uv.y)) * pace.y;
    float hang = pace.z;
    vec3 move = vec3(v.uv1.y * turn, v.uv1.x * (turn + hang), v.uv.x * turn);
    v.world_position += mat3(v.model) * move;
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.color.rgb;
    s.roughness = 0.8;
}
@end

@variants surface3d (lit) (normal) (uv) (color) [shadows] [worldeffects]
@variants surface3d (caster) (uv) (color)
@variants surface3d (stereo) (lit) (normal) (uv) (color) [shadows] [worldeffects]
@variants surface3d (stereo) (caster) (uv) (color)
