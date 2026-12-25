// The clouds with a body of the atmosphere of 3D. The programs `cloudvolumes3d_billows` and `cloudvolumes3d_wisps` draw one slice each of the two volumes of noise that repeat, once. The program `cloudvolumes3d_march` walks along the ray of each texel of an image that may be smaller than the view through the layer up to the surface that the view sees there, `cloudvolumes3d_gather` joins the texels of a frame, one in each square of four, with the image of the frame before, `cloudvolumes3d_motion` writes how the clouds moved over the pixels that they hide, and `cloudvolumes3d_lay` lays the image over the view. The program `cloudvolumes3d_veil` lays the flat layer of clouds between the eye and those with a body over them. The variant `additive` dims the light that the blended surfaces behind the clouds added, which the view keeps in the second color of its image, and the variant `fog` lays the fog of the view in front of the clouds.
@include haylen/screen.glsl
@include haylen/noise.glsl
@include haylen/3d/draw3d.glsl
@include haylen/3d/clouds3d.glsl
@include haylen/3d/stereo3d.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/view3d.glsl

@feature additive HAYLEN_ADDITIVE
@feature fog HAYLEN_FOG

@block cloudvolumes3d_slice
@include_block haylen_noise
// The middle of the slice from 0 to 1.
layout(binding=0) uniform cloudvolumes3d_slice_params {
    vec4 slice_place;
};
in vec2 uv;
out vec4 frag_noise;

// The mean of one minus the distance to the nearest of the points of `haylen_cells3d`, which the noise leaves at a half.
const float kMean = 0.48;

float rounded(vec3 point, int cells, int seed) {
    return 1.0 - haylen_cells3d(point * float(cells), ivec3(cells), 1.0, seed).x;
}
@end

@fs cloudvolumes3d_billows_fs
@include_block cloudvolumes3d_slice

void main() {
    vec3 point = vec3(uv, slice_place.x);
    float noise = 0.57 * rounded(point, 4, 1) + 0.285 * rounded(point, 8, 2) + 0.145 * rounded(point, 16, 3);
    frag_noise = vec4(clamp(noise - kMean + 0.5, 0.0, 1.0));
}
@end

@fs cloudvolumes3d_wisps_fs
@include_block cloudvolumes3d_slice

void main() {
    vec3 point = vec3(uv, slice_place.x);
    float noise = 0.65 * rounded(point, 4, 4) + 0.35 * rounded(point, 8, 5);
    frag_noise = vec4(clamp(noise - kMean + 0.5, 0.0, 1.0));
}
@end

@block cloudvolumes3d_surface
// The farthest distance that the images of half floats hold here, for a pixel that shows no surface.
const float kOpenMeters = 60000.0;

// The meters along a direction to the surface of a depth of the view, for the farthest depth, the direction that the camera looks along, how the depth of clip space grows along a direction of the world, with its start in the fourth number, and the numbers that read the depth. The growth holds the plane that a mirror starts its view at, which bends the depth.
float surface_meters(float depth, float empty, vec3 direction, vec3 forward, vec4 size, vec4 slope, vec4 numbers) {
    if (depth == empty) {
        return kOpenMeters;
    }

    float ahead = max(dot(direction, forward), 1e-3);
    float clip_depth = (depth - numbers.w) / numbers.z;
    float meters = size.w > 0.5 ? haylen_view_distance(depth, size, vec4(0.0), numbers) / ahead : slope.w / (clip_depth * ahead - dot(slope.xyz, direction));
    return meters > 0.0 ? min(meters, kOpenMeters) : kOpenMeters;
}

// One of the four pixels of the view, spread over a texel of the clouds, that tell the surfaces behind it.
ivec2 surface_pixel(ivec2 texel, int pixels, int corner, vec4 size) {
    return min(texel * pixels + ivec2(corner & 1, corner >> 1) * (pixels / 2), ivec2(size.xy) - 1);
}
@end

@fs cloudvolumes3d_march_fs
@include_block haylen_stereo3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block haylen_cloud_shape3d
@include_block haylen_clouds3d
@include_block haylen_view3d
@include_block cloudvolumes3d_surface

// For each eye, the matrix that takes a point of the image in clip space on the near plane to the point of the world of a camera at the origin, the direction that the camera looks along with 1 over the texels of the march in a radian, and the numbers that read the depth of the view. Then the place that takes a texel of the clouds to clip space, the texels of the clouds from one that marches to the next, the one that marches first and the start of the steps in this frame, and the farthest depth with the pixels of the view along a texel of the clouds and the place of the first texel in the whole image that the view draws a part of, which the start of the steps follows. The layer: its thickness in meters, its erosion, its place among the layers and the periods of the billows along its tile. The steps along the ray and toward the light, the height of the horizon and the rows of the table of the sky.
layout(binding=0) uniform cloudvolumes3d_march_params {
    mat4 eye_to_world[2];
    vec4 eye_forward[2];
    vec4 eye_size[2];
    vec4 eye_slope[2];
    vec4 eye_depth[2];
    vec4 march_place;
    vec4 march_texel;
    vec4 march_depth;
    vec4 volume;
    vec4 steps;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture depth_image;
layout(binding=0) uniform sampler depth_sampler;
layout(binding=1) uniform texture2D sky_table;
layout(binding=1) uniform sampler sky_table_sampler;
layout(binding=5) uniform texture3D cloud_billows;
layout(binding=6) uniform texture3D cloud_wisps;
layout(binding=5) uniform sampler cloud_noise_sampler;

// The light of the clouds times the share of the pixel that they hide, with that share, and the meters to the middle of what hides it with the meters at which the march ended.
layout(location=0) out vec4 frag_clouds;
layout(location=1) out vec4 frag_meters;

// How many times the wisps repeat along a period of the billows, how far the billows move the edge of a cloud, how much of a cloud the wisps eat at the full erosion, and the share of the light at which the march ends.
const float kWisps = 8.0;
const float kBillowFray = 0.34;
const float kEaten = 0.5;
const float kOpaque = 0.01;

// How high a cloud rises in the layer for the thickness of its column: a thin one stays low, and a thick one fills the layer.
float cloud_top(float column) {
    return 0.3 + 0.7 * column;
}

// The share of the thickest cloud at a place of the tile and a level from 0 at the base of the layer to 1 at its top, for the texels of the tile that a pixel spans. Every column holds the optical depth that the flat form of the layer gives it, so both cover and shade alike.
float cloud_share(vec2 at, float level, float texels, bool fine, out float column) {
    int layer = int(volume.z);
    float coverage = cloud_shape[layer].x;
    float shape = textureLod(sampler2D(cloud_tile, cloud_tile_sampler), at, log2(max(texels, 1.0))).r;
    column = haylen_cloud_thickness(shape, 0.5, coverage);
    float edge = (shape - 1.0 + coverage) / kCloudEdge;
    if (level <= 0.0 || level >= 1.0 || edge + 0.5 * kBillowFray <= 0.0 || coverage <= 0.0) {
        return 0.0;
    }

    vec3 point = vec3(at, level * volume.x * cloud_place[layer].z) * volume.w;
    float lod = log2(max(texels * volume.w * (128.0 / cloud_eye.z), 1.0));
    float billows = textureLod(sampler3D(cloud_billows, cloud_noise_sampler), point, lod).r;
    float body = clamp(edge + (billows - 0.5) * 2.0 * kBillowFray, 0.0, 1.0);
    float top = cloud_top(clamp(edge, 0.0, 1.0));
    float share = body * smoothstep(0.0, 0.1, level) * (1.0 - smoothstep(0.5 * top, top, level));
    if (share <= 0.0) {
        return 0.0;
    }

    if (fine) {
        float wisps = textureLod(sampler3D(cloud_wisps, cloud_noise_sampler), point * kWisps, max(lod + 1.0, 0.0)).r;
        share = max(share - volume.y * kEaten * wisps * (1.0 - share), 0.0);
    }
    return share / (0.75 * top - 0.05);
}

// The meters along the ray between which it crosses the layer, the first crossing for a ray from over the layer that enters it twice around the planet, or an empty span for a ray that misses it.
vec2 cloud_span(HaylenAir air, float eye, float climb, float base, float top) {
    float ground = haylen_air_to_ground(air, eye, climb);
    float last = ground >= 0.0 ? ground : kCloudFar;
    float to_base = haylen_cloud_meters(air, base, climb);
    float to_top = haylen_cloud_meters(air, top, climb);
    if (eye < base) {
        return ground >= 0.0 ? vec2(0.0) : vec2(to_base, to_top);
    }

    float closest = (air.radius + eye) * sqrt(max(1.0 - climb * climb, 0.0)) - air.radius;
    if (eye > top) {
        if (climb >= 0.0 || closest >= top) {
            return vec2(0.0);
        }
        float along = -(air.radius + eye) * climb;
        return vec2(to_top, closest < base ? to_base : 2.0 * along - to_top);
    }
    return vec2(0.0, climb < 0.0 && closest < base ? to_base : min(to_top, last));
}

// The optical depth of the clouds from a point toward a light, in steps that grow, and how steep the light comes in.
float cloud_shade(vec2 at, float level, float texels, vec3 toward, float steep, float densest) {
    float room = (toward.y >= 0.0 ? 1.0 - level : level) * volume.x / steep;
    int count = int(steps.y);
    float last = 0.0;
    float depth = 0.0;
    for (int index = 0; index < count; ++index) {
        float next = float(index + 1) / float(count);
        next *= next * room;
        float middle = 0.5 * (last + next);
        float column;
        vec2 there = at + toward.xz * middle * cloud_place[int(volume.z)].z;
        depth += cloud_share(there, level + sign(toward.y) * middle * steep / volume.x, texels * 2.0, false, column) * (next - last);
        last = next;
    }
    return depth * densest;
}

void main() {
    int layer = int(volume.z);
    HaylenAir air = haylen_air(cloud_gas, cloud_haze, cloud_haze_extinction, cloud_ozone, cloud_ground);
    int pixels = int(march_depth.y);
    vec2 texel = min(floor(gl_FragCoord.xy) * march_texel.x + march_texel.yz, vec2((ivec2(eye_size[haylen_eye].xy) - 1) / pixels));
    vec4 near = eye_to_world[haylen_eye] * vec4((texel + 0.5) * march_place.xy + march_place.zw, 1.0, 1.0);
    vec3 direction = normalize(near.xyz);

    // The texel marches to the farthest of the surfaces of its pixels, and tells the lay how far it came, so a pixel with a closer surface takes the texels beside it.
    float surface = 0.0;
    for (int corner = 0; corner < 4; ++corner) {
        ivec2 pixel = surface_pixel(ivec2(texel), pixels, corner, eye_size[haylen_eye]);
        float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(pixel), 0).r;
        surface = max(surface, surface_meters(depth, march_depth.x, direction, eye_forward[haylen_eye].xyz, eye_size[haylen_eye], eye_slope[haylen_eye], eye_depth[haylen_eye]));
    }

    float eye = cloud_eye.x;
    float base = cloud_place[layer].w;
    vec2 span = cloud_span(air, eye, direction.y, base, base + volume.x);
    span = min(span, vec2(min(surface, kCloudFar)));
    frag_clouds = vec4(0.0);
    frag_meters = vec4(surface, surface, 0.0, 0.0);
    float room = span.y - span.x;
    if (room <= 0.0) {
        return;
    }

    vec3 toward[2];
    float steep[2];
    float phase[2];
    bool shines[2];
    for (int body = 0; body < 2; ++body) {
        toward[body] = cloud_toward[body].xyz;
        steep[body] = max(abs(toward[body].y), 0.2);
        phase[body] = haylen_media_phases(dot(direction, toward[body]), vec3(0.8, -0.2, 0.3));
        shines[body] = max(cloud_light[body].r, max(cloud_light[body].g, cloud_light[body].b)) > 0.0;
    }

    // Long steps cross the empty air, and a step that meets a cloud goes back and on in short ones. The steps that are left always reach the end of the span.
    int count = int(steps.x);
    float shortest = room / (1.5 * float(count));
    float densest = cloud_shape[layer].y / volume.x;
    float dither = fract(52.9829189 * fract(dot(texel + march_depth.zw, vec2(0.06711056, 0.00583715))) + march_texel.w);
    float meters = span.x;
    float through = 1.0;
    float weighed = 0.0;
    float open = 0.0;
    vec2 onward = vec2(0.0);
    bool inside = true;
    for (int index = 0; index < count && meters < span.y && through > kOpaque; ++index) {
        float least = (span.y - meters) / float(count - index);
        float stride = max(inside ? shortest : 3.0 * shortest, least);
        float at = meters + stride * (inside ? dither : 0.5);
        vec2 place = cloud_place[layer].xy + direction.xz * at * cloud_place[layer].z;
        float level = (haylen_air_height(air, eye, direction.y, at) - base) / volume.x;
        float texels = at * eye_forward[haylen_eye].w * cloud_place[layer].z * cloud_eye.z;
        float column;
        float share = cloud_share(place, level, texels, true, column);
        if (share > 0.0 && !inside && stride > least) {
            inside = true;
            continue;
        }

        meters += stride;
        if (share <= 0.0) {
            inside = false;
            continue;
        }

        inside = true;
        float hides = through * (1.0 - exp(-share * densest * stride));
        float whole = cloud_shape[layer].y * column;
        for (int body = 0; body < 2; ++body) {
            if (!shines[body]) {
                continue;
            }

            // The light that goes on in about its direction fades along its way, and the light that scattered many times falls evenly from the side of the layer that the light meets to the other one, as in the flat form of the layer.
            float deep = cloud_shade(place, level, texels, toward[body], steep[body], densest);
            float below = max(whole - deep * steep[body], 0.0);
            float spread = (1.0 + kCloudBack * below) / (1.0 + kCloudBack * (deep * steep[body] + below));
            onward += vec2(body == 0, body == 1) * hides * (phase[body] * exp(-kCloudPass * deep) + steep[body] * 0.318309886 * spread);
        }
        float rise = toward[0].y >= 0.0 ? 1.0 - level : level;
        open += hides * (0.5 + 0.5 / (1.0 + kCloudBack * whole * rise));
        weighed += hides * at;
        through *= exp(-share * densest * stride);
    }

    float taken = 1.0 - through;
    if (taken <= 1e-3) {
        return;
    }

    // The march ends before the cloud lets nothing through, and the disk of the sun shines through the least rest, so the share that shows reaches 0 where the march ends and the light of the steps grows with it.
    float hidden = 1.0 - max(through - kOpaque, 0.0) / (1.0 - kOpaque);
    float grown = hidden / taken;

    // The light and the air of the middle of what the pixel shows, as the flat form of the layer takes them.
    float middle = weighed / taken;
    float height = haylen_air_height(air, eye, direction.y, middle);
    vec3 gathered = vec3(0.0);
    for (int body = 0; body < 2; ++body) {
        if (!shines[body]) {
            continue;
        }

        float climb = clamp(((air.radius + eye) * toward[body].y + middle * dot(direction, toward[body])) / (air.radius + height), -1.0, 1.0);
        float above = smoothstep(-0.05, 0.05, climb);
        vec3 arriving = haylen_cloud_through(air, height, climb) * haylen_air_visible(air, height, climb, cloud_toward[body].w) * mix(1.0, cloud_shape[layer].w, above);
        vec3 around = textureLod(sampler2D(cloud_scattered_table, cloud_scattered_sampler), haylen_air_texel(haylen_air_scattered_place(air, height, climb), vec2(32.0)), 0.0).rgb;
        gathered += cloud_light[body].rgb * (arriving * onward[body] + around * open);
    }

    vec3 sky = textureLod(sampler2D(sky_table, sky_table_sampler), haylen_air_sky_place(direction, steps.z, steps.w), 0.0).rgb;
    bool grounded = haylen_air_to_ground(air, eye, direction.y) >= 0.0;
    vec3 behind = grounded ? vec3(0.0) : haylen_cloud_through(air, min(eye, air.top), direction.y);
    vec3 front = haylen_cloud_air(air, direction.y, middle);
    vec3 veil = clamp((1.0 - front) / max(1.0 - behind, vec3(1e-4)), 0.0, 1.0);

    // The clouds give way to the flat form of their layer, which the sky draws behind them.
    float shown = 1.0 - smoothstep(kCloudNear, kCloudFar, middle);
    frag_clouds = vec4((sky * veil * hidden + front * gathered * grown * cloud_color[layer].rgb) * shown, hidden * shown);
    frag_meters = vec4(middle, surface, 0.0, 0.0);
}
@end

@fs cloudvolumes3d_gather_fs
@include_block haylen_stereo3d
@include_block haylen_view3d
@include_block cloudvolumes3d_surface

// For each eye, the numbers that the march takes, and the matrix that takes a direction of the world to clip space in the frame before. The place that takes a texel of the clouds to clip space. How the clouds passed by the eye since the frame before, in meters, with the share that a new texel takes of a texel that marched before. The texel of each square of four that marched in this frame, the farthest depth and 1 for a view that held still, whose texels keep what they gathered. The size of the clouds with the pixels of the view along a texel of them.
layout(binding=0) uniform cloudvolumes3d_gather_params {
    mat4 eye_to_world[2];
    vec4 eye_forward[2];
    vec4 eye_size[2];
    vec4 eye_slope[2];
    vec4 eye_depth[2];
    mat4 eye_to_previous[2];
    vec4 gather_place;
    vec4 gather_passed;
    vec4 gather_settings;
    vec4 gather_sizes;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture depth_image;
layout(binding=0) uniform sampler depth_sampler;
@sampler_type marched_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture marched_clouds;
layout(binding=2) uniform haylen_layer_texture marched_meters;
layout(binding=1) uniform sampler marched_sampler;
layout(binding=3) uniform haylen_layer_texture kept_clouds;
layout(binding=4) uniform haylen_layer_texture kept_meters;
layout(binding=3) uniform sampler kept_sampler;

layout(location=0) out vec4 frag_clouds;
layout(location=1) out vec4 frag_meters;

// How far apart two surfaces lie that a texel tells from one another, in powers of two of their distance, and where the clouds without a body around a texel pass by.
const float kApart = 0.15;
const float kFarMeters = 20000.0;

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    ivec2 end = ivec2(gather_sizes.xy) - 1;
    vec4 near = eye_to_world[haylen_eye] * vec4(gl_FragCoord.xy * gather_place.xy + gather_place.zw, 1.0, 1.0);
    vec3 direction = normalize(near.xyz);
    float surface = 0.0;
    for (int corner = 0; corner < 4; ++corner) {
        ivec2 pixel = surface_pixel(texel, int(gather_sizes.z), corner, eye_size[haylen_eye]);
        float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(pixel), 0).r;
        surface = max(surface, surface_meters(depth, gather_settings.z, direction, eye_forward[haylen_eye].xyz, eye_size[haylen_eye], eye_slope[haylen_eye], eye_depth[haylen_eye]));
    }

    // The texels that marched around this one give the range that its clouds stay in, the closest of their distances and, by how near they lie and how well their surface fits, the clouds of a texel that the frame before does not show.
    ivec2 cell = texel / 2;
    ivec2 marched = min(cell * 2 + ivec2(gather_settings.xy), end);
    vec4 lowest = vec4(1e9);
    vec4 highest = vec4(-1e9);
    vec4 around = vec4(0.0);
    float away = 0.0;
    float whole = 0.0;
    float closest = kOpenMeters;
    for (int beside = 0; beside < 9; ++beside) {
        ivec2 other = clamp(cell + ivec2(beside % 3, beside / 3) - 1, ivec2(0), end / 2);
        vec4 clouds = texelFetch(haylen_layer_sampler(marched_clouds, marched_sampler), haylen_layer_texel(other), 0);
        vec2 meters = texelFetch(haylen_layer_sampler(marched_meters, marched_sampler), haylen_layer_texel(other), 0).rg;
        vec2 apart = vec2(other * 2 + ivec2(gather_settings.xy) - texel);
        float weight = exp(-0.5 * dot(apart, apart)) / (0.02 + abs(log2(max(meters.g, 0.01) / max(surface, 0.01)))) + 1e-6;
        lowest = min(lowest, clouds);
        highest = max(highest, clouds);
        around += clouds * weight;
        away += meters.r * weight;
        whole += weight;
        closest = clouds.a > 0.01 ? min(closest, meters.r) : closest;
    }
    // A mean lies within what it is made of, which the rounding of a division may leave, and the sun shows through closed clouds that hide the least bit too little.
    around = clamp(around / whole, lowest, highest);
    away /= whole;

    // The clouds stand where their closest distance puts them, and the eye of the frame before saw that place from where it stood.
    float distance_now = closest < kOpenMeters ? closest : kFarMeters;
    vec4 before = eye_to_previous[haylen_eye] * vec4(direction * distance_now + gather_passed.xyz, 1.0);
    vec2 there = (before.xy / max(before.w, 1e-6) - gather_place.zw) / gather_place.xy / gather_sizes.xy;
    bool shown = before.w > 0.0 && all(greaterThanEqual(there, vec2(0.0))) && all(lessThanEqual(there, vec2(1.0)));
    vec4 kept = textureLod(haylen_layer_sampler(kept_clouds, kept_sampler), haylen_layer_point(there), 0.0);
    vec2 kept_away = texelFetch(haylen_layer_sampler(kept_meters, marched_sampler), haylen_layer_texel(clamp(ivec2(there * gather_sizes.xy), ivec2(0), end)), 0).rg;
    shown = shown && abs(log2(max(kept_away.g, 0.01) / max(surface, 0.01))) < kApart;
    if (gather_settings.w < 0.5) {
        vec4 slack = 0.1 * (highest - lowest);
        kept = clamp(kept, lowest - slack, highest + slack);
    }

    vec4 clouds = shown ? kept : around;
    float meters = shown ? kept_away.r : away;
    if (all(equal(marched, texel))) {
        float share = shown ? gather_passed.w : 1.0;
        clouds = mix(clouds, texelFetch(haylen_layer_sampler(marched_clouds, marched_sampler), haylen_layer_texel(cell), 0), share);
        meters = mix(meters, texelFetch(haylen_layer_sampler(marched_meters, marched_sampler), haylen_layer_texel(cell), 0).r, share);
    }
    frag_clouds = clouds;
    frag_meters = vec4(min(meters, surface), surface, 0.0, 0.0);
}
@end

@fs cloudvolumes3d_motion_fs
@include_block haylen_stereo3d
@include_block haylen_view3d
@include_block cloudvolumes3d_surface

// For each eye, the numbers that the march takes, and the matrix that takes a direction of the world to clip space in the frame before. The place that takes a pixel of the view to clip space, how the clouds passed by the eye since the frame before in meters, with the farthest depth, and the size of the clouds with the pixels of the view along a texel of them.
layout(binding=0) uniform cloudvolumes3d_motion_params {
    mat4 eye_to_world[2];
    vec4 eye_forward[2];
    vec4 eye_size[2];
    vec4 eye_slope[2];
    vec4 eye_depth[2];
    mat4 eye_to_previous[2];
    vec4 motion_place;
    vec4 motion_passed;
    vec4 motion_size;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture depth_image;
layout(binding=0) uniform sampler depth_sampler;
@sampler_type clouds_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture clouds_image;
layout(binding=2) uniform haylen_layer_texture meters_image;
layout(binding=1) uniform sampler clouds_sampler;
out vec4 frag_motion;

void main() {
    ivec2 pixel = min(ivec2(gl_FragCoord.xy), ivec2(eye_size[haylen_eye].xy) - 1);
    ivec2 texel = min(pixel / int(motion_size.z), ivec2(motion_size.xy) - 1);
    float hidden = texelFetch(haylen_layer_sampler(clouds_image, clouds_sampler), haylen_layer_texel(texel), 0).a;
    float meters = texelFetch(haylen_layer_sampler(meters_image, clouds_sampler), haylen_layer_texel(texel), 0).r;
    vec2 point = gl_FragCoord.xy * motion_place.xy + motion_place.zw;
    vec4 near = eye_to_world[haylen_eye] * vec4(point, 1.0, 1.0);
    vec3 direction = normalize(near.xyz);
    float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(pixel), 0).r;
    float surface = surface_meters(depth, motion_passed.w, direction, eye_forward[haylen_eye].xyz, eye_size[haylen_eye], eye_slope[haylen_eye], eye_depth[haylen_eye]);
    vec4 before = eye_to_previous[haylen_eye] * vec4(direction * meters + motion_passed.xyz, 1.0);
    if (hidden < 0.5 || meters >= surface || before.w <= 0.0) {
        discard;
    }

    frag_motion = vec4((point - before.xy / before.w) / motion_place.xy, 0.0, 0.0);
}
@end

// The fog between the eye and the clouds. A stage pastes it after `haylen_air3d` and before `haylen_stereo3d`, whose name of the eye of a pixel is that of the camera in the block of the lights.
@block cloudvolumes3d_fog
#ifdef HAYLEN_FOG
#ifdef HAYLEN_STEREO
// The position of the eye that sees the pixel, which the stage sets before it asks for the fog.
vec3 fog_eye;
#define haylen_draw_eye fog_eye
#endif
@include_block haylen_view_lights3d
@include_block haylen_view_fog3d

// The light that the fog scatters toward the eye up to a distance along the ray of a pixel, as `haylen_fog_pixel_ray` finds it, times the exposure of the view, and the share of the light behind it that it lets through. The clouds are a part of the background, so the fog hides as much of them as it hides of the sky, and they hold the air in front of them already.
vec4 cloud_fog(vec3 near, vec4 facing, float meters, vec2 pixel, int eye) {
    vec3 from;
    vec3 direction;
    haylen_fog_pixel_ray(near, facing, from, direction);
    float opacity = haylen_fog_light.a > 0.5 ? haylen_fog_limits.y : 1.0;
    vec4 front = vec4(0.0, 0.0, 0.0, 1.0);
    float reach = 0.0;
#ifdef HAYLEN_STORAGE_BUFFERS
    if (haylen_fog_grid.x > 0.0) {
        reach = min(haylen_fog_grid.w, meters);
        front = haylen_fog_gathered_background(from, direction, pixel, eye, reach, opacity);
    }
#endif

    vec4 fog = haylen_media_join(front, haylen_fog_crossed(from, direction, reach, meters, opacity, haylen_fog_left(from, direction, meters, opacity)));
    return vec4(fog.rgb * haylen_eye.w, fog.a);
}
#endif
@end

@fs cloudvolumes3d_lay_fs
@include_block haylen_gamut3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block cloudvolumes3d_fog
@include_block haylen_stereo3d
@include_block haylen_view3d
@include_block cloudvolumes3d_surface

// For each eye, the matrix, the direction and the numbers of the depth, as the march takes them. The place that takes a pixel of the view to clip space, the size of the clouds with the pixels of the view along a texel of them, and the factor of the light, 1 for a view of 8 bits, which keeps its light compressed, the farthest depth and 1 for a format without light below 0. Then the position of each eye, which the fog starts from, and the direction that a camera of parallel rays looks along with 1 in its fourth number.
layout(binding=0) uniform cloudvolumes3d_lay_params {
    mat4 eye_to_world[2];
    vec4 eye_forward[2];
    vec4 eye_size[2];
    vec4 eye_slope[2];
    vec4 eye_depth[2];
    vec4 lay_place;
    vec4 lay_size;
    vec4 lay_settings;
    vec4 lay_eyes[2];
    vec4 lay_facing;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture depth_image;
layout(binding=0) uniform sampler depth_sampler;
@sampler_type clouds_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture clouds_image;
layout(binding=2) uniform haylen_layer_texture meters_image;
layout(binding=1) uniform sampler clouds_sampler;
layout(location=0) out vec4 frag_color;
#ifdef HAYLEN_ADDITIVE
layout(location=1) out vec4 frag_added;
#endif

void main() {
    ivec2 pixel = min(ivec2(gl_FragCoord.xy), ivec2(eye_size[haylen_eye].xy) - 1);
    float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(pixel), 0).r;
    vec4 near = eye_to_world[haylen_eye] * vec4(gl_FragCoord.xy * lay_place.xy + lay_place.zw, 1.0, 1.0);
    vec3 direction = normalize(near.xyz);
    float surface = surface_meters(depth, lay_settings.z, direction, eye_forward[haylen_eye].xyz, eye_size[haylen_eye], eye_slope[haylen_eye], eye_depth[haylen_eye]);

    // The four texels around the pixel count by how near they lie and by how well the surface where their march ended fits that of the pixel, and a texel whose clouds lie behind the surface of the pixel shows none.
    vec2 place = gl_FragCoord.xy / lay_size.z - 0.5;
    ivec2 first = ivec2(floor(place));
    vec2 inner = fract(place);
    vec4 gathered = vec4(0.0);
    float away = 0.0;
    float whole = 0.0;
    float least = 1.0;
    float most = 0.0;
    for (int corner = 0; corner < 4; ++corner) {
        ivec2 beside = ivec2(corner & 1, corner >> 1);
        ivec2 texel = clamp(first + beside, ivec2(0), ivec2(lay_size.xy) - 1);
        vec4 clouds = texelFetch(haylen_layer_sampler(clouds_image, clouds_sampler), haylen_layer_texel(texel), 0);
        vec2 meters = texelFetch(haylen_layer_sampler(meters_image, clouds_sampler), haylen_layer_texel(texel), 0).rg;
        vec2 close = mix(1.0 - inner, inner, vec2(beside));
        float weight = (close.x * close.y + 1e-3) / (0.02 + abs(log2(max(meters.g, 0.01) / max(surface, 0.01))));
        float shown = meters.r < surface * 1.001 ? weight : 0.0;
        float hides = shown > 0.0 ? clouds.a : 0.0;
        gathered += clouds * shown;
        away += meters.r * clouds.a * shown;
        least = min(least, hides);
        most = max(most, hides);
        whole += weight;
    }

    // The share that they hide lies within those of the four, which the rounding of the division may leave, so closed clouds let nothing of the sun through.
    vec4 clouds = gathered / whole;
    clouds.a = clamp(clouds.a, least, most);
    if (clouds.a <= 0.0) {
        discard;
    }

    vec3 light = clouds.rgb / clouds.a * lay_settings.x;
#ifdef HAYLEN_FOG
#ifdef HAYLEN_STEREO
    fog_eye = lay_eyes[haylen_eye].xyz;
#endif
    vec4 fog = cloud_fog(near.xyz / near.w, lay_facing, away / gathered.a, gl_FragCoord.xy, haylen_eye);
    light = light * fog.a + fog.rgb;
#endif
    light = min(light, vec3(kHaylenBrightestLight));
    if (lay_settings.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (lay_settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    frag_color = vec4(light * clouds.a, clouds.a);
#ifdef HAYLEN_ADDITIVE
    frag_added = vec4(0.0, 0.0, 0.0, clouds.a);
#endif
}
@end

@fs cloudvolumes3d_veil_fs
@include_block haylen_gamut3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block cloudvolumes3d_fog
@include_block haylen_stereo3d
@include_block haylen_cloud_shape3d
@include_block haylen_clouds3d

// For each eye, the matrix that takes a point of the image in clip space on the near plane to the point of the world of a camera at the origin. The place that takes a pixel of the view to clip space, the factor of the light, 1 for a view that keeps its light compressed, the farthest depth and 1 for a format without light below 0, and the height of the horizon with the rows of the table of the sky. Then the position of each eye, which the fog starts from, and the direction that a camera of parallel rays looks along with 1 in its fourth number.
layout(binding=0) uniform cloudvolumes3d_veil_params {
    mat4 eye_to_world[2];
    vec4 veil_place;
    vec4 veil_settings;
    vec4 veil_sky;
    vec4 veil_eyes[2];
    vec4 veil_facing;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture depth_image;
layout(binding=0) uniform sampler depth_sampler;
layout(binding=1) uniform texture2D sky_table;
layout(binding=1) uniform sampler sky_table_sampler;
layout(location=0) out vec4 frag_color;
#ifdef HAYLEN_ADDITIVE
layout(location=1) out vec4 frag_added;
#endif

void main() {
    vec4 near = eye_to_world[haylen_eye] * vec4(gl_FragCoord.xy * veil_place.xy + veil_place.zw, 1.0, 1.0);
    vec3 direction = normalize(near.xyz);
    vec3 sky = textureLod(sampler2D(sky_table, sky_table_sampler), haylen_air_sky_place(direction, veil_sky.x, veil_sky.y), 0.0).rgb;
    vec3 light = sky;
    float through = 1.0;
    haylen_lay_clouds(direction, light, through);

    // Flat clouds are a part of the sky, so they show only where no surface does.
    float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(ivec2(gl_FragCoord.xy)), 0).r;
    float hidden = 1.0 - through;
    if (depth != veil_settings.z || hidden <= 0.0) {
        discard;
    }

    vec3 color = max(light - sky * through, vec3(0.0)) / hidden * veil_settings.x;
#ifdef HAYLEN_FOG
#ifdef HAYLEN_STEREO
    fog_eye = veil_eyes[haylen_eye].xyz;
#endif
    HaylenAir air = haylen_air(cloud_gas, cloud_haze, cloud_haze_extinction, cloud_ozone, cloud_ground);
    vec4 fog = cloud_fog(near.xyz / near.w, veil_facing, haylen_cloud_meters(air, cloud_place[0].w, direction.y), gl_FragCoord.xy, haylen_eye);
    color = color * fog.a + fog.rgb;
#endif
    color = min(color, vec3(kHaylenBrightestLight));
    if (veil_settings.w > 0.5) {
        color = haylen_fit_gamut(color, vec3(0.2126, 0.7152, 0.0722));
    }
    if (veil_settings.y > 0.5) {
        color = color / (1.0 + color);
    }
    frag_color = vec4(color * hidden, hidden);
#ifdef HAYLEN_ADDITIVE
    frag_added = vec4(0.0, 0.0, 0.0, hidden);
#endif
}
@end

@program cloudvolumes3d_billows screen_vs cloudvolumes3d_billows_fs
@program cloudvolumes3d_wisps screen_vs cloudvolumes3d_wisps_fs
@program cloudvolumes3d_march stereo3d_vs cloudvolumes3d_march_fs
@program cloudvolumes3d_gather stereo3d_vs cloudvolumes3d_gather_fs
@program cloudvolumes3d_motion stereo3d_vs cloudvolumes3d_motion_fs
@program cloudvolumes3d_lay stereo3d_vs cloudvolumes3d_lay_fs
@program cloudvolumes3d_veil stereo3d_vs cloudvolumes3d_veil_fs
@variants cloudvolumes3d_march [stereo]
@variants cloudvolumes3d_gather [stereo]
@variants cloudvolumes3d_motion [stereo]
@variants cloudvolumes3d_lay [additive] [fog] [stereo]
@variants cloudvolumes3d_veil [additive] [fog] [stereo]
