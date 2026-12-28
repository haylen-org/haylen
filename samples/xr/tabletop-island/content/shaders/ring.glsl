// The ring that follows a hand over the land and shows where it acts: a flat band draped over the ground and the water, whose dashes turn slowly.
@include haylen/3d/surface3d.glsl
@include library/fields.glsl

@block surface_vertex
@include_block island_spline
@include_block island_ground

layout(binding=7) uniform ring_shape {
    // The middle of the ring with its radius, and how far it floats over the ground.
    vec4 ring_place;
    vec4 ring_float;
};

void haylen_vertex(inout HaylenVertex v) {
    vec2 point = ring_place.xz + v.object_position.xz * ring_place.w;
    float ground = max(island_ground_at(island_place(point)).x, 0.0);
    v.world_position = vec3(point.x, ground + ring_float.x, point.y);
    v.world_normal = vec3(0.0, 1.0, 0.0);
}
@end

@block surface_fragment
layout(binding=6) uniform ring_look {
    vec4 ring_color;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float dash = abs(fract(f.uv.x * 18.0 + f.time * 0.35) - 0.5) * 2.0;
    s.base_color = ring_color.rgb;
    s.alpha = ring_color.a * smoothstep(0.24, 0.34, dash);
}
@end

@variants surface3d (normal) (uv) [worldeffects]
@variants surface3d (stereo) (normal) (uv) [worldeffects]
