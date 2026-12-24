// The air of the city: the haze, which covers what is far with the color of the horizon and thickens with a storm, and the rain that falls far from the eye. The sky takes the rain alone and keeps its own colors.
@include haylen/3d/post3d.glsl

@fs haze_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth

// The light that the rain gives back holds the strength of the storm in its alpha. The three axes turn the camera into the world, and the alphas of the first two hold the angle of the lens and the seconds of the rain.
layout(binding=2) uniform haze_params {
    vec4 color;
    vec4 rain_light;
    vec4 rain_right;
    vec4 rain_up;
    vec4 rain_back;
    float density;
};

const float TURN = 6.2831853;

float rain_hash(vec2 cell) {
    vec2 turned = fract(cell * vec2(0.1031, 0.1137));
    turned += dot(turned, turned.yx + 33.33);
    return fract((turned.x + turned.y) * turned.x);
}

// One sheet of rain, a cylinder around the eye whose columns each let one drop after the other fall. The shape holds the radius, the width of a column, the width of a drop and the height that each drop has for itself, in meters. A drop thinner than a pixel stays a pixel wide and gets fainter, so far rain never flickers.
float rain_sheet(vec3 direction, float reach, float pixel, vec4 shape, float seed) {
    float flatness = length(direction.xz);
    float away = shape.x / max(flatness, 0.05);
    if (away > reach) {
        return 0.0;
    }

    float columns = floor(TURN * shape.x / shape.y + 0.5);
    float height = direction.y * away;
    float across = (atan(direction.x, -direction.z) / TURN + 0.5) * columns + height * 0.09 / shape.y + seed;
    float column = floor(across);
    float pace = rain_hash(vec2(column + 7.0, seed * 35.0 + 3.0));
    float fall = (height + rain_up.a * (15.0 + 5.0 * pace)) / shape.w + pace * 29.0;
    float row = floor(fall);
    if (rain_hash(vec2(column + 31.0, row + seed * 154.0)) > 0.62 * rain_light.a) {
        return 0.0;
    }

    float grain = pixel * shape.x / shape.y;
    float thin = shape.z * 0.5 / shape.y;
    float wide = max(thin, grain * 0.55);
    float middle = 0.25 + 0.5 * rain_hash(vec2(column + 57.0, row + 5.0));
    float line = 1.0 - smoothstep(wide * 0.4, wide + grain * 0.6, abs(across - column - middle));
    float run = fall - row;
    float drop = smoothstep(0.0, 0.12, run) * (1.0 - smoothstep(0.25, 0.62, run));
    return line * drop * min(1.0, thin / wide + 0.25) * smoothstep(0.25, 0.5, flatness);
}

// The share of a pixel that the rain covers in front of what lies `reach` meters away. The point lies on the ray of the pixel in the space of the camera.
float rain_cover(vec3 point, float reach, float pixel) {
    vec3 ray = normalize(point);
    vec3 direction = rain_right.xyz * ray.x + rain_up.xyz * ray.y + rain_back.xyz * ray.z;
    float cover = rain_sheet(direction, reach, pixel, vec4(7.0, 0.3, 0.007, 1.5), 0.0) * 0.55;
    cover += rain_sheet(direction, reach, pixel, vec4(15.0, 0.42, 0.011, 2.1), 0.37) * 0.5;
    cover += rain_sheet(direction, reach, pixel, vec4(32.0, 0.62, 0.02, 3.2), 0.74) * 0.42;
    return min(cover, 1.0);
}

vec4 haylen_post(HaylenPost p) {
    vec3 seen = p.color.rgb;
    bool surface = haylen_post_surface(p.uv);
    float reach = 1.0e6;
    if (surface) {
        reach = length(haylen_post_position(p.uv));
        seen = mix(seen, color.rgb * p.color.a, (1.0 - exp(-density * reach)) * color.a);
    }

    if (rain_light.a > 0.0) {
        vec3 point = haylen_view_point(p.uv * haylen_post_view_size.xy, 1.0, haylen_post_view_size, haylen_post_view_projection, haylen_post_view_offsets);
        float cover = rain_cover(point, reach, rain_right.a / p.size.y);
        seen = mix(seen, rain_light.rgb * p.color.a + seen * 0.6, cover);
    }
    return vec4(seen, p.color.a);
}

@include_block haylen_post3d_main
@end

@program haze haylen_post3d_vs haze_fs
