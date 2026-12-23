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

// The light behind a medium, for a light that already holds the medium in front of it, such as what the copy of a view shows behind a surface, so the medium that the surface then takes counts once.
vec3 haylen_media_behind(vec3 light, vec4 medium) {
    return max(light - medium.rgb, vec3(0.0)) / max(medium.a, 1e-3);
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

// The two numbers of a grid that reaches some meters, which lays 24 times as many meters into its last slices as into its first and has some slices in each doubling.
vec2 haylen_media_slices(float reach, float doubling) {
    return vec2(24.0 / reach, doubling);
}

// How dense a medium that thins out with the height is at a height, as a share of its density at the first number of `fall`, whose second number is how fast it thins out in a meter, 0 for a medium that is the same at any height.
float haylen_media_density(float height, vec2 fall) {
    return exp(clamp((fall.x - height) * fall.y, -40.0, 40.0));
}

// How many meters of such a medium, as dense as at the first number of `fall`, a ray crosses from a height over a length, where `climb` is how far each meter of the ray rises.
float haylen_media_height(float height, float climb, float meters, vec2 fall) {
    float thinning = climb * fall.y * meters;
    return haylen_media_density(height, fall) * haylen_media_mean(max(thinning, -40.0)) * meters;
}

// The same meters along a ray without an end, such as one that reaches the sky: a ray that climbs leaves the medium behind and crosses a finite length of it, and any other one crosses more than any light passes.
float haylen_media_endless(float height, float climb, vec2 fall) {
    return haylen_media_density(height, fall) / max(climb * fall.y, 1e-9);
}
@end

// The fog of a view as a function of the ray, which a stage pastes in with `@include_block haylen_fog3d` after `haylen_view_lights3d` of `haylen/3d/draw3d.glsl`, whose block holds its numbers, and `haylen_media3d`.
@block haylen_fog3d
#ifndef HAYLEN_CASTER
// The share of the light behind the fog that it lets through, by the meters of a fog as dense as at its height that the ray crosses past its start.
float haylen_fog_passes(float crossed) {
    float falloff = haylen_fog_light.a;
    if (falloff < 1.5) {
        return clamp(1.0 - crossed * haylen_fog_limits.z, 0.0, 1.0);
    }

    float fade = min(crossed * haylen_fog_numbers.x, 40.0);
    return exp(-(falloff > 2.5 ? fade * fade : fade));
}

// The meters along a ray from the eye to where the view starts, 0 for a view without an oblique plane. The view of a mirror or a portal starts at its surface, which lays what lies in front of it over the image itself.
float haylen_view_reach(vec3 from, vec3 direction) {
    float toward = dot(haylen_view_start.xyz, direction);
    return toward > 0.0 ? max((haylen_view_start.w - dot(haylen_view_start.xyz, from)) / toward, 0.0) : 0.0;
}

// The share of the light that the fog lets through along a ray that the view sees in a direction and that ends at a point of the world after some meters, all of it in a view without fog.
float haylen_fog_through(vec3 point, vec3 direction, float meters) {
    if (haylen_fog_light.a < 0.5) {
        return 1.0;
    }

    float start = max(haylen_fog_numbers.w, haylen_view_reach(point - direction * meters, direction));
    float inside = max(meters - start, 0.0);
    float crossed = haylen_media_height(point.y - direction.y * inside, direction.y, inside, haylen_fog_numbers.yz);
    return 1.0 - (1.0 - haylen_fog_passes(crossed)) * haylen_fog_limits.x;
}

// The share of the light that it lets through along a ray without an end, from the height of the eye.
float haylen_fog_endless(vec3 direction) {
    if (haylen_fog_light.a < 0.5) {
        return 1.0;
    }

    vec3 eye = haylen_lights_eye();
    float height = eye.y + direction.y * max(haylen_fog_numbers.w, haylen_view_reach(eye, direction));
    float crossed = haylen_media_endless(height, direction.y, haylen_fog_numbers.yz);
    return 1.0 - (1.0 - haylen_fog_passes(crossed)) * haylen_fog_limits.x;
}

// The light of the environment from the side that a ray looks toward, for a fog that takes a share of it.
vec3 haylen_fog_around(vec3 direction) {
    return haylen_fog_limits.w > 0.0 ? haylen_environment_irradiance(direction) * 0.318309886 : vec3(0.0);
}

// The light of the fog itself where it hides everything, with its share of the light around it.
vec3 haylen_fog_own(vec3 around) {
    return haylen_fog_light.rgb * mix(vec3(1.0), around, haylen_fog_limits.w);
}

// The light that the fog sends toward the eye along a ray where it hides everything: its own light and the glow of the light that it scatters, without the shadows and the other lights that only the grid of the fog holds.
vec3 haylen_fog_color(vec3 direction) {
    return haylen_fog_own(haylen_fog_around(direction)) + haylen_fog_sun_light.rgb * haylen_media_phase(dot(direction, haylen_fog_sun.xyz), haylen_fog_sun.w);
}

// The fog between the eye and the background of the view in a direction, as the light that it scatters and the share of the background that it lets through.
vec4 haylen_media_sky_fog(vec3 direction) {
    if (haylen_fog_light.a < 0.5) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }

    float hidden = (1.0 - haylen_fog_endless(direction)) * haylen_fog_limits.y;
    return vec4(haylen_fog_color(direction) * hidden, 1.0 - hidden);
}
#endif
@end

// The fog and the air that a view sees at a pixel, which a stage pastes in with `@include_block haylen_view_fog3d` in the place of `haylen_fog3d`, after `haylen_air3d` of `haylen/3d/air3d.glsl`. A view with a grid of the fog reads it up to the distance that the grid reaches, with the lights, the shadows and the volumes that lie in it, and goes on behind it by the function of the ray.
@block haylen_view_fog3d
@include_block haylen_fog3d
#ifndef HAYLEN_CASTER
#ifdef HAYLEN_STORAGE_BUFFERS
// The cells of the grid of the fog, which `haylen/3d/foggrid3d.glsl` fills, column by column, row by row, slice by slice and then eye by eye: the light that the fog scatters toward the eye up to the far side of the cell, times the exposure of the view, and the share of the light behind that side that it lets through, as four half floats.
layout(binding=5) readonly buffer haylen_fog_cells {
    uvec2 haylen_fog_grid_cells[];
};

vec4 haylen_fog_cell(int cell) {
    uvec2 halves = haylen_fog_grid_cells[cell];
    return vec4(unpackHalf2x16(halves.x), unpackHalf2x16(halves.y));
}

// The four cells of a slice around a place between its rows and its columns.
vec4 haylen_fog_slice(int cell, int columns, vec2 share) {
    vec4 top = mix(haylen_fog_cell(cell), haylen_fog_cell(cell + 1), share.x);
    vec4 bottom = mix(haylen_fog_cell(cell + columns), haylen_fog_cell(cell + columns + 1), share.x);
    return mix(top, bottom, share.y);
}

// The fog of the grid between the eye and a distance along the ray of a pixel, counted from the top of the image.
vec4 haylen_fog_gathered(vec2 pixel, int eye, float meters) {
    ivec3 size = ivec3(haylen_fog_grid_size.xyz + 0.5);
    vec2 place = pixel * haylen_fog_grid.x + haylen_fog_grid.yz - 0.5;
    vec2 corner = clamp(floor(place), vec2(0.0), vec2(size.xy - 2));
    vec2 share = clamp(place - corner, 0.0, 1.0);

    // A cell holds the fog up to its far side, so the side in front of the first slice holds none.
    float depth = clamp(haylen_media_slice(meters, haylen_media_slices(haylen_fog_grid.w, haylen_fog_grid_size.w)), 0.0, haylen_fog_grid_size.z);
    int slice = min(int(depth), size.z - 1);
    int area = size.x * size.y;
    int cell = (eye * size.z + slice) * area + int(corner.y) * size.x + int(corner.x);
    vec4 near = slice > 0 ? haylen_fog_slice(cell - area, size.x, share) : vec4(0.0, 0.0, 0.0, 1.0);
    vec4 gathered = mix(near, haylen_fog_slice(cell, size.x, share), depth - float(slice));
    return vec4(gathered.rgb / haylen_eye.w, gathered.a);
}
#endif

// Whether the view has fog or air in front of its surfaces.
bool haylen_has_fog() {
    return haylen_fog_light.a > 0.5 || haylen_fog_grid.x > 0.0 || haylen_air_gas.w > 0.0;
}

// The fog alone along the ray of a pixel, as `haylen_fog_ray` takes it.
vec4 haylen_fog_between(vec3 point, vec3 direction, float meters, vec2 pixel, int eye) {
    vec4 front = vec4(0.0, 0.0, 0.0, 1.0);
    float before = 1.0;
#ifdef HAYLEN_STORAGE_BUFFERS
    if (haylen_fog_grid.x > 0.0) {
        float reach = haylen_fog_grid.w;
        front = haylen_fog_gathered(pixel, eye, min(meters, reach));
        if (meters <= reach) {
            return front;
        }
        before = haylen_fog_through(point - direction * (meters - reach), direction, reach);
    }
#endif
    if (haylen_fog_light.a < 0.5) {
        return front;
    }

    float passes = min(haylen_fog_through(point, direction, meters) / max(before, 1e-6), 1.0);
    return haylen_media_join(front, vec4(haylen_fog_color(direction) * (1.0 - passes), passes));
}

// The fog and the air behind it along the ray of a pixel of an eye that the view sees in a direction and that ends at a point of the world after some meters, as the light that they scatter and the share of the light of the point that they let through.
vec4 haylen_fog_ray(vec3 point, vec3 direction, float meters, vec2 pixel, int eye) {
    vec4 fog = haylen_fog_between(point, direction, meters, pixel, eye);
    if (haylen_air_gas.w <= 0.0) {
        return fog;
    }

    HaylenAirRay air;
    air.gas = haylen_air_gas;
    air.haze = haylen_air_haze;
    air.haze_extinction = haylen_air_haze_extinction;
    air.scattered = haylen_air_scattered;
    air.toward[0] = haylen_air_toward[0].xyz;
    air.toward[1] = haylen_air_toward[1].xyz;
    air.light[0] = haylen_air_light[0].rgb;
    air.light[1] = haylen_air_light[1].rgb;

    vec3 from = point - direction * meters;
    float start = min(haylen_view_reach(from, direction), max(meters, 0.0));
    return haylen_media_join(fog, haylen_air_ray(air, from + direction * start, direction, meters - start));
}

// The fog between the eye and the background of the view, as much of it as the fog lays over the background. The sky already holds its air.
vec4 haylen_fog_background(vec3 direction, vec2 pixel, int eye) {
#ifdef HAYLEN_STORAGE_BUFFERS
    if (haylen_fog_grid.x > 0.0) {
        float reach = haylen_fog_grid.w;
        float before = haylen_fog_through(haylen_lights_eye() + direction * reach, direction, reach);
        float passes = min(haylen_fog_endless(direction) / max(before, 1e-6), 1.0);
        vec4 fog = haylen_media_join(haylen_fog_gathered(pixel, eye, reach), vec4(haylen_fog_color(direction) * (1.0 - passes), passes));
        return vec4(fog.rgb * haylen_fog_limits.y, 1.0 - (1.0 - fog.a) * haylen_fog_limits.y);
    }
#endif
    return haylen_media_sky_fog(direction);
}
#endif
@end

// The fog of a view in front of its surfaces, which a stage pastes in with `@include_block haylen_surface_fog3d` after `haylen_view_fog3d` and `haylen_draw_block3d`.
@block haylen_surface_fog3d
#ifndef HAYLEN_CASTER
// The fog and the air between the eye and a point of the world, as the light that they scatter and the share of the light of the point that they let through. The ray starts at the eye, or for a camera of parallel rays on its plane.
vec4 haylen_media_fog(vec3 point) {
    vec3 direction = haylen_draw_ray_direction(point);
#ifdef HAYLEN_STEREO
    int eye = haylen_stereo_layer;
#else
    int eye = 0;
#endif
    return haylen_fog_ray(point, direction, dot(point - haylen_draw_eye, direction), gl_FragCoord.xy, eye);
}

// The fog in front of a point of the surface that draws, none for a surface whose material takes no fog.
vec4 haylen_draw_fog(vec3 point) {
    return haylen_draw_eye_sides.w > 0.5 ? haylen_media_fog(point) : vec4(0.0, 0.0, 0.0, 1.0);
}

// The light and the alpha of a surface seen through the fog of the view, by how the surface meets what lies behind it. The number `covers` is the share of the light of the fog that the surface hides from what lies behind it, as `haylen_media_blend` takes it, for a surface that covers.
vec4 haylen_fog_surface(vec4 color, vec3 point, float covers) {
    float kind = haylen_draw_eye_sides.w;
    if (kind < 0.5 || !haylen_has_fog()) {
        return color;
    }

    return haylen_media_blend(color, haylen_media_fog(point), kind < 1.5 ? covers : 0.0, kind > 2.5);
}
#endif
@end
