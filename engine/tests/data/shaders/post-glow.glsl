// A post material of the tests in two passes, which the build compiles for the GPU tests and the other tests. The pass with the feature `bright` keeps the light of the image above `threshold` on an image of a smaller size, and the last pass adds that light, times `strength`, to the image of the view where a surface drew that faces along positive z, toward a camera that looks along negative z, so the glow reads the depth and the normals of the view.
@include haylen/3d/post3d.glsl

@feature bright POST_GLOW_BRIGHT
@variants glow [bright] [stereo]

@fs glow_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth
@include_block haylen_post3d_normals

layout(binding=2) uniform glow_params {
    float threshold;
    float strength;
};

vec4 haylen_post(HaylenPost p) {
#ifdef POST_GLOW_BRIGHT
    return vec4(max(p.color.rgb - vec3(threshold), vec3(0.0)), 0.0);
#else
    vec4 view = haylen_post_read_light(p.uv);
    float facing = haylen_post_surface(p.uv) ? max(haylen_post_normal(p.uv).z, 0.0) : 0.0;
    return vec4(view.rgb + p.color.rgb * strength * facing, view.a);
#endif
}

@include_block haylen_post3d_main
@end

@program glow haylen_post3d_vs glow_fs
