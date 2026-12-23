// The shading rates of a 3D view, a byte for each tile of its pixels, which the pass of its surfaces shades by. The program `shadingrate3d` follows each tile to where its surface lay in the frame before and measures, along each side, how much of the light there two neighbors would lose if one shading covered both. A side whose loss stays under the contrast that the camera allows shades at half its rate, and motion hides detail along its direction, so the loss counts less the faster the tile moves. A tile that lay outside the view or whose surfaces part from each other shades at the whole rate, and so does each tile once in sixteen frames, since light that one shading covers hides the detail that a new surface brings. The rate of a tile holds the exponent of its width from the third bit on and the one of its height in the two lowest bits, four tiles in each word of a buffer.
@cs shadingrate3d_cs
layout(local_size_x=8, local_size_y=8) in;

// The size of the view in pixels, the side of a tile in pixels and the frame of the turn of the tiles, or -1 for a frame without it, then the tiles along each side and the words from one row of tiles to the next, and the contrast that the camera allows with the exposure of the view.
layout(binding=0) uniform shadingrate3d_params {
    ivec4 rate_view;
    ivec4 rate_tiles;
    vec4 rate_settings;
};

layout(binding=0) buffer shadingrate3d_rates {
    uint tile_rates[];
};

@sampler_type rate_sampler nonfiltering
layout(binding=0) uniform texture2D previous_light;
layout(binding=1) uniform texture2D motion_image;
layout(binding=0) uniform sampler rate_sampler;

// The weights of the luminance of linear light, the light of a dark screen that hides small contrasts beside it, the most pixels that the surfaces of a tile part by in a frame, and the frames in which every tile shades once at the whole rate.
const vec3 kLuminance = vec3(0.2126, 0.7152, 0.0722);
const float kSurround = 0.02;
const float kParting = 2.0;
const int kTurn = 16;

vec2 read_motion(ivec2 pixel) {
    return texelFetch(sampler2D(motion_image, rate_sampler), clamp(pixel, ivec2(0), rate_view.xy - 1), 0).xy;
}

vec3 read_light(ivec2 pixel) {
    return texelFetch(sampler2D(previous_light, rate_sampler), clamp(pixel, ivec2(0), rate_view.xy - 1), 0).rgb * rate_settings.y;
}

float measure_loss(vec3 light, vec3 other) {
    return dot(abs(light - other), kLuminance);
}

// The light of a pair that one shading covered holds no difference, so the light two pixels away, at half its difference, keeps a slope as steep as it is at both rates and no tile swings between them.
vec2 measure_tile(ivec2 origin, out float brightness) {
    int side = rate_view.z;
    int count = min(side / 2, 8);
    int spacing = side / count;
    vec2 sums = vec2(0.0);
    vec2 slopes = vec2(0.0);
    brightness = 0.0;
    for (int row = 0; row < count; ++row) {
        for (int column = 0; column < count; ++column) {
            ivec2 pixel = origin + ivec2(column, row) * spacing;
            vec3 light = read_light(pixel);
            vec2 near = vec2(measure_loss(light, read_light(pixel + ivec2(1, 0))), measure_loss(light, read_light(pixel + ivec2(0, 1))));
            vec2 far = 0.5 * vec2(measure_loss(light, read_light(pixel + ivec2(2, 0))), measure_loss(light, read_light(pixel + ivec2(0, 2))));
            sums += near * near;
            slopes += far * far;
            brightness += dot(light, kLuminance);
        }
    }

    float samples = float(count * count);
    brightness /= samples;
    return sqrt(max(sums, slopes) / samples);
}

uint find_rate(ivec2 tile) {
    if (rate_view.w >= 0 && (tile.x * 5 + tile.y * 3 + rate_view.w) % kTurn == 0) {
        return 0u;
    }

    int side = rate_view.z;
    ivec2 origin = tile * side;
    ivec2 last = min(origin + side, rate_view.xy) - 1;
    vec2 motion = read_motion((origin + last) / 2);
    vec2 parted = abs(read_motion(origin) - motion);
    parted = max(parted, abs(read_motion(last) - motion));
    parted = max(parted, abs(read_motion(ivec2(last.x, origin.y)) - motion));
    parted = max(parted, abs(read_motion(ivec2(origin.x, last.y)) - motion));

    ivec2 previous = origin - ivec2(floor(motion + 0.5));
    bool outside = any(lessThan(previous, ivec2(0))) || any(greaterThan(previous + last - origin, rate_view.xy - 1));
    if (outside || max(parted.x, parted.y) > kParting) {
        return 0u;
    }

    float brightness;
    vec2 loss = measure_tile(previous, brightness) / max(abs(motion), vec2(1.0));
    float allowed = rate_settings.x * (brightness + kSurround);
    return (loss.x <= allowed ? 4u : 0u) | (loss.y <= allowed ? 1u : 0u);
}

void main() {
    ivec2 word = ivec2(gl_GlobalInvocationID.xy);
    if (word.x * 4 >= rate_tiles.x || word.y >= rate_tiles.y) {
        return;
    }

    uint rates = 0u;
    for (int index = 0; index < 4; ++index) {
        ivec2 tile = ivec2(word.x * 4 + index, word.y);
        if (tile.x < rate_tiles.x) {
            rates |= find_rate(tile) << uint(index * 8);
        }
    }

    tile_rates[word.y * rate_tiles.z + word.x] = rates;
}
@end

@program shadingrate3d shadingrate3d_cs
