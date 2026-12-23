// The air around a planet, which scatters the light of the sun and the moon into the sky: the gas of the air, whose molecules scatter blue light the most, the haze of dust and drops in it, which glows around the sun, and the ozone high above, which keeps the zenith blue once the sun is low.
// Every length is in meters, every density is a share of the light lost in a meter, and heights start at the sea level. The planet is a ball of a radius of thousands of kilometers, so the functions work with heights over it instead of distances from its middle, whose difference a float could not hold.
@include haylen/3d/media3d.glsl

// The math of the air, which binds nothing and which a program pastes after the block `haylen_media3d`.
@block haylen_air3d
// The air: the light that a meter of its gas and of its haze at the sea level scatters, the light that the haze takes away, the light that the ozone takes away at its densest, how fast gas and haze thin out in a meter, the anisotropy of the haze, the light that the ground gives back, the radius of the planet and the height at which the air ends.
struct HaylenAir {
    vec3 gas;
    vec3 haze;
    vec3 haze_extinction;
    vec3 ozone;
    vec3 ground;
    vec2 thinning;
    float anisotropy;
    float radius;
    float top;
};

// The air of the five vectors that the engine writes, whose fourth numbers hold how fast the gas and the haze thin out, the anisotropy, the radius and the height at which the air ends.
HaylenAir haylen_air(vec4 gas, vec4 haze, vec4 haze_extinction, vec4 ozone, vec4 ground) {
    return HaylenAir(gas.rgb, haze.rgb, haze_extinction.rgb, ozone.rgb, ground.rgb, vec2(gas.w, haze.w), haze_extinction.w, ozone.w, ground.w);
}

// The square of the distance from a height to its horizon.
float haylen_air_rise(HaylenAir air, float height) {
    return height * (2.0 * air.radius + height);
}

// How far a direction that looks at the horizon climbs in each meter, 0 at the sea level and below 0 above it.
float haylen_air_horizon(HaylenAir air, float height) {
    return -sqrt(max(haylen_air_rise(air, height), 0.0)) / (air.radius + height);
}

// The height that a ray reaches after some meters, from a height and how far each meter of it climbs there.
float haylen_air_height(HaylenAir air, float height, float climb, float meters) {
    float square = haylen_air_rise(air, height) + (2.0 * (air.radius + height) * climb + meters) * meters;
    return square / (sqrt(max(square + air.radius * air.radius, 0.0)) + air.radius);
}

// How far the direction of a ray climbs in each meter after some meters, for the height that it reaches there.
float haylen_air_climb(HaylenAir air, float height, float climb, float meters, float reached) {
    return clamp(((air.radius + height) * climb + meters) / (air.radius + reached), -1.0, 1.0);
}

// The meters that a ray from inside the air runs to its end.
float haylen_air_to_top(HaylenAir air, float height, float climb) {
    float along = (air.radius + height) * climb;
    float left = (air.top - height) * (2.0 * air.radius + height + air.top);
    return max(sqrt(max(along * along + left, 0.0)) - along, 0.0);
}

// The meters that a ray runs to the ground, or -1 for a ray that misses it.
float haylen_air_to_ground(HaylenAir air, float height, float climb) {
    float along = (air.radius + height) * climb;
    float rise = haylen_air_rise(air, height);
    float inside = along * along - rise;
    return climb >= 0.0 || inside < 0.0 ? -1.0 : rise / (sqrt(inside) - along);
}

// Moves a ray that starts above the air to where it enters it. Returns false for a ray that never meets the air.
bool haylen_air_enter(HaylenAir air, inout float height, inout float climb) {
    if (height <= air.top) {
        return true;
    }

    float along = (air.radius + height) * climb;
    float above = (height - air.top) * (2.0 * air.radius + height + air.top);
    float inside = along * along - above;
    if (climb >= 0.0 || inside <= 0.0) {
        return false;
    }

    float meters = above / (sqrt(inside) - along);
    climb = haylen_air_climb(air, height, climb, meters, air.top);
    height = air.top;
    return true;
}

// The light that a meter of the gas and of the haze scatters at a height, and the light that a meter of the whole air takes away. The ozone lies in a layer that is densest at 25 kilometers and ends 15 kilometers above and below.
void haylen_air_media(HaylenAir air, float height, out vec3 gas, out vec3 haze, out vec3 extinction) {
    vec2 density = exp(-max(height, 0.0) * air.thinning);
    gas = air.gas * density.x;
    haze = air.haze * density.y;
    extinction = gas + air.haze_extinction * density.y + air.ozone * max(1.0 - abs(height - 25000.0) / 15000.0, 0.0);
}

// The share of the light that the gas scatters into each steradian around the eye, for the cosine of the angle between the ray from the eye and the direction to the light.
float haylen_air_phase(float cosine) {
    return 0.0596831037 * (1.0 + cosine * cosine);
}

// The share of the disk of a light that stands over the horizon of a height, for how far the direction to the light climbs in each meter and the angle from the middle of the disk to its edge in radians.
float haylen_air_visible(HaylenAir air, float height, float climb, float edge) {
    float reach = max(edge, 1e-4);
    return smoothstep(-reach, reach, climb - haylen_air_horizon(air, height));
}

// The place in the table of the light that the air lets through, from a height along a direction that meets no ground, and the height and the climb of a place. The table spreads the directions by the length of their way through the air, so it holds the long ways along the horizon as well as the short ones to the zenith.
vec2 haylen_air_through_place(HaylenAir air, float height, float climb) {
    float farthest = sqrt(haylen_air_rise(air, air.top));
    float horizon = sqrt(max(haylen_air_rise(air, height), 0.0));
    float nearest = air.top - height;
    float meters = haylen_air_to_top(air, height, climb);
    return vec2(clamp((meters - nearest) / max(farthest + horizon - nearest, 1e-3), 0.0, 1.0), horizon / farthest);
}

vec2 haylen_air_through_ray(HaylenAir air, vec2 place) {
    float square = haylen_air_rise(air, air.top);
    float horizon = sqrt(square) * place.y;
    float height = horizon * horizon / (sqrt(horizon * horizon + air.radius * air.radius) + air.radius);
    float nearest = air.top - height;
    float meters = mix(nearest, sqrt(square) + horizon, place.x);
    float climb = meters <= 0.0 ? 1.0 : (square - horizon * horizon - meters * meters) / (2.0 * (air.radius + height) * meters);
    return vec2(height, clamp(climb, -1.0, 1.0));
}

// The place in the table of the light that the air scatters more than once, from a height and how far the direction to the light climbs in each meter there.
vec2 haylen_air_scattered_place(HaylenAir air, float height, float climb) {
    return vec2(climb * 0.5 + 0.5, clamp(height / air.top, 0.0, 1.0));
}

// The texture coordinates of a place from 0 to 1 in a table of a size in texels, whose first and last texels hold the values at 0 and 1.
vec2 haylen_air_texel(vec2 place, vec2 size) {
    return (place * (size - 1.0) + 0.5) / size;
}

// The texture coordinates of a direction in the table of the sky, whose rows spread from the horizon toward the zenith above it and toward the ground below it, closest together at the horizon, where the sky changes the fastest. The two halves never blend into each other.
vec2 haylen_air_sky_place(vec3 direction, float horizon, float rows) {
    float edge = asin(clamp(horizon, -1.0, 1.0));
    float angle = asin(clamp(direction.y, -1.0, 1.0)) - edge;
    float share = sqrt(clamp(angle >= 0.0 ? angle / (1.57079633 - edge) : -angle / max(1.57079633 + edge, 1e-4), 0.0, 1.0));
    float offset = 0.5 / rows + share * (0.5 - 1.0 / rows);
    float turn = abs(direction.x) + abs(direction.z) < 1e-7 ? 0.0 : atan(direction.x, -direction.z);
    return vec2(turn * 0.159154943 + 0.5, angle >= 0.0 ? 0.5 + offset : 0.5 - offset);
}

vec3 haylen_air_sky_direction(vec2 place, float horizon, float rows) {
    float edge = asin(clamp(horizon, -1.0, 1.0));
    bool above = place.y >= 0.5;
    float share = clamp((abs(place.y - 0.5) - 0.5 / rows) / (0.5 - 1.0 / rows), 0.0, 1.0);
    float angle = above ? edge + share * share * (1.57079633 - edge) : edge - share * share * (1.57079633 + edge);
    float turn = (place.x - 0.5) * 6.28318531;
    return vec3(sin(turn) * cos(angle), sin(angle), -cos(turn) * cos(angle));
}

// The numbers of the air between the eye and a surface near the sea level, where the ground is flat and the light of the sun and the moon is the same at every point: the light that a meter of gas and of haze scatters at the sea level with how fast each thins out, the light that the haze takes away with its anisotropy, the light that reaches the eye after more than one scattering with the height of the sea level in the world, and for the sun and the moon the direction toward each and its light at the eye.
struct HaylenAirRay {
    vec4 gas;
    vec4 haze;
    vec4 haze_extinction;
    vec4 scattered;
    vec3 toward[2];
    vec3 light[2];
};

// The air between the eye and a surface in closed form, for a program that reads no table and no cells: the light that it scatters toward the eye and the share of the light of the surface that it lets through, a mean of the three colors by their luminance.
vec4 haylen_air_ray(HaylenAirRay numbers, vec3 from, vec3 direction, float meters) {
    float sea = numbers.scattered.w;
    vec3 gas = numbers.gas.rgb * haylen_media_height(from.y, direction.y, meters, vec2(sea, numbers.gas.w));
    float hazy = haylen_media_height(from.y, direction.y, meters, vec2(sea, numbers.haze.w));
    vec3 haze = numbers.haze.rgb * hazy;
    vec3 light = numbers.scattered.rgb * (gas + haze);
    for (int body = 0; body < 2; ++body) {
        float cosine = dot(direction, numbers.toward[body]);
        light += numbers.light[body] * (gas * haylen_air_phase(cosine) + haze * haylen_media_phase(cosine, numbers.haze_extinction.w));
    }

    vec3 fade = gas + numbers.haze_extinction.rgb * hazy;
    return vec4(light * haylen_media_mean(fade), exp(-dot(fade, vec3(0.2126, 0.7152, 0.0722))));
}
@end
