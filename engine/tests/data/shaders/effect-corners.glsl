// An effect material of the tests, which the build compiles for the GPU tests and the other tests. It measures an ambient occlusion with few points: each pixel spreads 8 points over the hemisphere above its surface within `radius` meters by the noise of the library, and the share of them that lies behind what the view sees, times `strength`, darkens the light of the sky there.
@include haylen/3d/effect3d.glsl

@fs corners_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth
@include_block haylen_post3d_normals
@include_block haylen_effect3d_frame

layout(binding=3) uniform corners_params {
    float radius;
    float strength;
};

const int kPoints = 8;

vec4 haylen_post(HaylenPost p) {
    if (!haylen_post_surface(p.uv)) {
        return vec4(1.0);
    }

    vec3 origin = haylen_post_position(p.uv);
    vec3 normal = haylen_effect_turn(haylen_post_normal(p.uv));
    normal = dot(normal, origin) > 0.0 ? -normal : normal;
    float turn = haylen_effect_noise(p, 0.0);
    float rise = haylen_effect_noise(p, 31.0);
    float length = haylen_effect_noise(p, 57.0);
    float hidden = 0.0;
    for (int index = 0; index < kPoints; ++index) {
        // A point of a ball that rests on the surface spreads the directions by the cosine of their angle to the normal.
        float angle = 6.2831853 * fract(turn + float(index) * 0.61803399);
        float height = 1.0 - 2.0 * fract(rise + (float(index) + 0.5) / float(kPoints));
        float across = sqrt(max(1.0 - height * height, 0.0));
        vec3 direction = normalize(normal + 0.99 * vec3(cos(angle) * across, sin(angle) * across, height));
        vec3 point = origin + direction * radius * fract(length + float(index) * 0.75487767);
        vec3 landing = haylen_effect_project(point);
        if (landing.z > 0.5 && haylen_post_surface(landing.xy)) {
            float behind = -point.z - haylen_post_distance(landing.xy);
            hidden += behind > 0.03 * radius && behind < radius ? 1.0 : 0.0;
        }
    }

    return vec4(vec3(clamp(1.0 - strength * hidden / float(kPoints), 0.0, 1.0)), 1.0);
}

@include_block haylen_post3d_main
@end

@program corners haylen_post3d_vs corners_fs
