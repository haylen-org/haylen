// The programs that keep the tiles of the shadow atlas of 3D: `shadowtiles3d_clear` sets a tile to the farthest depth before its casters draw into it, since the atlas keeps the tiles that did not change from frame to frame, `shadowtiles3d_white` sets the part of a tile in the transmittance map to white and the farthest depth before its transparent casters draw into it, `shadowtiles3d_blur` blurs the moments of the depths of a tile of a variance filter along one direction, and `shadowtiles3d_depths`, `shadowtiles3d_blocks` and `shadowtiles3d_pyramid` build the pyramid of the depths of a tile of the percentage-closer soft shadows. A block of the pyramid keeps the nearest and the farthest distance of its texels from the light, as shares of the farthest distance of the tile that a cascade counts back from its far end, and the mean and the mean square of the distances between them. The first level has `n` blocks on a side, and beside it the later ones stand under each other, each half as large as the one before.
@include haylen/screen.glsl
@include haylen/3d/halves3d.glsl
@vs shadowtiles3d_clear_vs
// The depth that the clear writes, the farthest of clip space, in its first number.
layout(binding=0) uniform shadowtiles3d_clear_params {
    vec4 clear_depth;
};

void main() {
    // A single triangle covers the viewport, which the renderer sets to the tile it clears.
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, clear_depth.x, 1.0);
}
@end

@fs shadowtiles3d_clear_fs
void main() {
}
@end

@fs shadowtiles3d_white_fs
out vec4 frag_transmittance;

void main() {
    // The triangle lies at the farthest depth, which the fragment keeps beside the light that passes whole.
    frag_transmittance = vec4(1.0, 1.0, 1.0, gl_FragCoord.z);
}
@end

@fs shadowtiles3d_blur_fs
@include_block haylen_halves3d

// The blur of the moments of a tile along one direction: the step between two lookups in texels, the radius of the blur in texels in the third number and 1 in the fourth for the moments of the variance filter, which keep each moment in two parts, and the first pixel of the tile in the image it writes, in the rows of the device, in the settings.
layout(binding=0) uniform shadowtiles3d_blur_params {
    vec4 blur_settings;
    vec4 blur_origin;
};

@sampler_type moments_sampler nonfiltering
layout(binding=0) uniform texture2D moments_source;
layout(binding=0) uniform sampler moments_sampler;

out vec4 frag_moments;

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy - blur_origin.xy);
    ivec2 last = textureSize(sampler2D(moments_source, moments_sampler), 0) - 1;
    ivec2 step = ivec2(blur_settings.xy);
    float radius = blur_settings.z;
    int reach = int(ceil(radius));

    // The weights fall as a Gaussian whose deviation is half the radius, and the lookups past the edge of the tile repeat its edge.
    float spread = max(radius * 0.5, 0.5);
    vec4 sum = texelFetch(sampler2D(moments_source, moments_sampler), clamp(pixel, ivec2(0), last), 0);
    float total = 1.0;
    for (int index = 1; index <= 8; ++index) {
        if (index > reach) {
            break;
        }

        float weight = exp(-float(index * index) / (2.0 * spread * spread));
        vec4 ahead = texelFetch(sampler2D(moments_source, moments_sampler), clamp(pixel + step * index, ivec2(0), last), 0);
        vec4 behind = texelFetch(sampler2D(moments_source, moments_sampler), clamp(pixel - step * index, ivec2(0), last), 0);
        sum += weight * (ahead + behind);
        total += 2.0 * weight;
    }
    vec4 blurred = sum / total;
    if (blur_settings.w < 0.5) {
        frag_moments = blurred;
        return;
    }

    // The parts of each moment add up, and the sum splits again into the half float nearest to it and what that half float misses.
    vec2 moments = blurred.xy + blurred.zw;
    vec2 nearest = haylen_nearest_halves(moments);
    frag_moments = vec4(nearest, moments - nearest);
}
@end

@fs shadowtiles3d_depths_fs
@include_block haylen_halves3d

// The first level of the pyramid from the depths of the tile: the first texel of the tile in the atlas and the texels on a side of a block, the first pixel of the level, and the two numbers that turn a depth into a share of the farthest distance, with 1 for the perspective of a spot or point light and 0 for a cascade.
layout(binding=0) uniform shadowtiles3d_depths_params {
    vec4 depths_source;
    vec4 depths_origin;
    vec4 depths_reach;
};

@sample_type depths_atlas depth
@sampler_type depths_sampler nonfiltering
layout(binding=0) uniform texture2D depths_atlas;
layout(binding=0) uniform sampler depths_sampler;

out vec4 frag_block;

float read_reach(ivec2 texel) {
    float depth = texelFetch(sampler2D(depths_atlas, depths_sampler), texel, 0).r;
    return depths_reach.z > 0.5 ? min(depths_reach.y / (depth - depths_reach.x), 1.0) : abs(depth - depths_reach.x) - 1.0;
}

void main() {
    int side = int(depths_source.z);
    ivec2 corner = ivec2(depths_source.xy) + ivec2(gl_FragCoord.xy - depths_origin.xy) * side;

    // The sums count from the first texel, so a block of close distances keeps their differences.
    float start = read_reach(corner);
    float nearest = start;
    float farthest = start;
    float sum = 0.0;
    float squares = 0.0;
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            float reach = read_reach(corner + ivec2(x, y));
            float past = reach - start;
            nearest = min(nearest, reach);
            farthest = max(farthest, reach);
            sum += past;
            squares += past * past;
        }
    }

    // The mean and the mean square run between the ends as the half floats of the block keep them.
    vec2 ends = haylen_nearest_halves(vec2(nearest, farthest));
    float spread = ends.y - ends.x;
    if (spread <= 0.0) {
        frag_block = vec4(ends, 1.0, 1.0);
        return;
    }

    float count = float(side * side);
    float mean = sum / count;
    float shift = start - ends.x;
    float square = squares / count + 2.0 * shift * mean + shift * shift;
    frag_block = vec4(ends, clamp(vec2((mean + shift) / spread, square / (spread * spread)), 0.0, 1.0));
}
@end

@fs shadowtiles3d_blocks_fs
// A later level from an earlier one: the first block of the earlier level and its blocks along a block of the later one, and the first pixel of the later level.
layout(binding=0) uniform shadowtiles3d_blocks_params {
    vec4 blocks_source;
    vec4 blocks_origin;
};

@sampler_type blocks_sampler nonfiltering
layout(binding=0) uniform texture2D blocks_image;
layout(binding=0) uniform sampler blocks_sampler;

out vec4 frag_block;

void main() {
    int side = int(blocks_source.z);
    ivec2 corner = ivec2(blocks_source.xy) + ivec2(gl_FragCoord.xy - blocks_origin.xy) * side;
    vec2 ends = vec2(1.0, -1.0);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            vec4 block = texelFetch(sampler2D(blocks_image, blocks_sampler), corner + ivec2(x, y), 0);
            ends = vec2(min(ends.x, block.x), max(ends.y, block.y));
        }
    }

    float spread = ends.y - ends.x;
    if (spread <= 0.0) {
        frag_block = vec4(ends, 1.0, 1.0);
        return;
    }

    // Each block moves its mean and its mean square from its own ends to those of the larger one.
    vec2 sum = vec2(0.0);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            vec4 block = texelFetch(sampler2D(blocks_image, blocks_sampler), corner + ivec2(x, y), 0);
            float start = (block.x - ends.x) / spread;
            float length = (block.y - block.x) / spread;
            sum += vec2(start + length * block.z, start * start + 2.0 * start * length * block.z + length * length * block.w);
        }
    }
    frag_block = vec4(ends, sum / float(side * side));
}
@end

@fs shadowtiles3d_pyramid_fs
// The whole pyramid of a tile from the two images that its levels took turns in: the first pixel of the pyramid in those images and the blocks on a side of its first level, and its first pixel in the layer of the moments.
layout(binding=0) uniform shadowtiles3d_pyramid_params {
    vec4 pyramid_source;
    vec4 pyramid_origin;
};

@sampler_type pyramid_sampler nonfiltering
layout(binding=0) uniform texture2D pyramid_even;
layout(binding=1) uniform texture2D pyramid_odd;
layout(binding=0) uniform sampler pyramid_sampler;

out vec4 frag_block;

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy - pyramid_origin.xy);
    ivec2 texel = pixel + ivec2(pyramid_source.xy);
    int across = int(pyramid_source.z);

    // The second and the third level lie in the second image, and every other one in the first.
    bool odd = pixel.x >= across && pixel.y * 4 < across * 3;
    frag_block = odd ? texelFetch(sampler2D(pyramid_odd, pyramid_sampler), texel, 0) : texelFetch(sampler2D(pyramid_even, pyramid_sampler), texel, 0);
}
@end

@program shadowtiles3d_clear shadowtiles3d_clear_vs shadowtiles3d_clear_fs
@program shadowtiles3d_white shadowtiles3d_clear_vs shadowtiles3d_white_fs
@program shadowtiles3d_blur screen_vs shadowtiles3d_blur_fs
@program shadowtiles3d_depths screen_vs shadowtiles3d_depths_fs
@program shadowtiles3d_blocks screen_vs shadowtiles3d_blocks_fs
@program shadowtiles3d_pyramid screen_vs shadowtiles3d_pyramid_fs
