// A surface shader of the GPU tests on the surface contract of the engine: its vertices move along x by the first number of `test_push` in meters, and its color is `test_tint` times its texture in linear light, whose alpha a masked material cuts by.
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
// The color in linear light that multiplies the texture.
layout(binding=6) uniform test_material {
    vec4 test_tint;
};

layout(binding=0) uniform texture2D test_texture;
layout(binding=0) uniform sampler test_sampler;

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec4 color = test_tint * texture(sampler2D(test_texture, test_sampler), f.uv);
    s.base_color = color.rgb;
    s.alpha = color.a;
    s.roughness = 1.0;
}
@end

@variants surface3d [normal] [uv] [mask] [worldeffects]
@variants surface3d (lit) [normal] [uv] [mask] [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) [normal] [uv] [mask] [motion]
@variants surface3d (caster) [uv] [mask]
