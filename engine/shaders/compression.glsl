// Encodes the pixels of one mip level of a flat texture into the blocks of 4 by 4 pixels of a compressed format, one invocation for each block, which `TextureCompressor` copies into the texture that samples them.
// Each program serves the formats that share their kind of block: BC1 and BC3, BC4 and BC5, BC6H, BC7, ETC2 with and without alpha, EAC of one and two channels, and ASTC of 4 by 4 pixels.
@include haylen/tone.glsl

@block compression_run
@include_block haylen_encode

@sample_type compression_image unfilterable_float
@sampler_type compression_sampler nonfiltering

// The mip level and its width and height in pixels, with the words of a block in the last number.
// The blocks along the level, the first word that the level writes, and the words from one row of blocks to the next.
// Whether the colors are multiplied by their alpha, whether they are linear light that the blocks hold encoded with the curve of sRGB, whether the blocks hold the alpha, and the first row of blocks that the dispatch encodes.
layout(binding=0) uniform compression_params {
    ivec4 run_level;
    ivec4 run_blocks;
    ivec4 run_modes;
};

layout(binding=0) uniform texture2D compression_image;
layout(binding=0) uniform sampler compression_sampler;

layout(binding=0) buffer compression_target {
    uint run_target[];
};

// The pixels of the block in rows from the top, and the words that its encoder fills.
vec4 block_pixels[16];
uvec4 block_words;

// A block at the edge of a level whose size is no multiple of 4 repeats the last pixels.
vec4 readTexel(ivec2 place) {
    vec4 texel = texelFetch(sampler2D(compression_image, compression_sampler), min(place, run_level.yz - 1), run_level.x);
    if (run_modes.x != 0) {
        texel.rgb /= max(texel.a, 0.0001);
    }

    return texel;
}

void readColors(ivec2 block) {
    for (int index = 0; index < 16; ++index) {
        vec4 color = clamp(readTexel(block * 4 + ivec2(index & 3, index >> 2)), 0.0, 1.0);
        if (run_modes.y != 0) {
            color.rgb = haylen_encode_srgb(color.rgb);
        }

        block_pixels[index] = vec4(color.rgb, run_modes.z != 0 ? color.a : 1.0);
    }
}

bool startBlock(ivec2 block) {
    block_words = uvec4(0u);
    return block.x < run_blocks.x && block.y < run_blocks.y;
}

void writeBlock(ivec2 block) {
    int first = run_blocks.z + block.y * run_blocks.w + block.x * run_level.w;
    for (int word = 0; word < run_level.w; ++word) {
        run_target[first + word] = block_words[word];
    }
}

// Adds a value to every word at once, from its place in each one: below 0 only its upper bits reach the word, and from 32 on none. No word is found by a number that a loop computes, which the compiler of Direct3D would have to follow through every turn.
void addBits(ivec4 places, int count, uint value) {
    uvec4 starts = uvec4(greaterThanEqual(places, ivec4(0))) * uvec4(lessThan(places, ivec4(32)));
    uvec4 carries = uvec4(lessThan(places, ivec4(0))) * uvec4(greaterThan(places + count, ivec4(0)));
    block_words |= starts * (uvec4(value) << uvec4(places & 31)) | carries * (uvec4(value) >> uvec4(-places & 31));
}

// Writes the bits of a number from a bit of the block, its lowest bit first.
void putBits(int offset, int count, uint value) {
    addBits(ivec4(offset) - ivec4(0, 32, 64, 96), count, value);
}
@end

@block compression_line
// Finds the two ends of the line that runs closest to some of the pixels, one bit for each, along the direction in which they spread most, inside the values that a block holds.
void findLine(uint pixels, out vec4 low, out vec4 high) {
    vec4 mean = vec4(0.0);
    float count = 0.0;
    for (int index = 0; index < 16; ++index) {
        if ((pixels >> uint(index) & 1u) != 0u) {
            mean += block_pixels[index];
            count += 1.0;
        }
    }

    mean /= count;
    vec4 axis = vec4(0.0);
    float farthest = 0.0;
    for (int index = 0; index < 16; ++index) {
        vec4 offset = (pixels >> uint(index) & 1u) != 0u ? block_pixels[index] - mean : vec4(0.0);
        float distance = dot(offset, offset);
        if (distance > farthest) {
            farthest = distance;
            axis = offset;
        }
    }

    low = mean;
    high = mean;
    if (farthest < 1e-10) {
        return;
    }

    for (int pass = 0; pass < 6; ++pass) {
        vec4 next = vec4(0.0);
        for (int index = 0; index < 16; ++index) {
            vec4 offset = (pixels >> uint(index) & 1u) != 0u ? block_pixels[index] - mean : vec4(0.0);
            next += offset * dot(offset, axis);
        }

        axis = next / max(length(next), 1e-20);
    }

    float least = 0.0;
    float most = 0.0;
    for (int index = 0; index < 16; ++index) {
        float place = (pixels >> uint(index) & 1u) != 0u ? dot(block_pixels[index] - mean, axis) : 0.0;
        least = min(least, place);
        most = max(most, place);
    }

    low = clamp(mean + axis * least, 0.0, 1.0);
    high = clamp(mean + axis * most, 0.0, 1.0);
}

// The sums of the least squares that move the ends of a line to where the weights of its pixels, from 0 at the low end to 1 at the high one, leave the smallest error.
float line_low;
float line_both;
float line_high;
vec4 line_lowSum;
vec4 line_highSum;

void startFit() {
    line_low = 0.0;
    line_both = 0.0;
    line_high = 0.0;
    line_lowSum = vec4(0.0);
    line_highSum = vec4(0.0);
}

void addFit(vec4 pixel, float weight) {
    float rest = 1.0 - weight;
    line_low += rest * rest;
    line_both += rest * weight;
    line_high += weight * weight;
    line_lowSum += pixel * rest;
    line_highSum += pixel * weight;
}

// Keeps the ends as they are when every pixel has one weight, which tells nothing about the line.
void finishFit(inout vec4 low, inout vec4 high) {
    float divisor = line_low * line_high - line_both * line_both;
    if (abs(divisor) < 1e-4) {
        return;
    }

    low = clamp((line_lowSum * line_high - line_highSum * line_both) / divisor, 0.0, 1.0);
    high = clamp((line_highSum * line_low - line_lowSum * line_both) / divisor, 0.0, 1.0);
}

float squareError(vec4 difference) {
    return dot(difference, difference);
}
@end

// BC1 and the colors of BC3: two colors of 5, 6 and 5 bits and two between them.
@block compression_bc_color
ivec3 expandColor(ivec3 color) {
    return ivec3((color.r << 3) | (color.r >> 2), (color.g << 2) | (color.g >> 4), (color.b << 3) | (color.b >> 2));
}

uint packColor(ivec3 color) {
    return uint((color.r << 11) | (color.g << 5) | color.b);
}

// The two numbers of a channel whose third nearer to the first comes closest to the value, among those around it.
ivec2 matchThird(float value, int levels) {
    int near = int(round(value * float(levels)));
    ivec2 best = ivec2(near);
    float error = 1e10;
    for (int first = max(near - 1, 0); first <= min(near + 1, levels); ++first) {
        for (int second = max(near - 1, 0); second <= min(near + 1, levels); ++second) {
            ivec2 whole = levels == 31 ? ivec2((first << 3) | (first >> 2), (second << 3) | (second >> 2)) : ivec2((first << 2) | (first >> 4), (second << 2) | (second >> 4));
            float reached = abs(float(2 * whole.x + whole.y) / 765.0 - value);
            if (reached < error) {
                error = reached;
                best = ivec2(first, second);
            }
        }
    }

    return best;
}

// The four colors order the larger color first, since the other order means three colors and black.
void putColors(ivec3 first, ivec3 second, uint indices, int bit) {
    uint left = packColor(first);
    uint right = packColor(second);
    if (left == right) {
        indices = 0u;
    } else if (left < right) {
        uint kept = left;
        left = right;
        right = kept;
        indices ^= 0x55555555u;
    }

    putBits(bit, 16, left);
    putBits(bit + 16, 16, right);
    putBits(bit + 32, 32, indices);
}

void encodeColor(int bit) {
    vec4 low;
    vec4 high;
    findLine(0xFFFFu, low, high);
    if (all(equal(ivec3(round(low.rgb * 255.0)), ivec3(round(high.rgb * 255.0))))) {
        ivec2 red = matchThird(low.r, 31);
        ivec2 green = matchThird(low.g, 63);
        ivec2 blue = matchThird(low.b, 31);
        putColors(ivec3(red.x, green.x, blue.x), ivec3(red.y, green.y, blue.y), 0xAAAAAAAAu, bit);
        return;
    }

    float least = 1e10;
    ivec3 bestFirst = ivec3(0);
    ivec3 bestSecond = ivec3(0);
    uint bestIndices = 0u;
    for (int pass = 0; pass < 3; ++pass) {
        ivec3 first = ivec3(round(low.rgb * vec3(31.0, 63.0, 31.0)));
        ivec3 second = ivec3(round(high.rgb * vec3(31.0, 63.0, 31.0)));
        vec3 start = vec3(expandColor(first)) / 255.0;
        vec3 end = vec3(expandColor(second)) / 255.0;
        float error = 0.0;
        uint indices = 0u;
        startFit();
        for (int index = 0; index < 16; ++index) {
            vec3 pixel = block_pixels[index].rgb;
            float closest = 1e10;
            uint chosen = 0u;
            for (int step = 0; step < 4; ++step) {
                vec3 difference = mix(start, end, float(step) / 3.0) - pixel;
                float distance = dot(difference, difference);
                if (distance < closest) {
                    closest = distance;
                    chosen = uint(step);
                }
            }

            error += closest;
            addFit(block_pixels[index], float(chosen) / 3.0);
            uint code = chosen == 0u ? 0u : (chosen == 3u ? 1u : chosen + 1u);
            indices |= code << (index * 2);
        }

        if (error < least) {
            least = error;
            bestFirst = first;
            bestSecond = second;
            bestIndices = indices;
        }

        finishFit(low, high);
    }

    putColors(bestFirst, bestSecond, bestIndices, bit);
}
@end

// BC4, each half of BC5 and the alpha of BC3: two numbers of 8 bits with six between them, or with four between them, 0 and 1.
@block compression_bc_channel
float readChannel(int index, int channel) {
    vec4 pixel = block_pixels[index];
    return (channel == 0 ? pixel.r : (channel == 1 ? pixel.g : pixel.a)) * 255.0;
}

void encodeChannel(int channel, int bit) {
    float least = 255.0;
    float most = 0.0;
    float innerLeast = 255.0;
    float innerMost = 0.0;
    for (int index = 0; index < 16; ++index) {
        float value = readChannel(index, channel);
        least = min(least, value);
        most = max(most, value);
        if (value >= 0.5 && value <= 254.5) {
            innerLeast = min(innerLeast, value);
            innerMost = max(innerMost, value);
        }
    }

    if (innerLeast > innerMost) {
        innerLeast = 0.0;
        innerMost = 255.0;
    }

    vec2 wide = round(vec2(most, least));
    vec2 narrow = round(vec2(innerLeast, innerMost));
    float wideError = 0.0;
    float narrowError = 0.0;
    uint wideCodes[16];
    uint narrowCodes[16];
    for (int index = 0; index < 16; ++index) {
        float value = readChannel(index, channel);
        float place = wide.x > wide.y ? clamp(round((wide.x - value) / (wide.x - wide.y) * 7.0), 0.0, 7.0) : 0.0;
        float reached = mix(wide.x, wide.y, place / 7.0) - value;
        wideError += reached * reached;
        int step = int(place);
        wideCodes[index] = step == 0 ? 0u : (step == 7 ? 1u : uint(step + 1));

        place = narrow.y > narrow.x ? clamp(round((value - narrow.x) / (narrow.y - narrow.x) * 5.0), 0.0, 5.0) : 0.0;
        reached = abs(mix(narrow.x, narrow.y, place / 5.0) - value);
        step = int(place);
        uint code = step == 0 ? 0u : (step == 5 ? 1u : uint(step + 1));
        if (value < reached) {
            reached = value;
            code = 6u;
        }

        if (255.0 - value < reached) {
            reached = 255.0 - value;
            code = 7u;
        }

        narrowError += reached * reached;
        narrowCodes[index] = code;
    }

    bool wider = wideError <= narrowError;
    vec2 ends = wider ? wide : narrow;
    putBits(bit, 8, uint(ends.x));
    putBits(bit + 8, 8, uint(ends.y));
    for (int index = 0; index < 16; ++index) {
        putBits(bit + 16 + index * 3, 3, wider ? wideCodes[index] : narrowCodes[index]);
    }
}
@end

// The colors of BC1, after the alpha in the first 8 bytes of a block of BC3.
@cs compression_bc_color_cs
@include_block compression_run
@include_block compression_line
@include_block compression_bc_color
@include_block compression_bc_channel
layout(local_size_x=8, local_size_y=8) in;

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    readColors(block);
    if (run_level.w == 4) {
        encodeChannel(3, 0);
        for (int index = 0; index < 16; ++index) {
            block_pixels[index].a = 1.0;
        }
    }

    encodeColor(run_level.w == 4 ? 64 : 0);
    writeBlock(block);
}
@end

@cs compression_bc_channel_cs
@include_block compression_run
@include_block compression_bc_channel
layout(local_size_x=8, local_size_y=8) in;

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    readColors(block);
    encodeChannel(0, 0);
    if (run_level.w == 4) {
        encodeChannel(1, 64);
    }

    writeBlock(block);
}
@end

// The indices of 4 bits that BC6H and BC7 place between the two ends of a block.
@block compression_steps
uint block_steps[16];

float getWeight(int step) {
    return float((step * 128 + 15) / 30);
}

// The step whose weight brings the line closest to the pixel. The weights lie almost evenly, so the nearest even step or one beside it is the closest.
int findStep(vec4 pixel, vec4 start, vec4 end) {
    vec4 line = end - start;
    float place = clamp(dot(pixel - start, line) / max(dot(line, line), 1e-20), 0.0, 1.0);
    return int(round(place * 15.0));
}

// The highest bit of the first index is not in the block, so it must be 0, which the ends in the other order give.
bool turnsSteps() {
    if (block_steps[0] < 8u) {
        return false;
    }

    for (int index = 0; index < 16; ++index) {
        block_steps[index] = 15u - block_steps[index];
    }

    return true;
}

void putSteps() {
    putBits(65, 3, block_steps[0]);
    for (int index = 1; index < 16; ++index) {
        putBits(64 + index * 4, 4, block_steps[index]);
    }
}
@end

// BC6H without a sign: two ends of 10 bits for each channel in its mode of one line, over the bits of half floats, whose steps are even to the eye.
@cs compression_bc_light_cs
@include_block compression_run
@include_block compression_line
@include_block compression_steps
layout(local_size_x=8, local_size_y=8) in;

const float kLargestHalf = 31743.0;

float readHalf(float value) {
    return float(packHalf2x16(vec2(clamp(value, 0.0, 65504.0), 0.0)) & 0xFFFFu) / kLargestHalf;
}

// What the 10 bits of an end stand for, out of the largest half float.
vec3 expandEnd(uvec3 end) {
    vec3 whole = vec3((end * 65536u + 32768u) >> 10u);
    whole = mix(whole, vec3(65535.0), vec3(equal(end, uvec3(1023u))));
    return mix(whole, vec3(0.0), vec3(equal(end, uvec3(0u)))) * 31.0 / 64.0 / kLargestHalf;
}

uvec3 quantizeEnd(vec3 end) {
    return uvec3(clamp(end * kLargestHalf * 64.0 / 31.0 / 64.0, 0.0, 1023.0));
}

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    for (int index = 0; index < 16; ++index) {
        vec4 texel = readTexel(block * 4 + ivec2(index & 3, index >> 2));
        block_pixels[index] = vec4(readHalf(texel.r), readHalf(texel.g), readHalf(texel.b), 0.0);
    }

    vec4 low;
    vec4 high;
    findLine(0xFFFFu, low, high);

    float least = 1e10;
    uvec3 bestFirst = uvec3(0u);
    uvec3 bestSecond = uvec3(0u);
    uint bestSteps[16];
    for (int pass = 0; pass < 3; ++pass) {
        uvec3 first = quantizeEnd(low.rgb);
        uvec3 second = quantizeEnd(high.rgb);
        vec4 start = vec4(expandEnd(first), 0.0);
        vec4 end = vec4(expandEnd(second), 0.0);
        float error = 0.0;
        startFit();
        for (int index = 0; index < 16; ++index) {
            int step = findStep(block_pixels[index], start, end);
            float weight = getWeight(step) / 64.0;
            block_steps[index] = uint(step);
            error += squareError(mix(start, end, weight) - block_pixels[index]);
            addFit(block_pixels[index], weight);
        }

        if (error < least) {
            least = error;
            bestFirst = first;
            bestSecond = second;
            bestSteps = block_steps;
        }

        finishFit(low, high);
    }

    block_steps = bestSteps;
    if (turnsSteps()) {
        uvec3 kept = bestFirst;
        bestFirst = bestSecond;
        bestSecond = kept;
    }

    putBits(0, 5, 3u);
    for (int channel = 0; channel < 3; ++channel) {
        putBits(5 + channel * 10, 10, bestFirst[channel]);
        putBits(35 + channel * 10, 10, bestSecond[channel]);
    }

    putSteps();
    writeBlock(block);
}
@end

// The blocks of BC7 without alpha whose pixels lie along two lines, such as an edge between two materials: one of 64 patterns splits the pixels in two parts, each with two ends of 6 bits for each channel, one more bit that both ends share and 8 steps between them.
@block compression_pairs
// The pixels of the second part of each pattern, one bit for each, two patterns in each number.
const uint kPatterns[32] = uint[32](0x8888CCCCu, 0xECC8EEEEu, 0xFEECC880u, 0xEC80FEC8u, 0xFFECC800u, 0xE800FE80u, 0xFF00FFE8u, 0xF000FFF0u, 0x008EF710u, 0x08CE7100u, 0x7310008Cu, 0x8CCE3100u, 0x3110088Cu, 0x366C6666u, 0x0FF017E8u, 0x399C718Eu, 0xF0F0AAAAu, 0x33CC5A5Au, 0x55AA3C3Cu, 0xA55A9696u, 0x13C873CEu, 0x3BDC324Cu, 0xC33C6996u, 0x06609966u, 0x04E40272u, 0x27204E40u, 0x936CC936u, 0x639C39C6u, 0x9CC69336u, 0xE718817Eu, 0x0FCCCCF0u, 0xEE227744u);

// The pixel of the second part whose index lacks its highest bit, 2 bits for each pattern that pick one of the four pixels that it can be.
const uint kAnchors[4] = uint[4](0x00000000u, 0x5A592964u, 0xC15909B0u, 0x140050B7u);
const int kAnchorPixels[4] = int[4](15, 2, 8, 6);

// How many of the patterns that lie closest to two lines encode in full.
const int kTriedPatterns = 2;

struct Part {
    uvec3 first;
    uvec3 last;
    uint low;
};

uint part_steps[16];

uint getPattern(int pattern) {
    return kPatterns[pattern >> 1] >> uint((pattern & 1) * 16) & 0xFFFFu;
}

int getAnchor(int pattern) {
    return kAnchorPixels[kAnchors[pattern >> 4] >> uint((pattern & 15) * 2) & 3u];
}

// How far pixels lie from the line closest to them, from their count, their sum, the sums of their squares and those of the products of red and green, red and blue, and green and blue.
float measureSpread(float count, vec3 sum, vec3 squares, vec3 products) {
    vec3 mean = sum / count;
    vec3 own = squares - sum * mean;
    vec3 joint = products - sum.rrg * mean.gbb;
    vec3 red = vec3(own.r, joint.x, joint.y);
    vec3 green = vec3(joint.x, own.g, joint.z);
    vec3 blue = vec3(joint.y, joint.z, own.b);
    vec3 axis = own.r >= own.g && own.r >= own.b ? red : (own.g >= own.b ? green : blue);
    for (int pass = 0; pass < 4; ++pass) {
        axis /= max(max(abs(axis.r), max(abs(axis.g), abs(axis.b))), 1e-20);
        axis = vec3(dot(red, axis), dot(green, axis), dot(blue, axis));
    }

    float size = dot(axis, axis);
    float along = size > 1e-20 ? dot(axis, vec3(dot(red, axis), dot(green, axis), dot(blue, axis))) / size : 0.0;
    return own.r + own.g + own.b - along;
}

// The patterns whose two parts lie closest to a line each, the closest one first.
ivec2 findPatterns() {
    vec3 wholeSum = vec3(0.0);
    vec3 wholeSquares = vec3(0.0);
    vec3 wholeProducts = vec3(0.0);
    for (int index = 0; index < 16; ++index) {
        vec3 pixel = block_pixels[index].rgb;
        wholeSum += pixel;
        wholeSquares += pixel * pixel;
        wholeProducts += pixel.rrg * pixel.gbb;
    }

    ivec2 found = ivec2(0);
    vec2 least = vec2(1e10);
    for (int pattern = 0; pattern < 64; ++pattern) {
        uint pixels = getPattern(pattern);
        float count = 0.0;
        vec3 sum = vec3(0.0);
        vec3 squares = vec3(0.0);
        vec3 products = vec3(0.0);
        for (int index = 0; index < 16; ++index) {
            if ((pixels >> uint(index) & 1u) != 0u) {
                vec3 pixel = block_pixels[index].rgb;
                count += 1.0;
                sum += pixel;
                squares += pixel * pixel;
                products += pixel.rrg * pixel.gbb;
            }
        }

        float spread = measureSpread(count, sum, squares, products) + measureSpread(16.0 - count, wholeSum - sum, wholeSquares - squares, wholeProducts - products);
        if (spread < least.x) {
            least = vec2(spread, least.x);
            found = ivec2(pattern, found.x);
        } else if (spread < least.y) {
            least.y = spread;
            found.y = pattern;
        }
    }

    return found;
}

vec3 expandPart(uvec3 end, uint low) {
    uvec3 whole = end * 2u + low;
    return vec3(whole * 2u + (whole >> 6u)) / 255.0;
}

float getPartWeight(int step) {
    return float((step * 128 + 7) / 14) / 64.0;
}

float encodePart(uint pixels, out Part part) {
    vec4 low;
    vec4 high;
    findLine(pixels, low, high);
    float least = 1e10;
    for (int pass = 0; pass < 2; ++pass) {
        vec4 start = low;
        vec4 end = high;
        for (uint bit = 0u; bit < 2u; ++bit) {
            uvec3 first = uvec3(clamp(round((start.rgb * 127.0 - float(bit)) / 2.0), 0.0, 63.0));
            uvec3 last = uvec3(clamp(round((end.rgb * 127.0 - float(bit)) / 2.0), 0.0, 63.0));
            vec3 from = expandPart(first, bit);
            vec3 line = expandPart(last, bit) - from;
            float error = 0.0;
            uint steps[16];
            startFit();
            for (int index = 0; index < 16; ++index) {
                steps[index] = 0u;
                if ((pixels >> uint(index) & 1u) == 0u) {
                    continue;
                }

                vec3 pixel = block_pixels[index].rgb;
                int step = int(round(clamp(dot(pixel - from, line) / max(dot(line, line), 1e-20), 0.0, 1.0) * 7.0));
                float weight = getPartWeight(step);
                vec3 difference = from + line * weight - pixel;
                steps[index] = uint(step);
                error += dot(difference, difference);
                addFit(block_pixels[index], weight);
            }

            if (error < least) {
                least = error;
                part = Part(first, last, bit);
                part_steps = steps;
                low = start;
                high = end;
                finishFit(low, high);
            }
        }
    }

    return least;
}

// The highest bit of the index of one pixel of each part is not in the block, so the ends of a part whose pixel needs it change places.
void turnPart(uint pixels, int anchor, inout Part part, inout uint steps[16]) {
    if (steps[anchor] < 4u) {
        return;
    }

    uvec3 kept = part.first;
    part.first = part.last;
    part.last = kept;
    for (int index = 0; index < 16; ++index) {
        if ((pixels >> uint(index) & 1u) != 0u) {
            steps[index] = 7u - steps[index];
        }
    }
}

// Writes the block with two lines and tells it, or leaves the block empty where no pattern comes closer than the error of the block with one line.
bool encodePairs(float least) {
    int bestPattern = -1;
    Part bestLeft;
    Part bestRight;
    uint bestSteps[16];
    ivec2 patterns = findPatterns();
    for (int tried = 0; tried < kTriedPatterns; ++tried) {
        uint pixels = getPattern(patterns[tried]);
        Part left;
        Part right;
        float error = encodePart(~pixels & 0xFFFFu, left);
        uint leftSteps[16] = part_steps;
        error += encodePart(pixels, right);
        if (error < least) {
            least = error;
            bestPattern = patterns[tried];
            bestLeft = left;
            bestRight = right;
            for (int index = 0; index < 16; ++index) {
                bestSteps[index] = leftSteps[index] | part_steps[index];
            }
        }
    }

    if (bestPattern < 0) {
        return false;
    }

    uint pixels = getPattern(bestPattern);
    int anchor = getAnchor(bestPattern);
    turnPart(~pixels & 0xFFFFu, 0, bestLeft, bestSteps);
    turnPart(pixels, anchor, bestRight, bestSteps);

    putBits(0, 2, 2u);
    putBits(2, 6, uint(bestPattern));
    for (int channel = 0; channel < 3; ++channel) {
        putBits(8 + channel * 24, 6, bestLeft.first[channel]);
        putBits(14 + channel * 24, 6, bestLeft.last[channel]);
        putBits(20 + channel * 24, 6, bestRight.first[channel]);
        putBits(26 + channel * 24, 6, bestRight.last[channel]);
    }

    putBits(80, 1, bestLeft.low);
    putBits(81, 1, bestRight.low);
    int bit = 82;
    for (int index = 0; index < 16; ++index) {
        int width = index == 0 || index == anchor ? 2 : 3;
        putBits(bit, width, bestSteps[index]);
        bit += width;
    }

    return true;
}
@end

// BC7 in its mode of one line through four channels: two ends of 7 bits for each channel with one more bit that the channels of an end share. A block without alpha takes two lines where they come closer.
@cs compression_bc_smooth_cs
@include_block compression_run
@include_block compression_line
@include_block compression_steps
@include_block compression_pairs
layout(local_size_x=8, local_size_y=8) in;

// The error of a block that one line already holds, half a step of 8 bits in each channel of its pixels.
const float kCloseError = 48.0 * 0.25 / (255.0 * 255.0);

// The end of 8 bits a channel that lies closest to the color, among those whose lowest bits are all 0 or all 1.
uvec4 quantizeEnd(vec4 end) {
    vec4 whole = end * 255.0;
    vec4 even = clamp(round(whole / 2.0), 0.0, 127.0) * 2.0;
    vec4 odd = clamp(round((whole - 1.0) / 2.0), 0.0, 127.0) * 2.0 + 1.0;
    bool opaque = whole.a >= 254.5;
    return uvec4(opaque || squareError(odd - whole) < squareError(even - whole) ? odd : even);
}

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    readColors(block);
    vec4 low;
    vec4 high;
    findLine(0xFFFFu, low, high);

    float least = 1e10;
    uvec4 bestFirst = uvec4(0u);
    uvec4 bestSecond = uvec4(0u);
    uint bestSteps[16];
    for (int pass = 0; pass < 3; ++pass) {
        uvec4 first = quantizeEnd(low);
        uvec4 second = quantizeEnd(high);
        vec4 start = vec4(first) / 255.0;
        vec4 end = vec4(second) / 255.0;
        float error = 0.0;
        startFit();
        for (int index = 0; index < 16; ++index) {
            int step = findStep(block_pixels[index], start, end);
            float weight = getWeight(step) / 64.0;
            block_steps[index] = uint(step);
            error += squareError(mix(start, end, weight) - block_pixels[index]);
            addFit(block_pixels[index], weight);
        }

        if (error < least) {
            least = error;
            bestFirst = first;
            bestSecond = second;
            bestSteps = block_steps;
        }

        finishFit(low, high);
    }

    bool opaque = true;
    for (int index = 0; index < 16; ++index) {
        opaque = opaque && block_pixels[index].a > 0.998;
    }

    if (opaque && least > kCloseError && encodePairs(least)) {
        writeBlock(block);
        return;
    }

    block_steps = bestSteps;
    if (turnsSteps()) {
        uvec4 kept = bestFirst;
        bestFirst = bestSecond;
        bestSecond = kept;
    }

    putBits(0, 7, 64u);
    for (int channel = 0; channel < 4; ++channel) {
        putBits(7 + channel * 14, 7, bestFirst[channel] >> 1u);
        putBits(14 + channel * 14, 7, bestSecond[channel] >> 1u);
    }

    putBits(63, 1, bestFirst.r & 1u);
    putBits(64, 1, bestSecond.r & 1u);
    putSteps();
    writeBlock(block);
}
@end

// The formats of ETC2 and EAC count their bits from the highest one of 8 bytes, so each half of a block fills two words that turn their bytes around as they are written.
@block compression_etc_bits
void putTop(int part, int bit, int count, uint value) {
    // The words of the other half lie past every bit of the value.
    ivec4 far = part == 0 ? ivec4(0, 0, 64, 64) : ivec4(64, 64, 0, 0);
    addBits(ivec4(bit) - ivec4(32, 0, 32, 0) + far, count, value);
}

void turnBytes() {
    uvec4 value = block_words;
    block_words = (value << 24u) | ((value & 0xFF00u) << 8u) | ((value >> 8u) & 0xFF00u) | (value >> 24u);
}

// The pixels run down the columns of a block.
int getPlace(int index) {
    return (index & 3) * 4 + (index >> 2);
}
@end

// The values of EAC: a base with 8 numbers around it, which one of 16 rows gives and a factor of 1 to 15 spreads.
@block compression_etc_channel
// The four numbers of a row below the base without their sign, from the lowest byte. The four above it are one less.
const uint kRows[16] = uint[16](0x0F090603u, 0x0D0A0703u, 0x0D080502u, 0x0D060402u, 0x0C080603u, 0x0B090703u, 0x0B080704u, 0x0B080503u, 0x0A080602u, 0x0A080502u, 0x0A080402u, 0x0A070502u, 0x0A070403u, 0x0A030201u, 0x09080604u, 0x09070503u);

float getStep(uint row, int code) {
    float number = float((row >> uint((code & 3) * 8)) & 0xFFu);
    return code < 4 ? -number : number - 1.0;
}

float block_values[16];

// The values run from the smallest to the largest one that the format holds, in units of its base.
void encodeValues(int part, float smallest, float largest) {
    float least = largest;
    float most = smallest;
    for (int index = 0; index < 16; ++index) {
        least = min(least, block_values[index]);
        most = max(most, block_values[index]);
    }

    float bestError = 1e10;
    float bestBase = 0.0;
    float bestFactor = 1.0;
    int bestRow = 13;
    for (int row = 0; row < 16; ++row) {
        float reach = getStep(kRows[row], 7);
        float factor = clamp(round((most - least) / (2.0 * reach + 1.0)), 1.0, 15.0);
        for (int turn = 0; turn < 2; ++turn) {
            float base = clamp(round((most + least + factor) / 2.0), 0.0, 255.0);
            float error = 0.0;
            for (int index = 0; index < 16; ++index) {
                float closest = 1e10;
                for (int code = 0; code < 8; ++code) {
                    float value = clamp(base + getStep(kRows[row], code) * factor, smallest, largest);
                    closest = min(closest, abs(value - block_values[index]));
                }

                error += closest * closest;
            }

            if (error < bestError) {
                bestError = error;
                bestBase = base;
                bestFactor = factor;
                bestRow = row;
            }

            factor = min(factor + 1.0, 15.0);
        }
    }

    putTop(part, 56, 8, uint(bestBase));
    putTop(part, 52, 4, uint(bestFactor));
    putTop(part, 48, 4, uint(bestRow));
    for (int index = 0; index < 16; ++index) {
        float closest = 1e10;
        int chosen = 0;
        for (int code = 0; code < 8; ++code) {
            float value = clamp(bestBase + getStep(kRows[bestRow], code) * bestFactor, smallest, largest);
            float distance = abs(value - block_values[index]);
            if (distance < closest) {
                closest = distance;
                chosen = code;
            }
        }

        putTop(part, 45 - getPlace(index) * 3, 3, uint(chosen));
    }
}
@end

// The colors of ETC2, after the alpha in the first 8 bytes of a block with alpha.
@cs compression_etc_color_cs
@include_block compression_run
@include_block compression_etc_bits
@include_block compression_etc_channel
layout(local_size_x=8, local_size_y=8) in;

// The smaller and the larger number that each row adds to the color of half a block or takes from it.
const vec2 kShades[8] = vec2[8](vec2(2.0, 8.0), vec2(5.0, 17.0), vec2(9.0, 29.0), vec2(13.0, 42.0), vec2(18.0, 60.0), vec2(24.0, 80.0), vec2(33.0, 106.0), vec2(47.0, 183.0));

// The codes of the pixels of a half block, which the search of its row fills.
uint block_codes[16];
uint half_codes[16];

bool isInside(int index, int side, bool stacked) {
    int place = stacked ? index >> 2 : index & 3;
    return (place >> 1) == side;
}

float getShade(vec2 shades, int code) {
    float shade = (code & 1) == 0 ? shades.x : shades.y;
    return code < 2 ? shade : -shade;
}

// The row whose four shades of the color leave the smallest error, with the codes of the pixels.
float findRow(vec3 color, int side, bool stacked, out int row) {
    float least = 1e10;
    row = 0;
    for (int tried = 0; tried < 8; ++tried) {
        uint codes[16];
        float error = 0.0;
        for (int index = 0; index < 16; ++index) {
            codes[index] = 0u;
            if (!isInside(index, side, stacked)) {
                continue;
            }

            vec3 pixel = block_pixels[index].rgb * 255.0;
            float closest = 1e10;
            for (int code = 0; code < 4; ++code) {
                vec3 difference = clamp(color + getShade(kShades[tried], code), 0.0, 255.0) - pixel;
                float distance = dot(difference, difference);
                if (distance < closest) {
                    closest = distance;
                    codes[index] = uint(code);
                }
            }

            error += closest;
        }

        if (error < least) {
            least = error;
            row = tried;
            half_codes = codes;
        }
    }

    return least;
}

vec3 averageHalf(int side, bool stacked) {
    vec3 sum = vec3(0.0);
    for (int index = 0; index < 16; ++index) {
        sum += isInside(index, side, stacked) ? block_pixels[index].rgb : vec3(0.0);
    }

    return sum / 8.0;
}

// The average of the pixels of a half block without the shades of their codes, which a color closer to all of them starts from.
vec3 averageShaded(int side, bool stacked, int row) {
    vec3 sum = vec3(0.0);
    for (int index = 0; index < 16; ++index) {
        sum += isInside(index, side, stacked) ? block_pixels[index].rgb - getShade(kShades[row], int(half_codes[index])) / 255.0 : vec3(0.0);
    }

    return clamp(sum / 8.0, 0.0, 1.0);
}

ivec3 expandFive(ivec3 color) {
    return (color << 3) | (color >> 2);
}

vec3 expandSix(ivec3 color) {
    return vec3((color << 2) | (color >> 4));
}

void putHeader(int part, int bit, ivec3 first, ivec3 second, bool close) {
    for (int channel = 0; channel < 3; ++channel) {
        int place = bit - channel * 8;
        if (close) {
            putTop(part, place - 4, 5, uint(first[channel]));
            putTop(part, place - 7, 3, uint(second[channel] - first[channel]) & 7u);
        } else {
            putTop(part, place - 3, 4, uint(first[channel]));
            putTop(part, place - 7, 4, uint(second[channel]));
        }
    }
}

// A plane over the block, whose colors at three corners the format holds with 6, 7 and 6 bits. The mark of the plane is a sum of the bits of blue out of their range, while red and green stay inside theirs.
struct Plane {
    ivec3 origin;
    ivec3 right;
    ivec3 bottom;
};

float fitPlane(out Plane plane) {
    vec3 mean = vec3(0.0);
    vec3 across = vec3(0.0);
    vec3 down = vec3(0.0);
    for (int index = 0; index < 16; ++index) {
        vec3 pixel = block_pixels[index].rgb;
        mean += pixel / 16.0;
        across += pixel * (float(index & 3) - 1.5) / 20.0;
        down += pixel * (float(index >> 2) - 1.5) / 20.0;
    }

    vec3 levels = vec3(63.0, 127.0, 63.0);
    vec3 origin = mean - (across + down) * 1.5;
    plane.origin = ivec3(round(clamp(origin, 0.0, 1.0) * levels));
    plane.right = ivec3(round(clamp(origin + across * 4.0, 0.0, 1.0) * levels));
    plane.bottom = ivec3(round(clamp(origin + down * 4.0, 0.0, 1.0) * levels));

    vec3 start = expandSix(plane.origin);
    vec3 right = expandSix(plane.right);
    vec3 bottom = expandSix(plane.bottom);
    start.g = float((plane.origin.g << 1) | (plane.origin.g >> 6));
    right.g = float((plane.right.g << 1) | (plane.right.g >> 6));
    bottom.g = float((plane.bottom.g << 1) | (plane.bottom.g >> 6));

    float error = 0.0;
    for (int index = 0; index < 16; ++index) {
        vec3 value = floor((float(index & 3) * (right - start) + float(index >> 2) * (bottom - start) + 4.0 * start + 2.0) / 4.0);
        vec3 difference = clamp(value, 0.0, 255.0) - block_pixels[index].rgb * 255.0;
        error += dot(difference, difference);
    }

    return error;
}

void putPlane(int part, Plane plane) {
    uvec3 origin = uvec3(plane.origin);
    uvec3 right = uvec3(plane.right);
    uvec3 bottom = uvec3(plane.bottom);
    putTop(part, 57, 6, origin.r);
    putTop(part, 56, 1, origin.g >> 6u);
    putTop(part, 49, 6, origin.g & 63u);
    putTop(part, 48, 1, origin.b >> 5u);
    putTop(part, 43, 2, (origin.b >> 3u) & 3u);
    putTop(part, 39, 3, origin.b & 7u);
    putTop(part, 34, 5, right.r >> 1u);
    putTop(part, 33, 1, 1u);
    putTop(part, 32, 1, right.r & 1u);
    putTop(part, 25, 7, right.g);
    putTop(part, 19, 6, right.b);
    putTop(part, 13, 6, bottom.r);
    putTop(part, 6, 7, bottom.g);
    putTop(part, 0, 6, bottom.b);

    int red = int(origin.r >> 2u) + (int(((origin.r & 3u) << 1u) | (origin.g >> 6u)) ^ 4) - 4;
    int green = int((origin.g >> 2u) & 15u) + (int(((origin.g & 3u) << 1u) | (origin.b >> 5u)) ^ 4) - 4;
    int blue = int((origin.b >> 3u) & 3u) + int((origin.b >> 1u) & 3u);
    putTop(part, 63, 1, red < 0 ? 1u : 0u);
    putTop(part, 55, 1, green < 0 ? 1u : 0u);
    putTop(part, 45, 3, blue >= 4 ? 7u : 0u);
    putTop(part, 42, 1, blue >= 4 ? 0u : 1u);
}

void encodeColor(int part) {
    float least = 1e10;
    ivec3 bestFirst = ivec3(0);
    ivec3 bestSecond = ivec3(0);
    ivec2 bestRows = ivec2(0);
    bool bestClose = false;
    bool bestStacked = false;
    for (int order = 0; order < 2; ++order) {
        bool stacked = order == 1;
        vec3 first = averageHalf(0, stacked);
        vec3 second = averageHalf(1, stacked);
        for (int pass = 0; pass < 2; ++pass) {
            ivec3 left = ivec3(round(first * 31.0));
            ivec3 right = ivec3(round(second * 31.0));
            ivec3 apart = right - left;
            bool close = all(greaterThanEqual(apart, ivec3(-4))) && all(lessThanEqual(apart, ivec3(3)));
            if (!close) {
                left = ivec3(round(first * 15.0));
                right = ivec3(round(second * 15.0));
            }

            ivec2 rows;
            uint codes[16];
            float error = findRow(vec3(close ? expandFive(left) : left * 17), 0, stacked, rows.x);
            codes = half_codes;
            first = averageShaded(0, stacked, rows.x);
            error += findRow(vec3(close ? expandFive(right) : right * 17), 1, stacked, rows.y);
            second = averageShaded(1, stacked, rows.y);
            if (error < least) {
                least = error;
                bestFirst = left;
                bestSecond = right;
                bestRows = rows;
                bestClose = close;
                bestStacked = stacked;
                for (int index = 0; index < 16; ++index) {
                    block_codes[index] = codes[index] | half_codes[index];
                }
            }
        }
    }

    Plane plane;
    if (fitPlane(plane) < least) {
        putPlane(part, plane);
        return;
    }

    putHeader(part, 63, bestFirst, bestSecond, bestClose);
    putTop(part, 37, 3, uint(bestRows.x));
    putTop(part, 34, 3, uint(bestRows.y));
    putTop(part, 33, 1, bestClose ? 1u : 0u);
    putTop(part, 32, 1, bestStacked ? 1u : 0u);
    for (int index = 0; index < 16; ++index) {
        int place = getPlace(index);
        putTop(part, 16 + place, 1, block_codes[index] >> 1u);
        putTop(part, place, 1, block_codes[index] & 1u);
    }
}

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    readColors(block);
    bool transparent = run_level.w == 4;
    if (transparent) {
        for (int index = 0; index < 16; ++index) {
            block_values[index] = block_pixels[index].a * 255.0;
        }

        encodeValues(0, 0.0, 255.0);
    }

    encodeColor(transparent ? 1 : 0);
    turnBytes();
    writeBlock(block);
}
@end

// EAC of one or two channels, whose values have 11 bits: 8 for each step of the base, which stands in the middle of its step.
@cs compression_etc_channel_cs
@include_block compression_run
@include_block compression_etc_bits
@include_block compression_etc_channel
layout(local_size_x=8, local_size_y=8) in;

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    readColors(block);
    for (int part = 0; part < run_level.w / 2; ++part) {
        for (int index = 0; index < 16; ++index) {
            block_values[index] = block_pixels[index][part] * 255.875 - 0.5;
        }

        encodeValues(part, -0.5, 255.375);
    }

    turnBytes();
    writeBlock(block);
}
@end

// ASTC of 4 by 4 pixels with one line through the colors: 16 steps between ends without alpha, and 8 between ends with it. The ends take 192 values, a number of three values and 6 bits, the most that the bits of both kinds of block leave.
@cs compression_astc_cs
@include_block compression_run
@include_block compression_line
layout(local_size_x=8, local_size_y=8) in;

uint block_steps[16];

// The number out of 192 whose value lies closest to one of 8 bits: the values of the lower half skip every fourth one, and the higher half mirrors the lower one.
uint quantizeValue(float value) {
    uint whole = uint(round(value));
    bool mirrored = whole >= 128u;
    uint rest = mirrored ? 255u - whole : whole;
    return (min(rest & 3u, 2u) << 6u) | ((rest >> 2u) << 1u) | (mirrored ? 1u : 0u);
}

float expandValue(uint number) {
    uint bits = number & 63u;
    uint value = (bits >> 1u) * 4u + (number >> 6u);
    return float((bits & 1u) != 0u ? 255u - value : value);
}

vec4 quantizeColor(vec4 color) {
    return vec4(expandValue(quantizeValue(color.r * 255.0)), expandValue(quantizeValue(color.g * 255.0)), expandValue(quantizeValue(color.b * 255.0)), expandValue(quantizeValue(color.a * 255.0))) / 255.0;
}

float getWeight(uint step, int steps) {
    uint weight = steps == 16 ? (step << 2u) | (step >> 2u) : (step << 3u) | step;
    return float(weight > 32u ? weight + 1u : weight) / 64.0;
}

// The 8 bits that hold five numbers of three values.
uint packThrees(uvec3 first, uvec2 last) {
    uint bits;
    if (first.z == 2u && first.y == 2u) {
        bits = 12u | first.x;
    } else if (first.z == 2u) {
        bits = 3u | (first.y << 4u) | (first.x << 2u);
    } else {
        bits = (first.z << 4u) | (first.y << 2u) | first.x;
    }

    if (last.x == 2u && last.y == 2u) {
        return ((bits >> 2u) << 5u) | 28u | (bits & 3u);
    }

    return last.y == 2u ? bits | 96u | (last.x << 7u) : bits | (last.x << 5u) | (last.y << 7u);
}

// Five numbers share the 8 bits of their parts of three values, which lie after the 6 bits of each one: two after the first and the second, one after the third, two after the fourth and one after the last. The bits past the last number are left out.
void putNumbers(uint numbers[10], int count) {
    int bit = 17;
    for (int group = 0; group < 2; ++group) {
        int first = group * 5;
        uint threes = packThrees(uvec3(numbers[first], numbers[first + 1], numbers[first + 2]) >> 6u, uvec2(numbers[first + 3], numbers[first + 4]) >> 6u);
        for (int index = 0; index < 5 && first + index < count; ++index) {
            int width = index == 2 || index == 4 ? 1 : 2;
            putBits(bit, 6, numbers[first + index] & 63u);
            putBits(bit + 6, width, threes & ((1u << uint(width)) - 1u));
            threes >>= uint(width);
            bit += 6 + width;
        }
    }
}

void main() {
    ivec2 block = ivec2(gl_GlobalInvocationID.xy) + ivec2(0, run_modes.w);
    if (!startBlock(block)) {
        return;
    }

    readColors(block);
    vec4 low;
    vec4 high;
    findLine(0xFFFFu, low, high);

    // A block of one color holds the color itself.
    if (all(equal(low, high))) {
        uvec4 color = uvec4(round(low * 255.0)) * 257u;
        block_words[0] = 0xFFFFFDFCu;
        block_words[1] = 0xFFFFFFFFu;
        block_words[2] = color.r | (color.g << 16u);
        block_words[3] = color.b | (color.a << 16u);
        writeBlock(block);
        return;
    }

    bool transparent = false;
    for (int index = 0; index < 16; ++index) {
        transparent = transparent || block_pixels[index].a < 0.998;
    }

    int steps = transparent ? 8 : 16;
    float least = 1e10;
    vec4 bestLow = low;
    vec4 bestHigh = high;
    uint bestSteps[16];
    for (int pass = 0; pass < 3; ++pass) {
        vec4 start = quantizeColor(low);
        vec4 end = quantizeColor(high);
        if (!transparent) {
            start.a = 1.0;
            end.a = 1.0;
        }

        vec4 line = end - start;
        float error = 0.0;
        startFit();
        for (int index = 0; index < 16; ++index) {
            float place = clamp(dot(block_pixels[index] - start, line) / max(dot(line, line), 1e-20), 0.0, 1.0);
            uint step = uint(round(place * float(steps - 1)));
            float weight = getWeight(step, steps);
            block_steps[index] = step;
            error += squareError(mix(start, end, weight) - block_pixels[index]);
            addFit(block_pixels[index], weight);
        }

        if (error < least) {
            least = error;
            bestLow = start;
            bestHigh = end;
            bestSteps = block_steps;
        }

        finishFit(low, high);
    }

    // The end with the larger sum of red, green and blue comes last, since the other order means ends whose red and green lie closer to blue.
    vec4 first = bestLow;
    vec4 last = bestHigh;
    bool turned = dot(last.rgb - first.rgb, vec3(255.0)) < -0.5;
    if (turned) {
        first = bestHigh;
        last = bestLow;
    }

    uint numbers[10];
    for (int index = 0; index < 10; ++index) {
        numbers[index] = 0u;
    }

    for (int channel = 0; channel < 4; ++channel) {
        numbers[channel * 2] = quantizeValue(first[channel] * 255.0);
        numbers[channel * 2 + 1] = quantizeValue(last[channel] * 255.0);
    }

    putBits(0, 11, transparent ? 0x53u : 0x242u);
    putBits(13, 4, transparent ? 12u : 8u);
    putNumbers(numbers, transparent ? 8 : 6);

    // The weights lie from the last bit of the block backward.
    int width = transparent ? 3 : 4;
    for (int index = 0; index < 16; ++index) {
        uint step = turned ? uint(steps - 1) - bestSteps[index] : bestSteps[index];
        for (int bit = 0; bit < width; ++bit) {
            putBits(127 - index * width - bit, 1, (step >> uint(bit)) & 1u);
        }
    }

    writeBlock(block);
}
@end

@program compression_bc_color compression_bc_color_cs
@program compression_bc_channel compression_bc_channel_cs
@program compression_bc_light compression_bc_light_cs
@program compression_bc_smooth compression_bc_smooth_cs
@program compression_etc_color compression_etc_color_cs
@program compression_etc_channel compression_etc_channel_cs
@program compression_astc compression_astc_cs
