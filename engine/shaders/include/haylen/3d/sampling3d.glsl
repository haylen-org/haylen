// The ways a surface of 3D samples its textures without seams or repeats, which a program pastes into its fragment stage with `@include_block haylen_sampling3d` and every surface shader has: triplanar mapping, which projects a texture along the three axes of the world and blends the projections by the normal, so a steep slope or a cave shows no stretched texels, and stochastic tiling, which samples a texture three times at shifted places on a grid of hexagons and blends them, so a texture repeated over a large surface shows no pattern. Each function gives the places to sample and the weights to blend, and the surface samples its own textures there, since the shader languages pass no texture to a function.
@block haylen_sampling3d
// The meters after which the patterns that lie along the world start again. A texture repeats over them without a seam while its repeats in each meter have up to three decimals.
const float kHaylenWorldRepeat = 1000.0;

// The places of a triplanar lookup, from the projections of a point of the world along the x, y and z axes, and the weight of each projection.
struct HaylenTriplanar {
    vec2 x;
    vec2 y;
    vec2 z;
    vec3 weights;
};

// The triplanar lookup of a point with a normal, at a scale in repeats of the texture per meter, whose weights follow the normal raised to the sharpness, so a higher sharpness narrows the blends between the projections.
HaylenTriplanar haylen_triplanar(vec3 position, vec3 normal, float scale, float sharpness) {
    HaylenTriplanar lookup;
    vec3 point = position * scale;
    lookup.x = point.zy;
    lookup.y = point.xz;
    lookup.z = point.xy;
    vec3 weights = pow(abs(normal), vec3(max(sharpness, 1.0)));
    lookup.weights = weights / max(weights.x + weights.y + weights.z, 1e-6);
    return lookup;
}

// Blends the samples of the three projections by their weights.
vec4 haylen_triplanar_blend(HaylenTriplanar lookup, vec4 x, vec4 y, vec4 z) {
    return x * lookup.weights.x + y * lookup.weights.y + z * lookup.weights.z;
}

// Blends the normals of a normal texture sampled in the three projections, each from -1 to 1 in the space of its projection, into a normal of the world, each laid over the normal of the surface along its axis, so the bumps of every projection keep their direction.
vec3 haylen_triplanar_normal(HaylenTriplanar lookup, vec3 normal, vec3 x, vec3 y, vec3 z) {
    vec3 along_x = vec3(x.xy + normal.zy, abs(x.z) * normal.x);
    vec3 along_y = vec3(y.xy + normal.xz, abs(y.z) * normal.y);
    vec3 along_z = vec3(z.xy + normal.xy, abs(z.z) * normal.z);
    return normalize(along_x.zyx * lookup.weights.x + along_y.xzy * lookup.weights.y + along_z.xyz * lookup.weights.z);
}

// The places of a stochastic lookup: three texture coordinates shifted by the corners of the triangle of a grid of hexagons that holds the point, their barycentric weights, and the slopes of the texture coordinates across the pixel, which every lookup takes through `textureGrad`, so the shifts never change the mip level.
struct HaylenStochastic {
    vec2 first;
    vec2 second;
    vec2 third;
    vec3 weights;
    vec2 slope_x;
    vec2 slope_y;
};

// A shift from 0 to 1 on both axes for each corner of the grid, without a pattern that the eye picks up.
vec2 haylen_stochastic_shift(ivec2 corner) {
    uvec2 value = uvec2(corner) * uvec2(1664525u, 1013904223u) + uvec2(2654435769u, 40503u);
    value.x += value.y * 1597334677u;
    value.y += value.x * 3812015801u;
    value ^= value >> 16u;
    value *= uvec2(2246822519u, 3266489917u);
    value ^= value >> 13u;
    return vec2(value >> 8u) * (1.0 / 16777216.0);
}

// The corner of the grid that stands for a corner in every period: the columns of the grid in a period along u, and half its rows in one along v, or 0 for a grid that never starts again. A period along v also moves half as many columns, since the grid is skewed.
ivec2 haylen_stochastic_corner(ivec2 corner, ivec2 counts) {
    if (counts.x <= 0) {
        return corner;
    }

    int down = int(floor((float(corner.y) + 0.5) / float(2 * counts.y)));
    ivec2 found = ivec2(corner.x + down * counts.y, corner.y - down * 2 * counts.y);
    int across = int(floor((float(found.x) + 0.5) / float(counts.x)));
    return ivec2(found.x - across * counts.x, found.y);
}

// The stochastic lookup of texture coordinates that count from a start, the same for the whole draw, such as `haylen_world_start` times the repeats in each meter, with the size of a cell of the grid in repeats of the texture. The shifts start again after each period, in repeats of the texture on both axes, or never with a period of 0. The start stays apart from the coordinates, so a large one takes nothing from their precision.
HaylenStochastic haylen_stochastic_from(vec2 uv, vec2 start, float cell, vec2 period) {
    HaylenStochastic lookup;
    lookup.slope_x = dFdx(uv);
    lookup.slope_y = dFdy(uv);

    // The point on a grid of equilateral triangles, skewed into a grid of squares whose halves are the triangles.
    float density = 3.46410162 / max(cell, 1e-3);
    vec3 grid = density * vec3(1.0, 0.57735027, 1.15470054);
    ivec2 counts = ivec2(0);
    if (period.x > 0.0 && period.y > 0.0) {
        // Whole cells fill a period, so the triangles stretch a little.
        vec2 whole = max(floor(period * grid.xy + 0.5), vec2(1.0));
        grid = vec3(whole.x / period.x, whole.y / period.y, 2.0 * whole.y / period.y);
        counts = ivec2(whole);
    }

    vec2 first_cell = vec2(start.x * grid.x - start.y * grid.y, start.y * grid.z);
    vec2 skewed = vec2(uv.x * grid.x - uv.y * grid.y, uv.y * grid.z) + fract(first_cell);
    ivec2 base = ivec2(floor(skewed)) + ivec2(floor(first_cell));
    vec3 inside = vec3(fract(skewed), 0.0);
    inside.z = 1.0 - inside.x - inside.y;

    ivec2 a = base;
    ivec2 b = base + ivec2(0, 1);
    ivec2 c = base + ivec2(1, 0);
    lookup.weights = vec3(inside.z, inside.y, inside.x);
    if (inside.z <= 0.0) {
        a = base + ivec2(1, 1);
        lookup.weights = vec3(-inside.z, 1.0 - inside.x, 1.0 - inside.y);
    }

    vec2 place = uv + fract(start);
    lookup.first = place + haylen_stochastic_shift(haylen_stochastic_corner(a, counts));
    lookup.second = place + haylen_stochastic_shift(haylen_stochastic_corner(b, counts));
    lookup.third = place + haylen_stochastic_shift(haylen_stochastic_corner(c, counts));
    return lookup;
}

// The stochastic lookup of texture coordinates, with the size of a cell of the grid in repeats of the texture: about 1 hides the repeats of most textures.
HaylenStochastic haylen_stochastic(vec2 uv, float cell) {
    return haylen_stochastic_from(uv, vec2(0.0), cell, vec2(0.0));
}

// Blends the three samples of a stochastic lookup. The weights narrow toward the nearest corner and lean toward the brighter sample, so the blend keeps the contrast of the texture instead of washing it into gray.
vec4 haylen_stochastic_blend(HaylenStochastic lookup, vec4 first, vec4 second, vec4 third) {
    vec3 luminance_weights = vec3(0.2126, 0.7152, 0.0722);
    vec3 brightness = vec3(dot(first.rgb, luminance_weights), dot(second.rgb, luminance_weights), dot(third.rgb, luminance_weights));
    vec3 lean = mix(vec3(1.0), brightness, 0.6);
    vec3 weights = lean * pow(max(lookup.weights, vec3(0.0)), vec3(7.0));
    weights /= max(weights.x + weights.y + weights.z, 1e-6);
    return first * weights.x + second * weights.y + third * weights.z;
}
@end
