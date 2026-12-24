// The filters that take the light of a 3D view drawn at another size than its area, at the resolution scale of its camera, to the size of its area before its output. The program `scale3d` averages the light of the view over the pixels of the view that each pixel of the area spans, through a grid of lookups between them, one for each pixel it spans along each side, so a view of twice the size averages two by two pixels as supersampling does, and a smaller view stretches its light between its pixels. The program `scale3d_nearest` keeps the pixels of a smaller view as squares of one light. The program `scale3d_edges` enlarges a smaller view with a filter that runs along the edges it finds, and `scale3d_sharpen` brings the contrast of fine detail back at the size of the area. Their variant `stereo` takes both eyes of a view of two eyes at once, in the layer of each eye.
@include haylen/3d/stereo3d.glsl
@include haylen/3d/tone3d.glsl

@block scale3d_inputs
// The settings: how many pixels of the view each pixel of the area spans across and down, how many lookups each pixel of the area takes along each side, and how much of the contrast of fine detail comes back, from 0 to 1. The size: 1 over the size of the image that the filter reads in pixels, 1 for light that is already compressed, as in a view of 8 bits.
layout(binding=0) uniform scale3d_params {
    vec4 settings;
    vec4 size;
};

@include_block haylen_stereo3d

layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;

out vec4 frag_color;
@end

@block scale3d_texels
@include_block haylen_gamut3d

// The light goes through x / (1 + m), where m is its brightest channel, so a very bright pixel weighs no more than a dim one, which the way back undoes.
vec4 compress_light(vec4 light) {
    float brightest = max(light.r, max(light.g, light.b));
    return size.z > 0.5 ? light : vec4(light.rgb / (1.0 + brightest), light.a);
}

vec4 expand_light(vec4 light) {
    float brightest = max(light.r, max(light.g, light.b));
    return size.z > 0.5 ? light : vec4(min(light.rgb / max(1.0 - brightest, 1.0 / 65536.0), vec3(kHaylenBrightestLight)), light.a);
}

vec4 read_light(ivec2 texel) {
    ivec2 sides = textureSize(haylen_layer_sampler(light_image, light_sampler), 0).xy;
    return texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(clamp(texel, ivec2(0), sides - 1)), 0);
}

float find_luma(vec4 light) {
    return dot(light.rgb, vec3(0.2126, 0.7152, 0.0722));
}
@end

@fs scale3d_fs
@include_block scale3d_inputs

void main() {
    vec2 start = (gl_FragCoord.xy - 0.5) * settings.xy;
    vec2 spacing = settings.xy / settings.z;
    int lookups = int(settings.z);
    vec4 sum = vec4(0.0);
    for (int y = 0; y < lookups; ++y) {
        for (int x = 0; x < lookups; ++x) {
            vec2 place = start + (vec2(float(x), float(y)) + 0.5) * spacing;
            sum += textureLod(haylen_layer_sampler(light_image, light_sampler), haylen_layer_point(place * size.xy), 0.0);
        }
    }
    frag_color = sum / (settings.z * settings.z);
}
@end

@fs scale3d_nearest_fs
@include_block scale3d_inputs
@include_block scale3d_texels

// A pixel of the area that lies inside one pixel of the view takes its light as it is, and one that a border between two pixels of the view crosses takes the share that it covers of each, so every pixel of the view shows at one size whatever the ratio of the two sizes.
void main() {
    vec2 start = (gl_FragCoord.xy - 0.5) * settings.xy;
    vec2 end = start + settings.xy;

    // The small step keeps a border that lies on the edge of the pixel, at a whole ratio, from giving the pixel a share of its neighbor by rounding.
    vec2 border = floor(end - settings.xy * 1e-3);
    vec2 share = clamp((end - border) / settings.xy, 0.0, 1.0);
    share = mix(share, vec2(1.0), greaterThanEqual(share, vec2(0.999)));
    ivec2 second = ivec2(border);
    ivec2 first = second - ivec2(lessThan(share, vec2(1.0)));
    vec4 above = mix(read_light(ivec2(first.x, first.y)), read_light(ivec2(second.x, first.y)), share.x);
    vec4 below = mix(read_light(ivec2(first.x, second.y)), read_light(ivec2(second.x, second.y)), share.x);
    frag_color = mix(above, below, share.y);
}
@end

@fs scale3d_edges_fs
@include_block scale3d_inputs
@include_block scale3d_texels

// The twelve pixels of the view around the point, the four by four without their corners, and what they gather into.
struct Gathering {
    vec4 light;
    float weight;
};

// The light of a pixel weighs by its distance from the point, measured with the pixels along the edge closer and those across it farther. The weight is 1 at the point and 0 at the distance of one pixel and past 1.4 of them, and a little below 0 between the two, which keeps edges crisp.
void gather(inout Gathering sum, vec4 light, vec2 offset, vec2 across, vec2 reach) {
    float along = dot(offset, vec2(-across.y, across.x)) * reach.x;
    float beyond = dot(offset, across) * reach.y;
    float span = min(along * along + beyond * beyond, 2.0);
    float fade = 1.0 - 0.5 * span;
    float weight = (1.0 - span) * fade * fade;
    sum.light += light * weight;
    sum.weight += weight;
}

// Adds the slope of the luminance at a pixel to the products that give the direction in which the light changes most, which count a thin line by both its sides.
void add_slope(inout vec3 products, float share, float left, float right, float above, float below) {
    vec2 slope = vec2(right - left, below - above);
    products += vec3(slope.x * slope.x, slope.y * slope.y, slope.x * slope.y) * share;
}

void main() {
    vec2 place = gl_FragCoord.xy * settings.xy - 0.5;
    ivec2 base = ivec2(floor(place));
    vec2 part = place - vec2(base);
    vec4 b = compress_light(read_light(base + ivec2(0, -1)));
    vec4 c = compress_light(read_light(base + ivec2(1, -1)));
    vec4 e = compress_light(read_light(base + ivec2(-1, 0)));
    vec4 f = compress_light(read_light(base));
    vec4 g = compress_light(read_light(base + ivec2(1, 0)));
    vec4 h = compress_light(read_light(base + ivec2(2, 0)));
    vec4 i = compress_light(read_light(base + ivec2(-1, 1)));
    vec4 j = compress_light(read_light(base + ivec2(0, 1)));
    vec4 k = compress_light(read_light(base + ivec2(1, 1)));
    vec4 l = compress_light(read_light(base + ivec2(2, 1)));
    vec4 n = compress_light(read_light(base + ivec2(0, 2)));
    vec4 o = compress_light(read_light(base + ivec2(1, 2)));

    // The slopes at the four pixels around the point, each by its share of the point, give the direction across the edge and how much the light changes along that direction alone.
    float luma_f = find_luma(f);
    float luma_g = find_luma(g);
    float luma_j = find_luma(j);
    float luma_k = find_luma(k);
    vec3 products = vec3(0.0);
    add_slope(products, (1.0 - part.x) * (1.0 - part.y), find_luma(e), luma_g, find_luma(b), luma_j);
    add_slope(products, part.x * (1.0 - part.y), luma_f, find_luma(h), find_luma(c), luma_k);
    add_slope(products, (1.0 - part.x) * part.y, find_luma(i), luma_k, luma_f, find_luma(n));
    add_slope(products, part.x * part.y, luma_j, find_luma(l), luma_g, find_luma(o));
    float total = products.x + products.y;
    float difference = products.x - products.y;
    float spread = sqrt(difference * difference + 4.0 * products.z * products.z);
    vec2 across = spread > 1e-7 ? (difference >= 0.0 ? vec2(spread + difference, 2.0 * products.z) : vec2(2.0 * products.z, spread - difference)) : vec2(1.0, 0.0);
    across = normalize(across);

    // A clear edge reaches twice as far along itself and, where it runs diagonally, takes the pixels across it from as far as their corners lie, while the noise of a flat surface keeps the round filter.
    float edge = spread / (total + 1.0 / 1024.0);
    vec2 reach = mix(vec2(1.0), vec2(0.5, 1.0 / max(abs(across.x), abs(across.y))), edge);
    Gathering sum = Gathering(vec4(0.0), 0.0);
    gather(sum, b, vec2(0.0, -1.0) - part, across, reach);
    gather(sum, c, vec2(1.0, -1.0) - part, across, reach);
    gather(sum, e, vec2(-1.0, 0.0) - part, across, reach);
    gather(sum, f, vec2(0.0, 0.0) - part, across, reach);
    gather(sum, g, vec2(1.0, 0.0) - part, across, reach);
    gather(sum, h, vec2(2.0, 0.0) - part, across, reach);
    gather(sum, i, vec2(-1.0, 1.0) - part, across, reach);
    gather(sum, j, vec2(0.0, 1.0) - part, across, reach);
    gather(sum, k, vec2(1.0, 1.0) - part, across, reach);
    gather(sum, l, vec2(2.0, 1.0) - part, across, reach);
    gather(sum, n, vec2(0.0, 2.0) - part, across, reach);
    gather(sum, o, vec2(1.0, 2.0) - part, across, reach);

    // The four pixels around the point bound the light, so no edge gains a ring.
    vec4 low = min(min(f, g), min(j, k));
    vec4 high = max(max(f, g), max(j, k));
    frag_color = expand_light(clamp(sum.light / sum.weight, low, high));
}
@end

@fs scale3d_sharpen_fs
@include_block scale3d_inputs
@include_block scale3d_texels

// Each pixel moves away from its four neighbors by the room that the least and the most light around it leave to black and to white, so soft detail gains contrast while a hard edge, which has it already, gains no ring.
void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    vec4 middle = compress_light(read_light(texel));
    vec4 above = compress_light(read_light(texel + ivec2(0, -1)));
    vec4 left = compress_light(read_light(texel + ivec2(-1, 0)));
    vec4 right = compress_light(read_light(texel + ivec2(1, 0)));
    vec4 below = compress_light(read_light(texel + ivec2(0, 1)));
    vec3 low = min(middle.rgb, min(min(above.rgb, below.rgb), min(left.rgb, right.rgb)));
    vec3 high = max(middle.rgb, max(max(above.rgb, below.rgb), max(left.rgb, right.rgb)));
    vec3 room = sqrt(clamp(min(low, 1.0 - high) / max(high, vec3(1.0 / 4096.0)), 0.0, 1.0));
    float weight = -0.2 * settings.w * min(room.r, min(room.g, room.b));
    vec3 sum = middle.rgb + (above.rgb + left.rgb + right.rgb + below.rgb) * weight;
    vec3 sharpened = clamp(sum / (1.0 + 4.0 * weight), vec3(0.0), vec3(1.0 - 1.0 / 65536.0));
    frag_color = expand_light(vec4(sharpened, middle.a));
}
@end

@program scale3d stereo3d_vs scale3d_fs
@variants scale3d [stereo]

@program scale3d_nearest stereo3d_vs scale3d_nearest_fs
@variants scale3d_nearest [stereo]

@program scale3d_edges stereo3d_vs scale3d_edges_fs
@variants scale3d_edges [stereo]

@program scale3d_sharpen stereo3d_vs scale3d_sharpen_fs
@variants scale3d_sharpen [stereo]
