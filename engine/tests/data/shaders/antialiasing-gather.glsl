// An antialiasing material of the tests, which the build compiles for the GPU tests and the other tests. It gathers the frames that its jitter moves: while the view holds still the history takes their plain average, and while it moves the share `feedback` of the history at the place that the motion of the surface came from.
@include haylen/3d/antialiasing3d.glsl

@fs gather_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_motion
@include_block haylen_antialiasing3d_history

layout(binding=3) uniform gather_params {
    float feedback;
};

vec4 haylen_post(HaylenPost p) {
    if (!haylen_antialiasing_has_history()) {
        return p.color;
    }
    float still = haylen_antialiasing_still_frames();
    float share = still > 0.0 ? still / (still + 1.0) : feedback;
    return mix(p.color, haylen_antialiasing_read_history(p.uv - haylen_post_read_motion(p.uv)), share);
}

@include_block haylen_post3d_main
@end

@program gather haylen_post3d_vs gather_fs
