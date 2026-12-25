// A surface shader of the tests whose blocks read the parameters of the scene and of the camera: its vertices move by `test_shift` in meters, its color is `test_paint` in linear light, and the points within the radius of `test_reveal` show the light of their steps instead, `test_steps` times the sum of the rings.
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The meters that every vertex moves.
layout(binding=1) uniform scene_ground {
    vec3 test_shift;
};

void haylen_vertex(inout HaylenVertex v) {
    v.world_position += test_shift;
}
@end

@block surface_fragment
// The color of every surface of the scene in linear light.
layout(binding=6) uniform scene_look {
    vec3 test_paint;
};

// The center and the radius of what a camera reveals, with the numbers of its light.
layout(binding=7) uniform view_reveal {
    vec4 test_reveal;
    vec2 test_rings[2];
    int test_steps;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    bool revealed = distance(f.world_position, test_reveal.xyz) < test_reveal.w;
    vec2 rings = test_rings[0] + test_rings[1];
    s.base_color = revealed ? vec3(rings, 0.0) * float(test_steps) : test_paint;
}
@end

@variants surface3d [normal] [uv] [worldeffects]
@variants surface3d (lit) [normal] [uv] [shadows] [worldeffects]
@variants surface3d (gbuffer) [normal] [uv] [motion]
@variants surface3d (caster) [uv]
