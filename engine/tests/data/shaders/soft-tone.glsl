// A tone mapping that takes each channel of light x to 1 - exp(-x times the first of the tone settings of the camera), which the build compiles for the GPU tests and the other tests.
@include haylen/3d/output3d.glsl

@fs soft_fs
@include_block haylen_output3d_fragment

vec3 haylen_tone_map(vec3 light) {
    return 1.0 - exp(-light * tone_settings.x);
}

@include_block haylen_output3d_main
@end

@program soft haylen_output3d_vs soft_fs
