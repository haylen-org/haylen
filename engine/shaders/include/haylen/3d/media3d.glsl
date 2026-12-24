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

// The fog of a view and its volumes of fog as a function of the ray, which a stage pastes in with `@include_block haylen_fog3d` after `haylen_view_lights3d` of `haylen/3d/draw3d.glsl`, whose block holds its numbers, and `haylen_media3d`.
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

// The share of the light that it lets through along a ray without an end, from the height of the place where the ray starts.
float haylen_fog_endless(vec3 from, vec3 direction) {
    if (haylen_fog_light.a < 0.5) {
        return 1.0;
    }

    float height = from.y + direction.y * max(haylen_fog_numbers.w, haylen_view_reach(from, direction));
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

// The most volumes of fog that a view of each tier holds, and the parts that a ray through them splits into.
#ifdef HAYLEN_STORAGE_BUFFERS
const int kHaylenFogVolumes = 32;
#else
const int kHaylenFogVolumes = 8;
#endif
const int kHaylenFogParts = 8;

// The distance of a ray without an end, past every volume.
const float kHaylenFogEndless = 1e7;

// Each volume of fog holds eight rows, which start at eight times its place: the three rows that take a point of the world into the volume, whose faces lie at 1 and -1 along each axis, its density, its anisotropy, 1 for an ellipsoid and 0 for a box, and how many cells of its noise lie in a meter, its own light with the share of it that the environment gives, how far its fade reaches inward along each axis, as a share of half its size, with the strength of its noise, the place of its noise, and the share of each color of a light that it scatters.
int haylen_volume_count() {
    return int(haylen_fog_volume_sun.w + 0.5);
}

// A ray of the world inside a volume, where it starts and how far it goes in a meter.
void haylen_volume_ray(int row, vec3 from, vec3 direction, out vec3 origin, out vec3 along) {
    mat3 turn = mat3(haylen_fog_volumes[row].xyz, haylen_fog_volumes[row + 1].xyz, haylen_fog_volumes[row + 2].xyz);
    origin = from * turn + vec3(haylen_fog_volumes[row].w, haylen_fog_volumes[row + 1].w, haylen_fog_volumes[row + 2].w);
    along = direction * turn;
}

// The meters where a ray enters and leaves the shape of a volume that shrank to a share of its size along each axis. A ray that misses it leaves before it enters, and the middle of the two then lies where it comes nearest.
vec2 haylen_volume_crossing(vec3 origin, vec3 along, vec3 reach, bool rounded) {
    if (rounded) {
        float squared = max(dot(along, along), 1e-12);
        float middle = -dot(origin, along) / squared;
        vec3 nearest = origin + along * middle;
        float inside = (reach.x * reach.x - dot(nearest, nearest)) / squared;
        float half_length = sqrt(max(inside, 0.0));
        return inside > 0.0 ? vec2(middle - half_length, middle + half_length) : vec2(middle + 1e-4, middle - 1e-4);
    }

    vec3 slope = vec3(abs(along.x) < 1e-7 ? 1e-7 : along.x, abs(along.y) < 1e-7 ? 1e-7 : along.y, abs(along.z) < 1e-7 ? 1e-7 : along.z);
    vec3 middle = -origin / slope;
    vec3 half_length = abs(reach / slope);
    vec3 enters = middle - half_length;
    vec3 leaves = middle + half_length;
    return vec2(max(max(enters.x, enters.y), enters.z), min(min(leaves.x, leaves.y), leaves.z));
}

// How whole a volume is at a point inside it, from 0 at its faces to 1 past its fade.
float haylen_volume_share(vec3 place, vec3 fade, bool rounded) {
    vec3 share = rounded ? vec3(clamp((1.0 - dot(place, place)) / fade.x, 0.0, 1.0), 1.0, 1.0) : clamp((1.0 - abs(place)) / fade, 0.0, 1.0);
    share = share * share * (3.0 - 2.0 * share);
    return share.x * share.y * share.z;
}

// The meters of the whole volume that a part of a ray in its fade is worth, by the rule of Gauss of three places, which is exact while the ray crosses the fade of one pair of faces.
float haylen_volume_fade(vec3 origin, vec3 along, float near, float far, vec3 fade, bool rounded) {
    float middle = (near + far) * 0.5;
    float half_length = (far - near) * 0.5;
    if (half_length <= 0.0) {
        return 0.0;
    }

    float aside = half_length * 0.7745966692;
    float share = haylen_volume_share(origin + along * middle, fade, rounded) * 0.8888888889;
    share += (haylen_volume_share(origin + along * (middle - aside), fade, rounded) + haylen_volume_share(origin + along * (middle + aside), fade, rounded)) * 0.5555555556;
    return share * half_length;
}

float haylen_volume_cell(uvec3 cell) {
    uint value = (cell.x & 255u) | ((cell.y & 255u) << 8u) | ((cell.z & 255u) << 16u);
    value = (value ^ (value >> 13u)) * 0x5BD1E995u;
    value = (value ^ (value >> 15u)) * 0x27D4EB2Fu;
    return float((value ^ (value >> 16u)) & 65535u) / 65535.0;
}

// Smooth noise from 0 to 1, which repeats after 256 cells.
float haylen_volume_noise(vec3 point) {
    vec3 first = floor(point);
    vec3 share = point - first;
    share = share * share * (3.0 - 2.0 * share);
    uvec3 cell = uvec3(ivec3(first));
    float sum = 0.0;
    for (int corner = 0; corner < 8; ++corner) {
        uvec3 step_to = uvec3(uint(corner) & 1u, (uint(corner) >> 1u) & 1u, uint(corner) >> 2u);
        vec3 weight = mix(1.0 - share, share, vec3(step_to));
        sum += haylen_volume_cell(cell + step_to) * (weight.x * weight.y * weight.z);
    }
    return sum;
}

// How much denser the noise makes a volume along a part of a ray, whose mean is 1, from some samples of two sizes of puffs. Puffs smaller than the way between two samples fade to their mean, so a long ray shows no grain.
float haylen_volume_puffs(int row, vec3 origin, vec3 along, vec2 span, int samples) {
    float strength = haylen_fog_volumes[row + 5].w;
    if (strength <= 0.0) {
        return 1.0;
    }

    vec3 fade = haylen_fog_volumes[row + 5].xyz;
    bool rounded = haylen_fog_volumes[row + 3].z > 0.5;
    float cells = haylen_fog_volumes[row + 3].w;
    vec3 meters = vec3(1.0 / length(haylen_fog_volumes[row].xyz), 1.0 / length(haylen_fog_volumes[row + 1].xyz), 1.0 / length(haylen_fog_volumes[row + 2].xyz)) * cells;
    float stride = (span.y - span.x) / float(samples);
    vec2 kept = clamp(2.0 - vec2(2.0, 4.0) * stride * cells, 0.0, 1.0) * vec2(2.0, 1.0);
    vec2 sum = vec2(0.0);
    for (int index = 0; index < samples; ++index) {
        vec3 place = origin + along * (span.x + (float(index) + 0.5) * stride);
        vec3 cell = place * meters + haylen_fog_volumes[row + 6].xyz;
        float puff = (haylen_volume_noise(cell) - 0.5) * kept.x + (haylen_volume_noise(cell * 2.0 + 0.37) - 0.5) * kept.y;
        float share = haylen_volume_share(place, fade, rounded) + 1e-4;
        sum += vec2(max(1.0 + strength * puff, 0.0), 1.0) * share;
    }
    return sum.x / sum.y;
}

// How much of the light a volume takes away along the part of a ray that lies in it, as the logarithm of the share that passes.
float haylen_volume_thickness(int row, vec3 origin, vec3 along, vec2 span, int samples) {
    vec4 numbers = haylen_fog_volumes[row + 3];
    vec3 fade = haylen_fog_volumes[row + 5].xyz;
    bool rounded = numbers.z > 0.5;
    vec2 whole = haylen_volume_crossing(origin, along, rounded ? vec3(sqrt(max(1.0 - fade.x, 0.0))) : 1.0 - fade, rounded);
    whole = whole.x > whole.y ? vec2((whole.x + whole.y) * 0.5) : whole;
    whole = clamp(whole, span.xx, span.yy);
    float meters = whole.y - whole.x + haylen_volume_fade(origin, along, span.x, whole.x, fade, rounded) + haylen_volume_fade(origin, along, whole.y, span.y, fade, rounded);
    return numbers.x * meters * haylen_volume_puffs(row, origin, along, span, samples);
}

// The light of a volume itself where it hides everything, with its share of the light around it.
vec3 haylen_volume_own(int row, vec3 around) {
    vec4 light = haylen_fog_volumes[row + 4];
    return light.rgb * mix(vec3(1.0), around, light.a);
}

// The part of a ray between two distances from which on and up to which it lies in volumes, which ends before it starts for a ray that meets none.
vec2 haylen_volumes_span(vec3 from, vec3 direction, float near, float far) {
    vec2 all = vec2(far, near);
    int count = haylen_volume_count();
    for (int index = 0; index < kHaylenFogVolumes; ++index) {
        if (index >= count) {
            break;
        }

        vec3 origin;
        vec3 along;
        haylen_volume_ray(index * 8, from, direction, origin, along);
        vec2 span = haylen_volume_crossing(origin, along, vec3(1.0), haylen_fog_volumes[index * 8 + 3].z > 0.5);
        span = vec2(max(span.x, near), min(span.y, far));
        if (span.x < span.y) {
            all = vec2(min(all.x, span.x), max(all.y, span.y));
        }
    }
    return all;
}

// The light that the fog of the world lets through up to a distance of a ray, for a fog that hides a share of what it hides.
float haylen_fog_left(vec3 from, vec3 direction, float meters, float opacity) {
    return 1.0 - (1.0 - haylen_fog_through(from + direction * meters, direction, meters)) * opacity;
}

// The fog of the world and the volumes between two distances of a ray, where the fog of the world lets the share `last` through up to the second one. The part of the ray that lies in volumes splits into eight, and each volume and the fog of the world give each part what of them lies in it, so whatever lies in front dims what lies behind it, and the order of the volumes never shows.
vec4 haylen_fog_crossed(vec3 from, vec3 direction, float near, float far, float opacity, float last) {
    bool misty = haylen_fog_light.a > 0.5;
    vec3 light = misty ? haylen_fog_color(direction) : vec3(0.0);
    float before = misty && near > 0.0 ? haylen_fog_left(from, direction, near, opacity) : 1.0;
    vec4 gathered = vec4(0.0, 0.0, 0.0, 1.0);
    if (haylen_fog_volume_sun.w > 0.5) {
        float start = max(near, haylen_view_reach(from, direction));
        vec2 inside = haylen_volumes_span(from, direction, start, far);
        if (inside.x < inside.y) {
            vec4 parts[kHaylenFogParts];
            for (int part = 0; part < kHaylenFogParts; ++part) {
                parts[part] = vec4(0.0);
            }

            float width = (inside.y - inside.x) / float(kHaylenFogParts);
            vec3 around = haylen_environment_irradiance(direction) * 0.318309886;
            int count = haylen_volume_count();
            for (int index = 0; index < kHaylenFogVolumes; ++index) {
                if (index >= count) {
                    break;
                }

                int row = index * 8;
                vec3 origin;
                vec3 along;
                haylen_volume_ray(row, from, direction, origin, along);
                vec2 span = haylen_volume_crossing(origin, along, vec3(1.0), haylen_fog_volumes[row + 3].z > 0.5);
                span = vec2(max(span.x, inside.x), min(span.y, inside.y));
                if (span.x >= span.y) {
                    continue;
                }

                float phase = haylen_media_phase(dot(direction, haylen_fog_sun.xyz), haylen_fog_volumes[row + 3].y);
                vec3 shown = haylen_volume_own(row, around) + haylen_fog_volumes[row + 7].rgb * haylen_fog_volume_sun.rgb * phase;
                vec4 thickness = vec4(shown, 1.0) * (haylen_volume_thickness(row, origin, along, span, 10) / (span.y - span.x));
                for (int part = 0; part < kHaylenFogParts; ++part) {
                    float first = inside.x + width * float(part);
                    parts[part] += thickness * max(min(span.y, first + width) - max(span.x, first), 0.0);
                }
            }

            if (misty) {
                float passes = min(haylen_fog_left(from, direction, inside.x, opacity) / max(before, 1e-6), 1.0);
                gathered = vec4(light * (1.0 - passes), passes);
                before *= passes;
            }

            for (int part = 0; part < kHaylenFogParts; ++part) {
                vec4 thickness = parts[part];
                if (misty) {
                    float passes = clamp(haylen_fog_left(from, direction, inside.x + width * float(part + 1), opacity) / max(before, 1e-6), 1e-6, 1.0);
                    thickness += vec4(light, 1.0) * -log(passes);
                    before *= passes;
                }
                gathered = haylen_media_join(gathered, vec4(thickness.rgb * haylen_media_mean(thickness.a), exp(-thickness.a)));
            }
        }
    }

    float passes = min(last / max(before, 1e-6), 1.0);
    return haylen_media_join(gathered, vec4(light * (1.0 - passes), passes));
}

// The fog between the start of a ray and the background of the view in its direction, as the light that it scatters and the share of the background that it lets through. The fog of the world hides its share of the background, and the volumes all that they cover.
vec4 haylen_media_sky_fog(vec3 from, vec3 direction) {
    if (haylen_fog_light.a < 0.5 && haylen_fog_volume_sun.w < 0.5) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }

    float last = 1.0 - (1.0 - haylen_fog_endless(from, direction)) * haylen_fog_limits.y;
    return haylen_fog_crossed(from, direction, 0.0, kHaylenFogEndless, haylen_fog_limits.y, last);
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
    return haylen_fog_light.a > 0.5 || haylen_fog_volume_sun.w > 0.5 || haylen_fog_grid.x > 0.0 || haylen_air_gas.w > 0.0;
}

// The fog alone along the ray of a pixel, as `haylen_fog_ray` takes it.
vec4 haylen_fog_between(vec3 point, vec3 direction, float meters, vec2 pixel, int eye) {
    vec4 front = vec4(0.0, 0.0, 0.0, 1.0);
    float reach = 0.0;
#ifdef HAYLEN_STORAGE_BUFFERS
    if (haylen_fog_grid.x > 0.0) {
        reach = haylen_fog_grid.w;
        front = haylen_fog_gathered(pixel, eye, min(meters, reach));
        if (meters <= reach) {
            return front;
        }
    }
#endif
    if (haylen_fog_light.a < 0.5 && haylen_fog_volume_sun.w < 0.5) {
        return front;
    }

    return haylen_media_join(front, haylen_fog_crossed(point - direction * meters, direction, reach, meters, 1.0, haylen_fog_through(point, direction, meters)));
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

#ifdef HAYLEN_STORAGE_BUFFERS
// The fog of the grid between the eye and a distance along the ray of a pixel, as much of it as the fog lays over the background of the view by its opacity there. The grid holds the fog of the world and the volumes together, so the volumes, which keep all that they hide, take the part of its light that they take of what it hides.
vec4 haylen_fog_gathered_background(vec3 from, vec3 direction, vec2 pixel, int eye, float meters, float opacity) {
    vec4 front = haylen_fog_gathered(pixel, eye, meters);
    if (opacity >= 1.0) {
        return front;
    }

    float misty = haylen_fog_through(from + direction * meters, direction, meters);
    float clouded = haylen_fog_volume_sun.w > 0.5 ? clamp(front.a / max(misty, 1e-6), 1e-6, 1.0) : 1.0;
    float whole = -log(clamp(misty, 1e-6, 1.0)) - log(clouded);
    float share = whole > 1e-5 ? -log(clouded) / whole : 0.0;
    return vec4(front.rgb * mix(opacity, 1.0, share), (1.0 - (1.0 - misty) * opacity) * clouded);
}
#endif

// The ray along which the view sees what lies in a pixel, from the point of the pixel on the near plane, counted from the eye, and the direction that a camera of parallel rays looks along with 1 in its fourth number, or 0 for any other camera. The rays of a camera start at its eye, and parallel ones side by side on its plane.
void haylen_fog_pixel_ray(vec3 near, vec4 facing, out vec3 from, out vec3 direction) {
    bool parallel = facing.w > 0.5;
    from = haylen_lights_eye() + (parallel ? near - facing.xyz * dot(near, facing.xyz) : vec3(0.0));
    direction = parallel ? facing.xyz : normalize(near);
}

// The fog between the start of the ray of a pixel and the background of the view, as much of it as the fog lays over the background. The sky already holds its air.
vec4 haylen_fog_background(vec3 from, vec3 direction, vec2 pixel, int eye) {
#ifdef HAYLEN_STORAGE_BUFFERS
    if (haylen_fog_grid.x > 0.0) {
        float reach = haylen_fog_grid.w;
        float opacity = haylen_fog_light.a > 0.5 ? haylen_fog_limits.y : 1.0;
        vec4 front = haylen_fog_gathered_background(from, direction, pixel, eye, reach, opacity);
        float last = 1.0 - (1.0 - haylen_fog_endless(from, direction)) * opacity;
        return haylen_media_join(front, haylen_fog_crossed(from, direction, reach, kHaylenFogEndless, opacity, last));
    }
#endif
    return haylen_media_sky_fog(from, direction);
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
