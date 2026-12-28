// The rain of a storm that falls far from the eye: three sheets, each a ring of wall around the camera, so a house, a tree or the ground in front of a sheet hides it as it hides everything else. The first texture coordinate names the sheet.
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The middle of the mesh stands at the eye, so a place of it is the way that the eye looks toward it.
void haylen_vertex(inout HaylenVertex v) {
    v.custom0 = vec4(v.object_position, v.uv.x);
}
@end

@block surface_fragment
layout(binding=6) uniform rain_look {
    // The light that the rain gives back in linear light, with the strength of the storm in its alpha.
    vec4 rain_light;
    // The seconds of the rain.
    vec4 rain_time;
};

const float TURN = 6.2831853;

// The radius of each sheet, the width of a column, the width of a drop and the height that each drop has for itself, in meters.
const vec4 SHEETS[3] = vec4[3](vec4(7.0, 0.3, 0.007, 1.5), vec4(15.0, 0.42, 0.011, 2.1), vec4(32.0, 0.62, 0.02, 3.2));

// What sets the drops of a sheet apart from those of the others, and the most that it covers.
const vec2 SHARES[3] = vec2[3](vec2(0.0, 0.55), vec2(0.37, 0.5), vec2(0.74, 0.42));

float rain_hash(vec2 cell) {
    vec2 turned = fract(cell * vec2(0.1031, 0.1137));
    turned += dot(turned, turned.yx + 33.33);
    return fract((turned.x + turned.y) * turned.x);
}

// The share of a pixel that a sheet covers toward a direction, whose columns each let one drop after the other fall. A drop thinner than a pixel, the angle `pixel`, stays a pixel wide and gets fainter, so far rain never flickers.
float rain_sheet(vec3 direction, float pixel, vec4 shape, float seed) {
    float flatness = length(direction.xz);
    float columns = floor(TURN * shape.x / shape.y + 0.5);
    float height = direction.y * shape.x / max(flatness, 0.05);
    float across = (atan(direction.x, -direction.z) / TURN + 0.5) * columns + height * 0.09 / shape.y + seed;
    float column = floor(across);
    float pace = rain_hash(vec2(column + 7.0, seed * 35.0 + 3.0));
    float fall = (height + rain_time.x * (15.0 + 5.0 * pace)) / shape.w + pace * 29.0;
    float row = floor(fall);
    if (rain_hash(vec2(column + 31.0, row + seed * 154.0)) > 0.62 * rain_light.a) {
        return 0.0;
    }

    float grain = pixel * shape.x / shape.y;
    float thin = shape.z * 0.5 / shape.y;
    float wide = max(thin, grain * 0.55);
    float middle = 0.25 + 0.5 * rain_hash(vec2(column + 57.0, row + 5.0));
    float line = 1.0 - smoothstep(wide * 0.4, wide + grain * 0.6, abs(across - column - middle));
    float run = fall - row;
    float drop = smoothstep(0.0, 0.12, run) * (1.0 - smoothstep(0.25, 0.62, run));
    return line * drop * min(1.0, thin / wide + 0.25) * smoothstep(0.25, 0.5, flatness);
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 direction = normalize(f.custom0.xyz);
    float pixel = length(fwidth(direction)) * 0.7;
    int sheet = int(f.custom0.w + 0.5);
    float cover = rain_sheet(direction, pixel, SHEETS[sheet], SHARES[sheet].x) * SHARES[sheet].y;

    // A drop lets six tenths of what lies behind it through and adds its own light.
    s.base_color = rain_light.rgb;
    s.alpha = cover;
    s.additive = 0.6;
}
@end

@variants surface3d (normal) (uv)
