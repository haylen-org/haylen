// A post material of the tests, which the build compiles for the GPU tests and the other tests: it darkens every other row of pixels by `strength`, multiplies the image by `tint` and by its texture `pattern`, and keeps the alpha of the image.
@include haylen/3d/post3d.glsl

@fs scanlines_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform scanlines_params {
    vec4 tint;
    float strength;
};
layout(binding=5) uniform texture2D pattern;
layout(binding=5) uniform sampler pattern_sampler;

vec4 haylen_post(HaylenPost p) {
    float row = mod(floor(p.pixel.y), 2.0);
    float shade = 1.0 - strength * row;
    vec3 patterned = texture(sampler2D(pattern, pattern_sampler), p.uv).rgb;
    return vec4(p.color.rgb * tint.rgb * patterned * shade, p.color.a);
}

@include_block haylen_post3d_main
@end

@program scanlines haylen_post3d_vs scanlines_fs
