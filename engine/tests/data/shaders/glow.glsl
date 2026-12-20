// A material that never samples its texture, so its sprite sampler pairs with no texture in any program.
@include haylen/material.glsl

@fs glow_fs
@include_block haylen_fragment
layout(binding=1) uniform glow_params {
    vec4 glow;
};

void main() {
    haylen_output(glow * color);
}
@end

@program glow haylen_vs glow_fs
