// The light of the grids of light probes at the lens of a view, one pixel that the effects of the view which color its air or its water read: the illuminance of a surface that faces up, with the share that the grids leave to the light of the sky.
@feature stereo HAYLEN_STEREO
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/draw3d.glsl
@include haylen/3d/lighting3d.glsl

@fs eyelight3d_fs
// The point of the world at the middle of the near plane of the view.
layout(binding=0) uniform eyelight3d_params {
    vec4 lens;
};

@include_block haylen_gamut3d
@include_block haylen_view_lights3d
@include_block haylen_cluster_words3d
@include_block haylen_light_records3d

layout(binding=7) uniform texture2DArray haylen_light_layers;
layout(binding=9) uniform sampler haylen_linear_sampler;

// A grid without light yet holds no layer, and every other one reaches the lens.
bool haylen_layers_reach(vec2 layers) {
    return layers.x + layers.y > 0.5;
}

@include_block haylen_light_grids3d

out vec4 frag_color;

// The cluster at the middle of the image in the first slice of depth, of the 16 columns and 9 rows of a slice.
const int kLensCluster = 4 * 16 + 8;

void main() {
    vec3 above;
    vec3 below;
    float left = haylen_grid_light(kLensCluster, lens.xyz, vec3(0.0), vec3(0.0, 1.0, 0.0), above, below);
    frag_color = vec4(above, left);
}
@end

@program eyelight3d screen_vs eyelight3d_fs
