// A post material of the tests that multiplies the image by the parameter `wash` of the scene, by the parameter `lens` of the camera and by its own uniform `share`.
@include haylen/3d/post3d.glsl

@fs parameters_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform scene_weather {
    vec4 wash;
};
layout(binding=3) uniform view_lens {
    vec4 lens;
};
layout(binding=4) uniform parameters_params {
    float share;
};

vec4 haylen_post(HaylenPost p) {
    return vec4(p.color.rgb * wash.rgb * lens.rgb * share, p.color.a);
}

@include_block haylen_post3d_main
@end

@program parameters haylen_post3d_vs parameters_fs
