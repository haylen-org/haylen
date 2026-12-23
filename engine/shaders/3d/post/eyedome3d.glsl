// The eye-dome lighting of a 3D view, which darkens a pixel by how far its surface lies behind the eight pixels around it, so the shape of a cloud of points shows without normals.
@include haylen/3d/post3d.glsl

@fs eyedome3d_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth

// The strength of the shade and the distance of the pixels around in points.
layout(binding=2) uniform eyedome3d_params {
    vec4 shape;
};

vec4 haylen_post(HaylenPost p) {
    if (!haylen_post_surface(p.uv)) {
        return p.color;
    }

    // A step counts by the logarithm of the distance, so it darkens as much from near as from far, and a pixel beside a farther surface or the sky keeps its light.
    float center = log2(haylen_post_distance(p.uv));
    vec2 reach = max(shape.y * haylen_post_points(), 1.0) * haylen_post_size.zw;
    const vec2 directions[8] = vec2[8](vec2(1.0, 0.0), vec2(0.7071, 0.7071), vec2(0.0, 1.0), vec2(-0.7071, 0.7071), vec2(-1.0, 0.0), vec2(-0.7071, -0.7071), vec2(0.0, -1.0), vec2(0.7071, -0.7071));
    float behind = 0.0;
    for (int index = 0; index < 8; ++index) {
        vec2 place = p.uv + directions[index] * reach;
        if (haylen_post_surface(place)) {
            behind += max(center - log2(haylen_post_distance(place)), 0.0);
        }
    }

    // The factor turns a surface that lies one hundredth of its distance behind one of the pixels around it to about six tenths of its light.
    return vec4(p.color.rgb * exp(-behind * 37.5 * shape.x), p.color.a);
}

@include_block haylen_post3d_main
@end

@program eyedome3d haylen_post3d_vs eyedome3d_fs
