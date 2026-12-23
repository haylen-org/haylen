// The light that a medium, such as fog, haze, smoke, clouds, water or the air, scatters toward the eye and the light that it lets through, which the fog of the views, the volumes, the sky and the water of 3D share.
// Every length is in meters, every density is a share of the light lost in a meter, and every light is linear and comes before the exposure of the view.
// What a part of a ray holds is a `vec4`: the light that the part scatters toward the eye, already dimmed by what lies in front of it, and the share of the light behind the part that reaches the eye, 1 for a part without a medium.

// The math of a medium, which binds nothing and which a program pastes into any of its stages with `@include_block haylen_media3d`.
@block haylen_media3d
// The mean share of the light that passes the points of a part of a ray as the light fades along it, by how much the whole part fades it: `(1 - exp(-fade)) / fade`, whose series takes over near 0, where the difference would lose its digits.
float haylen_media_mean(float fade) {
    return abs(fade) < 1e-2 ? 1.0 - fade * (0.5 - fade / 6.0) : (1.0 - exp(-fade)) / fade;
}

vec3 haylen_media_mean(vec3 fade) {
    return vec3(haylen_media_mean(fade.r), haylen_media_mean(fade.g), haylen_media_mean(fade.b));
}

// The share of the light that a medium scatters into each steradian around the eye, by the phase function of Henyey and Greenstein, for the cosine of the angle between the ray from the eye and the direction to the light. An anisotropy of 0 scatters the same to every side, one near 1 sends the light on, so a fog glows around the sun, and one near -1 sends it back.
float haylen_media_phase(float cosine, float anisotropy) {
    float square = anisotropy * anisotropy;
    float spread = max(1.0 + square - 2.0 * anisotropy * cosine, 1e-6);
    return 0.0795774715 * (1.0 - square) / (spread * sqrt(spread));
}

// The phase of two lobes, whose anisotropies are the first two numbers and whose third is the share of the second one, such as a cloud that glows around the sun and still shines on the side that faces it.
float haylen_media_phases(float cosine, vec3 lobes) {
    return mix(haylen_media_phase(cosine, lobes.x), haylen_media_phase(cosine, lobes.y), lobes.z);
}

// Adds the next step of a march from the eye into a medium, which starts at `vec4(0.0, 0.0, 0.0, 1.0)`: the light that reaches the step times its phase, the share of it that a meter scatters and the share of the light behind that a meter takes away. The light fades along the step as well as behind it, so the result of an even medium is the same for any count of steps.
vec4 haylen_media_step(vec4 gathered, vec3 light, float scattering, float extinction, float meters) {
    float fade = extinction * meters;
    float reach = gathered.a * scattering * meters * haylen_media_mean(fade);
    return vec4(gathered.rgb + light * reach, gathered.a * exp(-fade));
}

// The same step for a medium that takes away a share of its own of each color, such as the air, whose source is the light that reaches the step already times its phase and what a meter scatters of each color. The march starts with no light gathered and with all of it through.
void haylen_media_step(inout vec3 gathered, inout vec3 through, vec3 source, vec3 extinction, float meters) {
    vec3 fade = extinction * meters;
    gathered += through * source * haylen_media_mean(fade) * meters;
    through *= exp(-fade);
}

// Joins two parts of one ray, the first in front of the second.
vec4 haylen_media_join(vec4 front, vec4 behind) {
    return vec4(front.rgb + front.a * behind.rgb, front.a * behind.a);
}

// Lays a medium in front of a light that hides whatever lies behind it, such as an opaque surface.
vec3 haylen_media_cover(vec3 light, vec4 medium) {
    return light * medium.a + medium.rgb;
}

// Lays a medium in front of a surface that blends with an image whose surfaces already have theirs, so what shows through the surface never takes the medium twice. The number `covers` is the share of the light of the medium that the surface hides from what lies behind it: 1 for a surface whose light its alpha still multiplies, the alpha itself for one whose light is already multiplied by it, 0 for one that adds its light or takes it away, and what lies between for a surface that adds a share of its light. A surface that multiplies what lies behind it keeps its color and gives up its alpha instead, so it fades to a surface that changes nothing.
vec4 haylen_media_blend(vec4 color, vec4 medium, float covers, bool multiplies) {
    return multiplies ? vec4(color.rgb, color.a * medium.a) : vec4(color.rgb * medium.a + medium.rgb * covers, color.a);
}

// The slice of a grid along the depth of a view that holds a depth, and the depth where a slice starts, for the two numbers of the grid: how fast its slices grow and how many of them lie in each doubling. The slices near the camera are close to even and those far from it grow with the depth, as `slice = log2(1 + depth * x) * y`.
float haylen_media_slice(float depth, vec2 slices) {
    return log2(1.0 + max(depth, 0.0) * slices.x) * slices.y;
}

float haylen_media_depth(float slice, vec2 slices) {
    return (exp2(slice / slices.y) - 1.0) / slices.x;
}

// How dense a medium that thins out with the height is at a height, as a share of its density at the first number of `fall`, whose second number is how fast it thins out in a meter, 0 for a medium that is the same at any height.
float haylen_media_density(float height, vec2 fall) {
    return exp(clamp((fall.x - height) * fall.y, -40.0, 40.0));
}

// How many meters of such a medium, as dense as at the first number of `fall`, a ray crosses from a height over a length, where `climb` is how far each meter of the ray rises.
float haylen_media_height(float height, float climb, float meters, vec2 fall) {
    float thinning = climb * fall.y * meters;
    return haylen_media_density(height, fall) * haylen_media_mean(clamp(thinning, -40.0, 40.0)) * meters;
}

// The same meters along a ray without an end, such as one that reaches the sky: a ray that climbs leaves the medium behind and crosses a finite length of it, and any other one crosses more than any light passes.
float haylen_media_endless(float height, float climb, vec2 fall) {
    return haylen_media_density(height, fall) / max(climb * fall.y, 1e-9);
}
@end
