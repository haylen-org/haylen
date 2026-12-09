// A material that shows the depth that a render target keeps as gray, the way an effect of an app reads the depth of the 3D views that drew into the target.
@include haylen/material.glsl

@fs depth_fs
@include_block haylen_fragment
@sample_type scene_depth depth
@sampler_type scene_sampler nonfiltering
layout(binding=1) uniform texture2D scene_depth;
layout(binding=1) uniform sampler scene_sampler;

void main() {
    float depth = texture(sampler2D(scene_depth, scene_sampler), uv).r;
    haylen_output(vec4(depth, depth, depth, 1.0));
}
@end

@program depth haylen_vs depth_fs
