// The ambient occlusion of 3D views, which reads the thin G-buffer of a view. The program `occlusion3d_halves`, compiled with `HAYLEN_HALVES`, copies the depth and the normal of the first of every four pixels into images of half the size, which the other programs read, so their many lookups stay close together in the memory of the GPU. The program `occlusion3d` measures at half the size of the view how much of the hemisphere above each surface the surfaces around it hide by points spread through the hemisphere, `occlusion3d_horizons`, compiled with `HAYLEN_HORIZONS`, measures it by the horizons that the surfaces around it raise along slices of the hemisphere, which gives the share of the cosine-weighted sky that each surface sees. The program `occlusion3d_blur`, compiled with `HAYLEN_BLUR`, blurs that image at its own size over the 16 turns that the samples of neighbor pixels take, and `occlusion3d_upsample`, compiled with `HAYLEN_UPSAMPLE`, brings it to the size of the view in the red channel of the occlusion image. Both stay on the surfaces of one depth, so the occlusion of one surface never bleeds onto another. Every program also compiles with `stereo` for a view of two eyes, which draws both eyes at once into the layers of its images, each eye through its own numbers and turn. Every lookup stays inside its image.
@feature halves HAYLEN_HALVES
@feature horizons HAYLEN_HORIZONS
@feature blur HAYLEN_BLUR
@feature upsample HAYLEN_UPSAMPLE
@include haylen/3d/stereo3d.glsl
@include haylen/3d/view3d.glsl

@fs occlusion3d_fs
@include_block haylen_stereo3d

// The numbers of the view that place its pixels in the space of its camera, the rows of the turn of the world into the space of the camera, and the settings: the radius in meters, the intensity, the bias as a share of the radius and the depth that the depth image holds where no surface drew, then the size of the image of half the size in pixels with the most pixels of the view that the radius of the horizons covers and the most that a point of the hemisphere lands away from its pixel, 0 for no bound, and the frame that moves the turns of the horizons on, which changes every frame while a denoiser gathers their samples, with the offset of the pixels of the image of half the size from their place in the whole image that the view draws a part of. A view of two eyes holds the numbers and the rows of the turn of each eye in arrays of two, which the names of one view read for the eye of the pixel.
layout(binding=0) uniform haylen_occlusion3d_params {
#ifdef HAYLEN_STEREO
    vec4 eye_size[2];
    vec4 eye_projection[2];
    vec4 eye_offsets[2];
    vec4 eye_depth[2];
    vec4 eye_x[2];
    vec4 eye_y[2];
    vec4 eye_z[2];
#else
    vec4 view_size;
    vec4 view_projection;
    vec4 view_offsets;
    vec4 view_depth;
    vec4 view_x;
    vec4 view_y;
    vec4 view_z;
#endif
    vec4 settings;
    vec4 half_size;
    vec4 noise;
};

#ifdef HAYLEN_STEREO
#define view_size eye_size[haylen_eye]
#define view_projection eye_projection[haylen_eye]
#define view_offsets eye_offsets[haylen_eye]
#define view_depth eye_depth[haylen_eye]
#define view_x eye_x[haylen_eye]
#define view_y eye_y[haylen_eye]
#define view_z eye_z[haylen_eye]
#endif

@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture depth_image;
layout(binding=0) uniform sampler depth_sampler;
#if defined(HAYLEN_BLUR) || defined(HAYLEN_UPSAMPLE)
@sampler_type half_sampler nonfiltering
layout(binding=2) uniform haylen_layer_texture half_occlusion;
layout(binding=2) uniform sampler half_sampler;
#ifdef HAYLEN_UPSAMPLE
@sample_type half_depth depth
layout(binding=1) uniform haylen_layer_texture half_depth;
#endif
#else
@sampler_type normals_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture normals_image;
layout(binding=1) uniform sampler normals_sampler;
#endif

out vec4 frag_color;

@include_block haylen_view3d

// The samples that each pixel of half the size takes in the hemisphere above its surface.
const int kSamples = 12;

// The last share of the radius over which a surface hides less and less, so a surface past the radius hides nothing.
const float kFadeShare = 0.615;

// How much more of the sky a surface hides than the samples add up, by a case with a known answer: a wall hides half of the sky of the floor at its foot, where the samples, each of which finds one height of the wall instead of its highest, add up to 0.28.
const float kHiddenScale = 1.8;

// The golden angle in radians, which spreads the samples around the normal evenly.
const float kGoldenAngle = 2.39996323;

float read_depth(ivec2 texel) {
    return texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(texel), 0).r;
}

// The pixel of the view that a texel of half the size holds: the first of the four it covers.
ivec2 source_texel(ivec2 half_texel) {
    return min(half_texel * 2, ivec2(view_size.xy) - 1);
}

// The texel of half the size that holds a place of the view, held inside the image.
ivec2 half_texel_at(vec2 place) {
    return clamp(ivec2(place) / 2, ivec2(0), ivec2(half_size.xy) - 1);
}

// The place of a pixel among the 16 of its square of 4 by 4, laid out as an ordered dither, so any square of 4 by 4 pixels holds each number from 0 to 15 once.
int turn_order(vec2 place) {
    ivec2 cell = ivec2(place) & 3;
    int crossed = cell.x ^ cell.y;
    return ((crossed & 1) << 3) | ((cell.y & 1) << 2) | (crossed & 2) | ((cell.y & 2) >> 1);
}

#ifdef HAYLEN_HALVES
void main() {
    ivec2 texel = source_texel(ivec2(gl_FragCoord.xy));
    frag_color = texelFetch(haylen_layer_sampler(normals_image, normals_sampler), haylen_layer_texel(texel), 0);
    gl_FragDepth = read_depth(texel);
}
#elif defined(HAYLEN_BLUR)
// Each pixel takes the square of 4 by 4 pixels around its middle, whose border shares the pixels it cuts, so each of the 16 turns of the samples weighs the same and their pattern cancels in one frame. A pixel weighs less the farther its surface lies from the surface of the middle, so the blur stops at the edges of surfaces.
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = read_depth(pixel);
    if (depth == settings.w) {
        frag_color = vec4(1.0);
        return;
    }

    float distance = haylen_view_distance(depth, view_size, view_offsets, view_depth);
    ivec2 last = ivec2(half_size.xy) - 1;
    float sum = 0.0;
    float weights = 0.0;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            ivec2 tap = clamp(pixel + ivec2(x, y), ivec2(0), last);
            float tap_depth = read_depth(tap);
            if (tap_depth != settings.w) {
                float tap_distance = haylen_view_distance(tap_depth, view_size, view_offsets, view_depth);
                float inside = (abs(x) == 2 ? 0.5 : 1.0) * (abs(y) == 2 ? 0.5 : 1.0);
                float weight = inside * exp(-abs(tap_distance - distance) / (0.05 * distance)) + 1e-5;
                sum += texelFetch(haylen_layer_sampler(half_occlusion, half_sampler), haylen_layer_texel(tap), 0).r * weight;
                weights += weight;
            }
        }
    }

    frag_color = vec4(sum / weights);
}
#elif defined(HAYLEN_UPSAMPLE)
// Each pixel of the view blends the four pixels of half the size around it by how near they lie and by how near their depth lies to its own.
void main() {
    float depth = read_depth(ivec2(gl_FragCoord.xy));
    if (depth == settings.w) {
        frag_color = vec4(1.0);
        return;
    }

    // A texel of half the size holds the surface at the middle of the first of its four pixels.
    float distance = haylen_view_distance(depth, view_size, view_offsets, view_depth);
    vec2 center = (gl_FragCoord.xy - 0.5) * 0.5;
    ivec2 base = ivec2(floor(center));
    vec2 share = center - vec2(base);
    ivec2 last = ivec2(half_size.xy) - 1;
    float sum = 0.0;
    float weights = 0.0;
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 2; ++x) {
            ivec2 tap = min(base + ivec2(x, y), last);
            float tap_depth = texelFetch(haylen_layer_sampler(half_depth, half_sampler), haylen_layer_texel(tap), 0).r;
            if (tap_depth != settings.w) {
                float tap_distance = haylen_view_distance(tap_depth, view_size, view_offsets, view_depth);
                float near = (x == 0 ? 1.0 - share.x : share.x) * (y == 0 ? 1.0 - share.y : share.y);
                float weight = near * exp(-abs(tap_distance - distance) / (0.05 * distance)) + 1e-5;
                sum += texelFetch(haylen_layer_sampler(half_occlusion, half_sampler), haylen_layer_texel(tap), 0).r * weight;
                weights += weight;
            }
        }
    }

    frag_color = vec4(weights > 0.0 ? sum / weights : 1.0);
}
#elif defined(HAYLEN_HORIZONS)
// The slices of the hemisphere that each pixel takes in a frame, and the steps along each side of a slice.
const int kSlices = 2;
const int kSteps = 6;

// The normal of the surface that a texel of half the size holds, in the space of the camera.
vec3 read_normal(ivec2 texel) {
    vec3 world_normal = haylen_unfold_normal(texelFetch(haylen_layer_sampler(normals_image, normals_sampler), haylen_layer_texel(texel), 0).rg);
    return normalize(vec3(dot(view_x.xyz, world_normal), dot(view_y.xyz, world_normal), dot(view_z.xyz, world_normal)));
}

// The point of the surface that the view sees at a place between the middles of its pixels: where the ray of the place meets the plane of the surface that the texel of half the size under it holds, so the points along a slice lie in the plane of the slice and a flat surface raises no horizon above itself. A ray that grazes that plane takes the point of the middle of the pixel.
vec3 surface_point(vec2 place, ivec2 texel, float depth) {
    vec3 middle = haylen_view_position(vec2(source_texel(texel)) + 0.5, depth, view_size, view_projection, view_offsets, view_depth);
    vec3 normal = read_normal(texel);
    vec3 on_ray = haylen_view_position(place, depth, view_size, view_projection, view_offsets, view_depth);
    vec2 device = place / view_size.xy * 2.0 - 1.0;
    device.y = -device.y;

    // The ray of the place moves by this much in x and y for each meter along z, by the projection.
    vec3 ray = vec3((device.x * view_offsets.z - view_projection.z) / view_projection.x, (device.y * view_offsets.z - view_projection.w) / view_projection.y, 1.0);
    float facing = dot(ray, normal);
    if (abs(facing) < 0.05 * length(ray)) {
        return middle;
    }
    return on_ray + ray * (dot(middle - on_ray, normal) / facing);
}

// The cosine of the horizon along one side of a slice, from the lowest it may be, the plane of the surface. The points of the surfaces the view sees along the slice within the radius raise it from the nearest to the farthest, each one by what it stands above all of those before it times its weight, which fades over the outer part of the radius. So a wall hides the sum of what its parts hide, the near ones whole and the far ones less, as rays that lose their weight with the distance find it, and a wall past the radius raises no horizon.
float find_horizon(vec2 pixel, vec2 direction, float reach, float jitter, vec3 p, vec3 v, float radius, float lowest) {
    float highest = lowest;
    float horizon = lowest;
    bool inside = true;
    for (int index = 0; index < kSteps && inside; ++index) {
        vec2 landing = pixel + direction * (reach * (float(index) + jitter) / float(kSteps) + 1.0);
        inside = all(greaterThanEqual(landing, vec2(0.0))) && all(lessThan(landing, view_size.xy));
        ivec2 texel = half_texel_at(landing);
        float seen = read_depth(texel);
        if (inside && seen != settings.w) {
            vec3 point = surface_point(landing, texel, seen);
            vec3 toward = point - p;

            // One root gives the distance and what divides by it.
            float squared = dot(toward, toward);
            float shrink = inversesqrt(max(squared, 1e-8));
            float fade = clamp((radius - squared * shrink) / (kFadeShare * radius), 0.0, 1.0);
            float raised = max(highest, dot(toward, v) * shrink);
            horizon += (raised - highest) * fade;
            highest = raised;
        }
    }

    // Rounding may lift the cosine a little past 1, which has no angle.
    return min(horizon, 1.0);
}

// Each slice through the eye and the normal raises a horizon on each side, and the cosine-weighted share of the sky between the horizons, projected onto the slice, adds up over the slices into the light that reaches the surface.
void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    float depth = read_depth(texel);
    if (depth == settings.w) {
        frag_color = vec4(1.0);
        return;
    }

    vec2 pixel = vec2(source_texel(texel)) + 0.5;
    vec3 p = haylen_view_position(pixel, depth, view_size, view_projection, view_offsets, view_depth);
    vec3 n = read_normal(texel);
    vec3 v = haylen_view_toward(p, view_offsets);
    if (dot(n, v) < 0.0) {
        n = -n;
    }

    // The radius covers this many pixels of the view at the depth of the point, kept within a quarter of the whole image and the reach of a tile.
    float w = view_offsets.z * p.z + view_offsets.w;
    float reach = min(settings.x * view_projection.x * view_size.x * 0.5 / w, half_size.z);

    // Each of the 16 pixels of a square turns its slices and starts its steps by numbers of its own, spread evenly over both at once, so the blur gathers all of them in one frame and a surface that comes into sight shows no noise before it has a history. Every frame moves both on by the shares of the plastic number, which the history gathers.
    int order = turn_order(gl_FragCoord.xy + noise.yz);
    int mirrored = ((order & 1) << 3) | ((order & 2) << 1) | ((order & 4) >> 1) | ((order & 8) >> 3);
    float turn = fract((float(order) + 0.5) / 16.0 + noise.x * 0.75487767);
    float jitter = fract((float(mirrored) + 0.5) / 16.0 + noise.x * 0.56984029);
    float visible = 0.0;
    float open = 0.0;
    for (int slice = 0; slice < kSlices; ++slice) {
        float angle = (float(slice) + turn) * 3.14159265 / float(kSlices);
        vec2 direction = vec2(cos(angle), sin(angle));
        vec3 along = haylen_view_position(pixel + direction, depth, view_size, view_projection, view_offsets, view_depth) - p;
        vec3 axis = normalize(cross(along, v));
        vec3 projected = n - axis * dot(n, axis);
        float projected_length = length(projected);
        if (projected_length >= 1e-4) {
            vec3 side = cross(v, axis);
            float normal_angle = sign(dot(projected, side)) * acos(clamp(dot(projected, v) / projected_length, -1.0, 1.0));
            float first = -acos(find_horizon(pixel, -direction, reach, jitter, p, v, settings.x, cos(normal_angle - 1.57079633)));
            float second = acos(find_horizon(pixel, direction, reach, jitter, p, v, settings.x, cos(normal_angle + 1.57079633)));
            first = normal_angle + max(first - normal_angle, -1.57079633);
            second = normal_angle + min(second - normal_angle, 1.57079633);
            float sine = sin(normal_angle);
            float cosine = cos(normal_angle);
            float arcs = -cos(2.0 * first - normal_angle) + cosine + 2.0 * first * sine - cos(2.0 * second - normal_angle) + cosine + 2.0 * second * sine;
            visible += projected_length * 0.25 * arcs;
            open += projected_length * (cosine + normal_angle * sine);
        }
    }

    // A slice along the tilt of a surface sees more of its sky than the slice across it, which average to all of it only over every turn, so the share takes the sky that the same slices see without occluders as all of it, and a flat surface sees all of its sky in every frame.
    float share = open > 1e-4 ? visible / open : 1.0;
    frag_color = vec4(clamp(1.0 - settings.y * (1.0 - share), 0.0, 1.0));
}
#else
// The pixel looks at the surfaces that the view sees where points spread through the hemisphere above its surface land. Each surface hides the sky below it as a horizon does, the square of the sine of its height above the plane of the pixel, and less over the last part of the radius. A point that leaves the view hides nothing.
void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    float depth = read_depth(texel);
    if (depth == settings.w) {
        frag_color = vec4(1.0);
        return;
    }

    vec2 pixel = vec2(source_texel(texel)) + 0.5;
    vec3 p = haylen_view_position(pixel, depth, view_size, view_projection, view_offsets, view_depth);
    vec3 world_normal = haylen_unfold_normal(texelFetch(haylen_layer_sampler(normals_image, normals_sampler), haylen_layer_texel(texel), 0).rg);
    vec3 n = normalize(vec3(dot(view_x.xyz, world_normal), dot(view_y.xyz, world_normal), dot(view_z.xyz, world_normal)));
    if (dot(n, haylen_view_toward(p, view_offsets)) < 0.0) {
        n = -n;
    }

    // The samples turn around the normal by one of 16 angles, laid out over each square of 4 by 4 pixels as an ordered dither, so the blur, which weighs a square of 4 by 4 pixels evenly, gathers every angle and leaves no pattern.
    float turn = 6.28318531 * (float(turn_order(gl_FragCoord.xy + noise.yz)) + 0.5) / 16.0;
    vec3 helper = abs(n.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 t = normalize(cross(helper, n));
    vec3 b = cross(n, t);
    float radius = settings.x;
    float bias = settings.z * radius;
    float occluded = 0.0;
    for (int index = 0; index < kSamples; ++index) {
        float share = (float(index) + 0.5) / float(kSamples);
        float across = sqrt(share);
        float angle = float(index) * kGoldenAngle + turn;
        vec3 direction = t * (cos(angle) * across) + b * (sin(angle) * across) + n * sqrt(1.0 - share);
        vec3 point = p + direction * (radius * mix(0.2, 1.0, share * share));
        vec2 landing = haylen_view_pixel(point, view_size, view_projection, view_offsets);
        bool inside = view_offsets.z * point.z + view_offsets.w > 0.0 && all(greaterThanEqual(landing, vec2(0.0))) && all(lessThan(landing, view_size.xy));
        bool near = half_size.w <= 0.0 || distance(landing, pixel) <= half_size.w;
        ivec2 found = half_texel_at(landing);
        float seen = read_depth(found);
        if (inside && near && seen != settings.w) {
            vec3 toward = haylen_view_position(vec2(source_texel(found)) + 0.5, seen, view_size, view_projection, view_offsets, view_depth) - p;
            float away = max(length(toward), 1e-4);
            float rise = max(dot(toward, n) - bias, 0.0) / away;
            occluded += rise * rise * clamp((radius - away) / (kFadeShare * radius), 0.0, 1.0);
        }
    }

    frag_color = vec4(clamp(1.0 - settings.y * kHiddenScale * occluded / float(kSamples), 0.0, 1.0));
}
#endif
@end

@program occlusion3d stereo3d_vs occlusion3d_fs
@variants occlusion3d [halves|horizons|blur|upsample] [stereo]
