// A material whose shader reads the samples of a multisampled texture, which no material binds.
@include haylen/material.glsl

@fs samples_fs
@include_block haylen_fragment
@sampler_type samples_sampler nonfiltering
layout(binding=1) uniform texture2DMS view_samples;
layout(binding=1) uniform sampler samples_sampler;

void main() {
    haylen_output(texelFetch(sampler2DMS(view_samples, samples_sampler), ivec2(gl_FragCoord.xy), 0) * color);
}
@end

@program samples haylen_vs samples_fs
