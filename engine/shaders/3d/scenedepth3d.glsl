// The depth of a 3D view as the distances along its camera that `graphics3d::SceneDepth3D` holds for what the GPU simulates, in one channel of floats, with 0 where no surface drew. A view of two eyes that draws both at once keeps its depth in two layers, whose first one, the first eye, the variant `layer` reads.
@include haylen/screen.glsl
@include haylen/3d/view3d.glsl

@feature layer HAYLEN_LAYER
@variants scenedepth3d [layer]

@fs scenedepth3d_fs
// The depth that the depth image holds where no surface drew, and the numbers of the view that turn a depth into a distance.
layout(binding=0) uniform scenedepth3d_params {
    vec4 empty;
    vec4 view_size;
    vec4 view_projection;
    vec4 view_offsets;
    vec4 view_depth;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
#ifdef HAYLEN_LAYER
layout(binding=0) uniform texture2DArray depth_image;
#else
layout(binding=0) uniform texture2D depth_image;
#endif
layout(binding=0) uniform sampler depth_sampler;

out vec4 frag_color;

@include_block haylen_view3d

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
#ifdef HAYLEN_LAYER
    float depth = texelFetch(sampler2DArray(depth_image, depth_sampler), ivec3(pixel, 0), 0).r;
#else
    float depth = texelFetch(sampler2D(depth_image, depth_sampler), pixel, 0).r;
#endif
    frag_color = vec4(depth == empty.x ? 0.0 : haylen_view_distance(depth, view_size, view_offsets, view_depth), 0.0, 0.0, 1.0);
}
@end

@program scenedepth3d screen_vs scenedepth3d_fs
