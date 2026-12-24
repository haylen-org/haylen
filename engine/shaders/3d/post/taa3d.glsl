// The temporal antialiasing of 3D views, which gathers the samples that the jitter of a view spreads over the frames into each pixel. The program `taa3d` follows the motion of the nearest surface around each pixel to where it lay in the frame before, reads the history there between its pixels through a cubic filter that keeps it sharp, clips the history to the spread of the light around the pixel, so light that changed or uncovered takes its new value at once, and blends it with the light of the frame. It works on light compressed by its brightest channel, so a bright sample on an edge weighs no more than a dim one, in the luminance and chroma of YCoCg, whose box fits the colors of a neighborhood closely. Every lookup stays inside its image. The program `taa3d_upscale` gathers the samples of a view smaller than its light into the pixels of the larger light instead: each pixel takes the samples of the three by three pixels of the view around it by a bell curve of their distance, which the jitter moves in every frame, so a sample close to the pixel counts far more than one between pixels, and the history keeps what the frames before gathered there. The variant `stereo` of both gathers both eyes of a view of two eyes at once, each in its own layer of the images.
@include haylen/3d/stereo3d.glsl
@include haylen/3d/tone3d.glsl

@block taa3d_inputs
// The settings: the share of the history that a pixel keeps, how many spreads of the light around the pixel the history may stray from their mean, 1 when the view holds its frame before, and 1 when the depth runs reversed, with the nearest depth the largest. The size: the size of the light that the program returns in pixels, 1 for a view whose light is already compressed, as in a view of 8 bits, and 1 while the view holds still, so the history holds what the frame shows at the same pixel. The source: the size of the view in pixels, and the jitter of the frame in its pixels, right and down.
layout(binding=0) uniform taa3d_params {
    vec4 settings;
    vec4 size;
    vec4 source;
};

@sampler_type light_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;
layout(binding=1) uniform haylen_layer_texture history_image;
layout(binding=1) uniform sampler history_sampler;
@sampler_type motion_sampler nonfiltering
layout(binding=2) uniform haylen_layer_texture motion_image;
layout(binding=2) uniform sampler motion_sampler;
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=3) uniform haylen_layer_texture depth_image;
layout(binding=3) uniform sampler depth_sampler;

out vec4 frag_color;
@end

@block taa3d_working
ivec2 inside(ivec2 texel) {
    return clamp(texel, ivec2(0), ivec2(source.xy) - 1);
}

// The light of a view of floats goes through x / (1 + m), where m is its brightest channel, which the way back undoes exactly, and then into YCoCg with the alpha kept.
vec4 to_working(vec4 light) {
    vec3 color = light.rgb;
    if (size.z < 0.5) {
        color = color / (1.0 + max(color.r, max(color.g, color.b)));
    }
    return vec4(dot(color, vec3(0.25, 0.5, 0.25)), dot(color, vec3(0.5, 0.0, -0.5)), dot(color, vec3(-0.25, 0.5, -0.25)), light.a);
}

vec4 from_working(vec4 working) {
    vec3 color = vec3(working.x + working.y - working.z, working.x + working.z, working.x - working.y - working.z);
    if (size.z < 0.5) {
        color = min(color / max(1.0 - max(color.r, max(color.g, color.b)), 1.0 / 65536.0), vec3(kHaylenBrightestLight));
    }
    return vec4(max(color, vec3(0.0)), clamp(working.a, 0.0, 1.0));
}

vec4 read_working(ivec2 texel) {
    return to_working(texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(inside(texel)), 0));
}

// The history between its pixels through the cubic filter of Catmull and Rom, in five lookups of the linear filter, whose negative lobes keep edges sharp, kept from going below 0.
vec4 read_history(vec2 pixel) {
    vec2 center = floor(pixel - 0.5) + 0.5;
    vec2 f = pixel - center;
    vec2 f2 = f * f;
    vec2 f3 = f2 * f;
    vec2 w0 = -0.5 * f3 + f2 - 0.5 * f;
    vec2 w1 = 1.5 * f3 - 2.5 * f2 + 1.0;
    vec2 w2 = -1.5 * f3 + 2.0 * f2 + 0.5 * f;
    vec2 w3 = 0.5 * f3 - 0.5 * f2;
    vec2 w12 = w1 + w2;
    vec2 middle = clamp(center + w2 / w12, vec2(0.5), size.xy - 0.5) / size.xy;
    vec2 before = clamp(center - 1.0, vec2(0.5), size.xy - 0.5) / size.xy;
    vec2 after = clamp(center + 2.0, vec2(0.5), size.xy - 0.5) / size.xy;
    vec4 sum = textureLod(haylen_layer_sampler(history_image, history_sampler), haylen_layer_point(vec2(middle.x, before.y)), 0.0) * (w12.x * w0.y);
    sum += textureLod(haylen_layer_sampler(history_image, history_sampler), haylen_layer_point(vec2(before.x, middle.y)), 0.0) * (w0.x * w12.y);
    sum += textureLod(haylen_layer_sampler(history_image, history_sampler), haylen_layer_point(middle), 0.0) * (w12.x * w12.y);
    sum += textureLod(haylen_layer_sampler(history_image, history_sampler), haylen_layer_point(vec2(after.x, middle.y)), 0.0) * (w3.x * w12.y);
    sum += textureLod(haylen_layer_sampler(history_image, history_sampler), haylen_layer_point(vec2(middle.x, after.y)), 0.0) * (w12.x * w3.y);
    float weight = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return max(sum / weight, vec4(0.0));
}

// Moves the color of the history toward the middle of the box until it lies inside it, which keeps its hue better than clamping each channel, and clamps its alpha to the alpha around the pixel. The alpha stays out of the clip, since it is the same in every pixel of an opaque view, and a box that thin would turn the rounding of the filtered history into a clip that pulls the color toward the middle of its box.
vec4 clip_to_box(vec4 history, vec4 low, vec4 high) {
    vec3 middle = 0.5 * (low.xyz + high.xyz);
    vec3 half_size = 0.5 * (high.xyz - low.xyz) + 1e-5;
    vec3 offset = history.xyz - middle;
    vec3 units = abs(offset / half_size);
    float largest = max(units.x, max(units.y, units.z));
    vec3 color = largest > 1.0 ? middle + offset / largest : history.xyz;
    return vec4(color, clamp(history.w, low.w, high.w));
}

// The motion of the nearest surface of the three by three pixels around the pixel of the view, so the edge of a surface that moves over another moves with it.
vec2 read_motion(ivec2 texel) {
    ivec2 nearest = texel;
    float best = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(texel), 0).r;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            ivec2 tap = inside(texel + ivec2(x, y));
            float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(tap), 0).r;
            bool nearer = settings.w > 0.5 ? depth > best : depth < best;
            if (nearer) {
                best = depth;
                nearest = tap;
            }
        }
    }
    return texelFetch(haylen_layer_sampler(motion_image, motion_sampler), haylen_layer_texel(nearest), 0).xy;
}

// The plain average of the light and the kept light, by the share of the kept one, on the light itself, expanded from a view of 8 bits, since an average of compressed light would weigh bright frames too little.
vec4 gather(vec4 light, vec4 kept, float share) {
    if (size.z > 0.5) {
        kept.rgb = haylen_expand_light(kept.rgb);
    }

    vec4 gathered = mix(light, kept, share);
    if (size.z > 0.5) {
        gathered.rgb = gathered.rgb / (1.0 + gathered.rgb);
    }

    return gathered;
}
@end

@fs taa3d_fs
@include_block haylen_stereo3d
@include_block taa3d_inputs
@include_block haylen_expand3d
@include_block haylen_gamut3d
@include_block taa3d_working

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    vec4 current = read_working(texel);
    vec2 previous = gl_FragCoord.xy - read_motion(texel);
    if (settings.z < 0.5 || any(lessThan(previous, vec2(0.0))) || any(greaterThanEqual(previous, size.xy))) {
        frag_color = from_working(current);
        return;
    }

    // A view that holds still gathers the plain average of the light of its frames at each pixel, without a clip, since only the jitter and the noise of its effects changed what the pixel shows.
    if (size.w > 0.5) {
        vec4 light = texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(texel), 0);
        vec4 kept = texelFetch(haylen_layer_sampler(history_image, history_sampler), haylen_layer_texel(texel), 0);
        if (size.z > 0.5) {
            light.rgb = haylen_expand_light(light.rgb);
        }

        frag_color = gather(light, kept, settings.x);
        return;
    }

    // The box of the light around the pixel: its mean within the spreads that the settings allow, inside the least and the most it holds.
    vec4 mean = vec4(0.0);
    vec4 square = vec4(0.0);
    vec4 low = current;
    vec4 high = current;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec4 value = read_working(texel + ivec2(x, y));
            mean += value;
            square += value * value;
            low = min(low, value);
            high = max(high, value);
        }
    }
    mean /= 9.0;
    vec4 spread = sqrt(max(square / 9.0 - mean * mean, vec4(0.0))) * settings.y;
    vec4 history = to_working(read_history(previous));
    history = clip_to_box(history, max(low, mean - spread), min(high, mean + spread));
    frag_color = from_working(mix(current, history, settings.x));
}
@end

@fs taa3d_upscale_fs
@include_block haylen_stereo3d
@include_block taa3d_inputs
@include_block haylen_expand3d
@include_block haylen_gamut3d
@include_block taa3d_working

// How fast the weight of a sample falls with the square of its distance from the pixel, in pixels of the light, and the area under that bell curve, which is the weight that a frame gives a pixel on average for one sample in each pixel.
const float kFalloff = 2.29;
const float kArea = 1.372;

void main() {
    // The jitter moved the view by its offset, so the pixel lies at that offset from its place in the view, and a sample at the middle of a pixel of the view shows the place that lies the offset before it.
    vec2 ratio = source.xy / size.xy;
    vec2 place = gl_FragCoord.xy * ratio + source.zw;
    ivec2 texel = inside(ivec2(floor(place)));
    bool still = size.w > 0.5;

    // The samples weigh against the closest one, so the light of a pixel far from every sample of the frame keeps its precision, and the weight of the closest one tells how much the frame knows of the pixel.
    float squares[9];
    float closest = 1e9;
    for (int index = 0; index < 9; ++index) {
        vec2 away = (vec2(texel + ivec2(index % 3 - 1, index / 3 - 1)) + 0.5 - place) / ratio;
        squares[index] = dot(away, away);
        closest = min(closest, squares[index]);
    }

    vec4 light = vec4(0.0);
    vec4 current = vec4(0.0);
    vec4 mean = vec4(0.0);
    vec4 square = vec4(0.0);
    vec4 low = vec4(1e9);
    vec4 high = vec4(-1e9);
    float weights = 0.0;
    for (int index = 0; index < 9; ++index) {
        ivec2 tap = inside(texel + ivec2(index % 3 - 1, index / 3 - 1));
        vec4 value = texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(tap), 0);
        vec4 working = to_working(value);
        float weight = exp(kFalloff * (closest - squares[index]));
        light += (size.z > 0.5 ? vec4(haylen_expand_light(value.rgb), value.a) : value) * weight;
        current += working * weight;
        weights += weight;
        mean += working;
        square += working * working;
        low = min(low, working);
        high = max(high, working);
    }
    light /= weights;
    current /= weights;

    vec2 previous = gl_FragCoord.xy - read_motion(texel) / ratio;
    if (settings.z < 0.5 || any(lessThan(previous, vec2(0.0))) || any(greaterThanEqual(previous, size.xy))) {
        frag_color = from_working(current);
        return;
    }

    // The history weighs as many frames as its share says, each with the weight of an average frame, against what this frame knows of the pixel.
    float known = weights * exp(-kFalloff * closest);
    float gathered = settings.x / (1.0 - settings.x) * kArea * ratio.x * ratio.y;
    float share = gathered / max(gathered + known, 1e-9);
    if (still) {
        vec4 kept = texelFetch(haylen_layer_sampler(history_image, history_sampler), haylen_layer_texel(ivec2(gl_FragCoord.xy)), 0);
        frag_color = gather(light, kept, share);
        return;
    }

    mean /= 9.0;
    vec4 spread = sqrt(max(square / 9.0 - mean * mean, vec4(0.0))) * settings.y;
    vec4 history = to_working(read_history(previous));
    history = clip_to_box(history, max(low, mean - spread), min(high, mean + spread));
    frag_color = from_working(mix(current, history, share));
}
@end

@program taa3d stereo3d_vs taa3d_fs
@program taa3d_upscale stereo3d_vs taa3d_upscale_fs
@variants taa3d [stereo]
@variants taa3d_upscale [stereo]
