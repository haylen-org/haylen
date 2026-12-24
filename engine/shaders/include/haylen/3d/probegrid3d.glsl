// The light of the probes that a grid of light probes and a reflection probe of 3D hold, which the programs that fill their pages and the surfaces that read them share.

// The sphere folded over an octahedron around the up axis, whose upper half fills the middle of a square and whose lower half its corners.
@block haylen_probe_octahedron3d
// The place of a direction in the square, from 0 to 1 along each side.
vec2 haylen_probe_place(vec3 direction) {
    vec3 share = direction / max(abs(direction.x) + abs(direction.y) + abs(direction.z), 1e-12);
    vec2 side = vec2(share.x >= 0.0 ? 1.0 : -1.0, share.z >= 0.0 ? 1.0 : -1.0);
    vec2 place = share.y >= 0.0 ? share.xz : (1.0 - abs(share.zx)) * side;
    return place * 0.5 + 0.5;
}

// The direction of a place of the square. A place past an edge comes back mirrored across the middle of that edge, where the octahedron goes on.
vec3 haylen_probe_direction(vec2 place) {
    vec2 folded = place * 2.0 - 1.0;
    if (abs(folded.x) > 1.0) {
        folded = vec2((folded.x > 0.0 ? 2.0 : -2.0) - folded.x, -folded.y);
    }
    if (abs(folded.y) > 1.0) {
        folded = vec2(-folded.x, (folded.y > 0.0 ? 2.0 : -2.0) - folded.y);
    }

    float height = 1.0 - abs(folded.x) - abs(folded.y);
    vec2 side = vec2(folded.x >= 0.0 ? 1.0 : -1.0, folded.y >= 0.0 ? 1.0 : -1.0);
    vec2 across = height >= 0.0 ? folded : (1.0 - abs(folded.yx)) * side;
    return normalize(vec3(across.x, height, across.y));
}
@end

// Seven vectors hold the light of a probe: the first seven harmonics in their colors, the eighth in the alphas of the first three, the ninth in those of the next three and the weight of the probe in the last one, by which every number is multiplied.
@block haylen_probe_harmonics3d
// The nine spherical harmonics along a direction, each times the scale that turns light into the illuminance of a surface, in the order of `LightHarmonics3D`.
void haylen_probe_harmonics(vec3 d, out float harmonics[9]) {
    harmonics[0] = 0.282095 * 3.14159265;
    harmonics[1] = 0.488603 * 2.09439510 * d.y;
    harmonics[2] = 0.488603 * 2.09439510 * d.z;
    harmonics[3] = 0.488603 * 2.09439510 * d.x;
    harmonics[4] = 1.092548 * 0.78539816 * d.x * d.y;
    harmonics[5] = 1.092548 * 0.78539816 * d.y * d.z;
    harmonics[6] = 0.315392 * 0.78539816 * (3.0 * d.z * d.z - 1.0);
    harmonics[7] = 1.092548 * 0.78539816 * d.x * d.z;
    harmonics[8] = 0.546274 * 0.78539816 * (d.x * d.x - d.y * d.y);
}

// The share of the light along a direction that one of the seven vectors takes.
vec4 haylen_probe_share(int vector, vec3 light, float harmonics[9]) {
    float extra = vector == 6 ? 0.0 : light[vector % 3] * harmonics[vector < 3 ? 7 : 8];
    return vec4(light * harmonics[vector], extra);
}

// The illuminance that the seven vectors give a surface that faces a direction and one that faces away from it. The harmonics of the first order turn their sign with the direction, and the others keep it. A direction of no length leaves the constant one alone, the mean over every direction.
void haylen_probe_light(vec4 held[7], vec3 m, out vec3 front, out vec3 back) {
    vec3 odd = 0.488603 * (held[1].rgb * m.y + held[2].rgb * m.z + held[3].rgb * m.x);
    vec3 even = held[0].rgb * 0.282095 + held[4].rgb * (1.092548 * m.x * m.y) + held[5].rgb * (1.092548 * m.y * m.z) + held[6].rgb * (0.315392 * (3.0 * m.z * m.z - dot(m, m)));
    even += vec3(held[0].a, held[1].a, held[2].a) * (1.092548 * m.x * m.z) + vec3(held[3].a, held[4].a, held[5].a) * (0.546274 * (m.x * m.x - m.y * m.y));
    front = max(even + odd, vec3(0.0));
    back = max(even - odd, vec3(0.0));
}
@end

// What a probe of a grid that follows its world sees, by which a point takes its light only as far as nothing stands between them. The distances count in the reach of the grid, half as much again as the diagonal of a cell of its probes, past which none counts. A probe keeps the nearness of what it sees, 1 over the distance: across a flat wall it changes evenly with the direction, while the distance runs away where the wall slants, so the nearness spreads little there and the floor behind a wall stays as dark as the wall itself.
@block haylen_probe_sight3d
float haylen_probe_reach(vec3 cell) {
    return 1.5 * length(cell);
}

// The largest nearness that a probe keeps, whose square a half float still holds.
const float kHaylenProbeNearest = 200.0;

// The nearness of a distance, 1 at the reach of the grid and past it.
float haylen_probe_nearness(float distance) {
    return clamp(1.0 / max(distance, 1e-6), 1.0, kHaylenProbeNearest);
}

// The share of a probe that a point sees at a distance, from the mean of the nearness that the probe sees along that way and the mean of its squares, by the eighth power of the bound of Chebyshev. The spread is at least what the half floats of the two means may miss. A probe behind a wall keeps next to nothing, so it counts only where every other one stands behind a wall too.
float haylen_probe_sight(vec2 seen, float distance) {
    float beyond = seen.x - haylen_probe_nearness(distance);
    if (beyond <= 0.0) {
        return 1.0;
    }

    float square = seen.x * seen.x;
    float spread = max(seen.y - square, 0.002 * square);
    float share = spread / (spread + beyond * beyond);
    share *= share;
    share *= share;
    return max(share * share, 1e-4);
}

// How much a probe counts for a surface by the side that it stands on, for the way from the probe to the surface.
float haylen_probe_facing(vec3 way, vec3 normal) {
    float facing = 0.5 - 0.5 * dot(way / max(length(way), 1e-6), normal);
    return facing * facing + 0.2;
}
@end
