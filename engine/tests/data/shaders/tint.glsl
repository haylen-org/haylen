// A material with uniform blocks of every kind of member, floats and integers in blocks of their own, a texture of its own, and properties that describe some of them for inspectors.
@include haylen/material.glsl

@fs tint_fs
@include_block haylen_fragment
@property tint color group="Tint look"
@property strength range=0,2.5 unit=x group="Tint look"
@property steps options=one,two,three
@property mask_texture group=Masks
layout(binding=1) uniform tint_params {
    vec4 tint;
    float strength;
    vec2 offset;
    mat4 transform;
    vec4 palette[3];
};
layout(binding=2) uniform tint_extra {
    vec3 glow;
    float weights[3];
};
layout(binding=3) uniform tint_counts {
    int steps;
};
layout(binding=1) uniform texture2D mask_texture;
layout(binding=1) uniform sampler mask_sampler;

void main() {
    vec4 base = haylen_base(uv + offset);
    float mask = texture(sampler2D(mask_texture, mask_sampler), uv).r;
    vec4 moved = transform * vec4(base.rgb, 1.0);
    haylen_output(vec4(mix(base.rgb, moved.rgb * tint.rgb + glow * weights[steps] + palette[steps].rgb, strength * mask), base.a));
}
@end

@program tint haylen_vs tint_fs
