// A surface shader of the tests with every hook of the surface contract: its vertices move along x by the first number of `test_push` in meters, its coverage hook cuts the points whose first texture coordinate passes one half, and its light hook gives each light its color times its attenuation times the base color `test_tint`, whatever the angle the light comes from, as a flat cartoon light does.
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The meters that every vertex moves along x.
layout(binding=1) uniform test_vertex {
    vec4 test_push;
};

void haylen_vertex(inout HaylenVertex v) {
    v.world_position.x += test_push.x;
}
@end

@block surface_fragment
// The base color in linear light.
layout(binding=6) uniform test_material {
    vec4 test_tint;
};

float haylen_coverage(HaylenFragment f) {
    return f.uv.x < 0.5 ? 1.0 : 0.0;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = test_tint.rgb;
    s.roughness = 1.0;
}

vec3 haylen_light(HaylenFragment f, HaylenSurface s, HaylenLight light) {
    return s.base_color * light.color * light.attenuation;
}
@end

@variants surface3d (coverage) [normal] [uv] [worldeffects]
@variants surface3d (lit) (lighting) (coverage) [normal] [uv] [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (coverage) [normal] [uv] [motion]
@variants surface3d (caster) (coverage) [uv]
