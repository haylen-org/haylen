// The subpixel morphological antialiasing of 3D views, which turns the stairs that the edges of one frame show back into the lines they came from, in three passes. The program `smaa3d_edges` marks the edges between each pixel and the pixels before it in its row and in its column, where the brightness changes past a threshold and the change is not much weaker than the strongest change around it, so a strong edge does not mark the weak stairs beside it. The program `smaa3d_weights` follows each edge both ways until it ends, finds at each end whether an edge crosses it toward one side or the other, which tells a stair from a step, and measures how much of the pixel and of its neighbor across the edge the line through the stair covers, keeping the sharp corners of shapes by a share. The program `smaa3d_blend` mixes each pixel with its neighbors across the edges by those shares. Every lookup stays inside its image, and every pass reads whole pixels.
@include haylen/screen.glsl

@fs smaa3d_edges_fs
// The settings: the change of brightness under which no edge shows, how many times a change around a pixel may be stronger than its own before its edge goes, and 1 for a view whose light is already compressed, as in a view of 8 bits.
layout(binding=0) uniform smaa3d_edges_params {
    vec4 settings;
};
@sampler_type light_sampler nonfiltering
layout(binding=0) uniform texture2D light_image;
layout(binding=0) uniform sampler light_sampler;

out vec4 frag_color;

// The brightness of the light of a pixel, compressed as x / (1 + x) under a curve close to that of sRGB, as the eye sees it, so bright light does not hide the edges of dim light.
float brightness(ivec2 pixel) {
    ivec2 last = textureSize(sampler2D(light_image, light_sampler), 0) - 1;
    vec3 light = texelFetch(sampler2D(light_image, light_sampler), clamp(pixel, ivec2(0), last), 0).rgb;
    float luma = dot(light, vec3(0.299, 0.587, 0.114));
    if (settings.z < 0.5) {
        luma = luma / (1.0 + luma);
    }
    return sqrt(max(luma, 0.0));
}

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float middle = brightness(pixel);
    vec2 before = vec2(brightness(pixel - ivec2(1, 0)), brightness(pixel - ivec2(0, 1)));
    vec2 change = abs(middle - before);
    vec2 edges = step(settings.x, change);

    // The strongest change around the pixel: toward the pixels after it, and between the pixels before it and the ones before those.
    vec2 after = vec2(brightness(pixel + ivec2(1, 0)), brightness(pixel + ivec2(0, 1)));
    vec2 farther = vec2(brightness(pixel - ivec2(2, 0)), brightness(pixel - ivec2(0, 2)));
    vec2 around = max(abs(middle - after), abs(before - farther));
    float strongest = max(max(change.x, change.y), max(around.x, around.y));
    edges *= step(strongest, settings.y * change);
    frag_color = vec4(edges, 0.0, 0.0);
}
@end

@fs smaa3d_weights_fs
// The settings: the most pixels that the search follows an edge each way, and the share of the blend that a sharp corner of a shape keeps.
layout(binding=0) uniform smaa3d_weights_params {
    vec4 settings;
};
@sampler_type edges_sampler nonfiltering
layout(binding=0) uniform texture2D edges_image;
layout(binding=0) uniform sampler edges_sampler;

out vec4 frag_color;

// The edges of a pixel, between it and the pixel before it in its row in red and in its column in green, and none outside the image.
vec2 edges_at(ivec2 pixel) {
    ivec2 size = textureSize(sampler2D(edges_image, edges_sampler), 0);
    bool inside = all(greaterThanEqual(pixel, ivec2(0))) && all(lessThan(pixel, size));
    vec2 edges = texelFetch(sampler2D(edges_image, edges_sampler), clamp(pixel, ivec2(0), size - 1), 0).rg;
    return inside ? edges : vec2(0.0);
}

// The edge that a search follows, along the rows for the edge between a pixel and the one before it in its column, and the edge that crosses it.
float follows(ivec2 pixel, bool rows) {
    vec2 edges = edges_at(pixel);
    return rows ? edges.g : edges.r;
}

float crosses(ivec2 pixel, bool rows) {
    vec2 edges = edges_at(pixel);
    return rows ? edges.r : edges.g;
}

// The height of the line at an end of an edge, at the boundary before the pixel `boundary`: half a pixel into the side of the pixel when an edge crosses there on that side alone, half a pixel into the side before when it crosses on that side alone, and 0 where nothing or both sides cross.
float end_height(ivec2 boundary, ivec2 across, bool rows) {
    float here = crosses(boundary, rows);
    float there = crosses(boundary - across, rows);
    return (here - there) * 0.5;
}

// Whether the edge that crosses an end goes on past the pixel next to the edge, which makes the end a sharp corner of a shape rather than one stair.
float continues(ivec2 boundary, ivec2 across, float height, bool rows) {
    float onward = height > 0.0 ? crosses(boundary + across, rows) : crosses(boundary - across * 2, rows);
    return height == 0.0 ? 0.0 : onward;
}

// The area under the line through the stair over the stretch of the edge from `start` to `end`, from 0 at the start of the edge to `span` at its end, which falls from `first` at the start to 0 in the middle and rises from there to `second` at the end. The area into the side of the pixel is the first value, and into the side before is the second.
vec2 cover(float start, float end, float span, float first, float second) {
    float middle = span * 0.5;
    float a = min(start, middle);
    float b = min(end, middle);
    float toward_start = (b - a) - (b * b - a * a) / span;
    float c = max(start, middle);
    float d = max(end, middle);
    float toward_end = (d * d - c * c) / span - (d - c);
    float sum_first = first * toward_start;
    float sum_second = second * toward_end;
    return vec2(max(sum_first, 0.0) + max(sum_second, 0.0), max(-sum_first, 0.0) + max(-sum_second, 0.0));
}

// The shares of the blend across the edge between a pixel and the one before it across the edge: of the pixel toward that one, and of that one toward the pixel.
vec2 weigh(ivec2 pixel, bool rows) {
    ivec2 along = rows ? ivec2(1, 0) : ivec2(0, 1);
    ivec2 across = rows ? ivec2(0, 1) : ivec2(1, 0);
    int steps = int(settings.x);

    // The search ends where the edge ends or where an edge crosses it.
    int before = 0;
    for (int count = 1; count <= steps; ++count) {
        ivec2 next = pixel - along * count;
        bool crossed = crosses(next + along, rows) + crosses(next + along - across, rows) > 0.0;
        if (follows(next, rows) < 0.5 || crossed) {
            break;
        }
        before = count;
    }
    int after = 0;
    for (int count = 1; count <= steps; ++count) {
        ivec2 next = pixel + along * count;
        bool crossed = crosses(next, rows) + crosses(next - across, rows) > 0.0;
        if (follows(next, rows) < 0.5 || crossed) {
            break;
        }
        after = count;
    }

    ivec2 start = pixel - along * before;
    ivec2 end = pixel + along * (after + 1);
    float first = end_height(start, across, rows);
    float second = end_height(end, across, rows);
    float span = float(before + after + 1);
    vec2 shares = cover(float(before), float(before + 1), span, first, second);

    // The nearer end with a crossing edge decides whether the line rounds a sharp corner, both ends where they lie as near.
    float near_start = before <= after && first != 0.0 ? 1.0 : 0.0;
    float near_end = after <= before && second != 0.0 ? 1.0 : 0.0;
    float corners = near_start * continues(start, across, first, rows) + near_end * continues(end, across, second, rows);
    float kept = mix(1.0, settings.y, corners / max(near_start + near_end, 1.0));
    return shares * kept;
}

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec2 edges = edges_at(pixel);
    vec2 rows = edges.g > 0.5 ? weigh(pixel, true) : vec2(0.0);
    vec2 columns = edges.r > 0.5 ? weigh(pixel, false) : vec2(0.0);
    frag_color = vec4(rows, columns);
}
@end

@fs smaa3d_blend_fs
@sampler_type light_sampler nonfiltering
layout(binding=0) uniform texture2D light_image;
layout(binding=0) uniform sampler light_sampler;
@sampler_type weights_sampler nonfiltering
layout(binding=1) uniform texture2D weights_image;
layout(binding=1) uniform sampler weights_sampler;

out vec4 frag_color;

vec4 light_at(ivec2 pixel) {
    ivec2 last = textureSize(sampler2D(light_image, light_sampler), 0) - 1;
    return texelFetch(sampler2D(light_image, light_sampler), clamp(pixel, ivec2(0), last), 0);
}

vec4 weights_at(ivec2 pixel) {
    ivec2 last = textureSize(sampler2D(weights_image, weights_sampler), 0) - 1;
    return texelFetch(sampler2D(weights_image, weights_sampler), clamp(pixel, ivec2(0), last), 0);
}

void main() {
    // The shares of the pixel toward the pixels before and after it in its column and in its row, from its own weights and from those of the pixels after it. A pixel past the last row or column reads the weights of the last, whose edges toward the pixel before give it nothing.
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(sampler2D(weights_image, weights_sampler), 0) - 1;
    vec4 own = weights_at(pixel);
    float down = pixel.y < last.y ? weights_at(pixel + ivec2(0, 1)).g : 0.0;
    float right = pixel.x < last.x ? weights_at(pixel + ivec2(1, 0)).a : 0.0;
    vec2 column = vec2(own.r, down);
    vec2 row = vec2(own.b, right);
    vec4 light = light_at(pixel);

    // The pixel blends along the axis whose edges move it most.
    bool by_column = max(column.x, column.y) >= max(row.x, row.y);
    vec2 shares = by_column ? column : row;
    ivec2 offset = by_column ? ivec2(0, 1) : ivec2(1, 0);
    vec4 blended = light * (1.0 - shares.x - shares.y) + light_at(pixel - offset) * shares.x + light_at(pixel + offset) * shares.y;
    frag_color = shares.x + shares.y > 0.0 ? blended : light;
}
@end

@program smaa3d_edges screen_vs smaa3d_edges_fs
@program smaa3d_weights screen_vs smaa3d_weights_fs
@program smaa3d_blend screen_vs smaa3d_blend_fs
