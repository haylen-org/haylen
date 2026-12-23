// A material that only tints its sprite, so a layer of it costs what the textures of its batch cost.
@include haylen/material.glsl

@fs benchmark_layer_fs
@include_block haylen_fragment
layout(binding=1) uniform benchmark_layer_params {
    vec4 tint;
};

void main() {
    haylen_output(haylen_base(uv) * tint);
}
@end

@program benchmark_layer haylen_vs benchmark_layer_fs
