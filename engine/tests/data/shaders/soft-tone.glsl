// A tone mapping that takes each channel of light x to 1 - exp(-x times the first of the tone settings of the camera), which the GPU tests embed and the other tests compile through `haylen app shaders`.
@include haylen/output3d.glsl

@fs soft_fs
@include_block haylen_output3d_fragment

vec3 haylen_tone_map(vec3 light) {
    return 1.0 - exp(-light * tone_settings.x);
}

@include_block haylen_output3d_main
@end

@program soft haylen_output3d_vs soft_fs
