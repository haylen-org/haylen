// The surface of water on the surface contract of `haylen/3d/surface3d.glsl`: a flat grid whose vertices the Gerstner waves of its material move, the same waves that `math::GerstnerWaves3D` gives the buoyancy of 3D physics, so what floats rides the waves it shows, with the normal of the waves at each vertex, ripples that scroll over them, foam on the sharp crests, the light that passes through it where the view draws transmission, a fade by the depth of the water over what lies under it for a soft material, so the shallows show their bed and the line where it meets a hull is soft, and no water inside the boxes that keep it out, such as the dry hold of a boat. The water of a wind also reads the short waves of its spectrum, which the compute programs of `waterwaves3d.glsl` sum into images: they move the vertices where the grid is fine enough to follow them, tilt the normal of every pixel in place of the ripples and add the foam of their own crests.
@include haylen/3d/surface3d.glsl

@block water3d_maps
// Where the textures lie that `Water3D` keeps. The short waves of a wind: 1 while the water draws them, and for each of their three squares 1 over its length in meters, how far the zero of the world lies inside it along both axes and its texels in a meter. The first layer of the waves now and of those in the frame before. The wake of what pushes the water: the scale and the offset that turn a place of the world into its square with the texels along a side, and the seconds from its last step to now and to the frame before, the length of a texel in meters and 1 while the water draws it.
layout(binding=7) uniform water3d_places {
    vec4 water_detail;
    vec4 water_cascades[3];
    vec4 water_layers;
    vec4 water_wake[2];
};
@end

@block surface_vertex
@include_block water3d_maps
// The waves: their count, the time of the waves in seconds and its value in the frame before, which `Water3D` writes from the time of the water of the physics, so what floats rides the waves that show, and two rows for each wave: its direction on the plane with its wave number and its frequency, then its amplitude in meters, how far it moves the water along its direction, its phase, and how much it lifts the normal at its crests. Then the cells of the grid that the waves move, which `water_grid` gives: the size in meters of a cell under the camera and how much it grows for each meter away from the camera. Then what pushes the water, which `Water3D` writes: the place of each pusher on the plane, its radius in meters, 0 for none, and how deep the water sinks under it in meters.
layout(binding=1) uniform water3d_waves {
    vec4 water_count;
    vec4 water_waves[32];
    vec4 water_grid;
    vec4 water_pushers[8];
};

// How far the short waves move the water, a layer for each square now and in the frame before.
layout(binding=0) uniform texture2DArray water_displacement;
layout(binding=0) uniform sampler water_displacement_sampler;

// The height of the wake over the waves and how fast it rises.
layout(binding=1) uniform texture2D water_wake_heights;
layout(binding=1) uniform sampler water_wake_heights_sampler;

// The short waves at a place at rest on cells of the size, whose mip level leaves out the waves that the cells are too large to follow, as the long ones fade.
vec3 water3d_displacement(vec2 rest, float cell, bool previous) {
    float layer = previous ? water_layers.y : water_layers.x;
    vec3 moved = vec3(0.0);
    for (int index = 0; index < 3; ++index) {
        vec4 cascade = water_cascades[index];
        vec3 place = vec3(rest * cascade.x + cascade.yz, layer + float(index));
        float level = log2(max(cell * 2.0 * cascade.w, 1.0));
        moved += textureLod(sampler2DArray(water_displacement, water_displacement_sampler), place, level).xyz;
    }
    return moved;
}

void haylen_vertex(inout HaylenVertex v) {
    vec2 rest = v.world_position.xz;
    vec3 moved = vec3(0.0);
    vec2 slope = vec2(0.0);
    float lift = 0.0;
    int count = clamp(int(water_count.x + 0.5), 0, 16);
    float time = v.previous ? water_count.z : water_count.y;
    float cell = water_grid.x + water_grid.y * distance(rest, v.eye.xz);
    for (int index = 0; index < count; ++index) {
        vec4 wave = water_waves[index * 2];
        vec4 shape = water_waves[index * 2 + 1];
        float angle = wave.z * dot(wave.xy, rest) - wave.w * time + shape.z;
        float sine = sin(angle);
        float cosine = cos(angle);

        // A grid follows a wave only with more than two cells along its length, so a wave fades out where the cells grow past a quarter of its length and is gone where they reach half of it, and a sea on cells that grow with the distance draws no false lines where its waves are finer than its cells.
        float shown = 1.0 - smoothstep(0.25, 0.5, cell * wave.z / 6.2831853);
        moved += shown * vec3(wave.x * shape.y * cosine, shape.x * sine, wave.y * shape.y * cosine);
        slope += shown * wave.xy * wave.z * shape.x * cosine;
        lift += shown * shape.w * sine;
    }

    // What pushes the water, such as a boat or a person who wades through it, sinks it under its middle and lifts it in a ring around it, where it foams.
    float stirred = 0.0;
    for (int index = 0; index < 8; ++index) {
        vec4 pusher = water_pushers[index];
        if (pusher.z > 0.0) {
            vec2 away = (rest - pusher.xy) / pusher.z;
            float reach = length(away);
            float sunk = exp(-2.0 * reach * reach);
            float past = (reach - 1.4) * 3.0;
            float ring = exp(-past * past);
            moved.y += pusher.w * (0.5 * ring - sunk);
            slope += away / max(reach, 1e-4) * pusher.w * (4.0 * reach * sunk - 3.0 * past * ring) / pusher.z;
            stirred = max(stirred, ring * clamp(pusher.w * 10.0, 0.0, 1.0));
        }
    }

    if (water_detail.x > 0.0) {
        moved += water3d_displacement(rest, cell, v.previous);
    }

    // The wake runs on from its last step by its speed, so it moves in every frame, and it fades as the waves do where the cells grow past the waves that a square of its size holds.
    if (water_wake[1].w > 0.0) {
        vec2 at = rest * water_wake[0].x + water_wake[0].yz;
        vec2 inside = step(vec2(0.0), at) * step(at, vec2(1.0));
        vec2 wake = textureLod(sampler2D(water_wake_heights, water_wake_heights_sampler), at, 0.0).xy * inside.x * inside.y;
        float since = v.previous ? water_wake[1].y : water_wake[1].x;
        moved.y += (wake.x + wake.y * since) * (1.0 - smoothstep(0.0125, 0.025, cell * water_wake[0].x));
    }

    v.world_position += moved;
    v.world_normal = normalize(vec3(-slope.x, 1.0 - lift, -slope.y));
    v.custom0 = vec4(lift, rest, stirred);
}
@end

@block surface_fragment
@include_block water3d_maps
// The look of the water: its color in linear light with its alpha, the color of its foam with the sharpness of the crests where the foam starts, which reaches the mean steepness of the waves where all their crests meet, its roughness, the strength of the ripples, their size in meters and their speed in meters per second, and the light that passes through it: its share, its thickness in meters and the distance in meters at which it keeps the share of its color. Then the boxes where the water never shows, such as the dry hold of a boat, which `Water3D` writes: their count, and three rows for each box that take a point of the world into the box, which spans -1 to 1 on each axis. Then what `Water3D` writes of the ripples and the foam of a world whose origin moved, and the current that carries them: its velocity along `x` and `z`, 1 while the water flows and 1 while a map adds the velocity of each place, with the scale and the offset that turn a place of the world into the coordinates of the map.
layout(binding=6) uniform water3d_material {
    vec4 water_color;
    vec4 water_foam;
    vec4 water_surface;
    vec4 water_transmission;
    vec4 water_exclusion_count;
    vec4 water_exclusions[24];
    vec4 water_ripples;
    vec4 water_cells[3];
    vec4 water_flow;
    vec4 water_flow_place;
    vec4 water_reflection;
    vec4 water_mirrors[20];
};

// The slope of the short waves along both axes, the sharpness of their crests and the mean square of the slope, a layer for each square.
layout(binding=2) uniform texture2DArray water_slopes;
layout(binding=2) uniform sampler water_slopes_sampler;

// The height of the wake over the waves, how fast it rises and its foam.
layout(binding=3) uniform texture2D water_wake_map;
layout(binding=3) uniform sampler water_wake_map_sampler;

// The wake at coordinates of its square, and still water outside of it.
vec3 water3d_wake(vec2 at) {
    vec2 inside = step(vec2(0.0), at) * step(at, vec2(1.0));
    return textureLod(sampler2D(water_wake_map, water_wake_map_sampler), at, 0.0).xyz * inside.x * inside.y;
}

// The velocity of the current at each place of its map along `x` and `z` of the world, in meters per second.
layout(binding=4) uniform texture2D water_flow_map;
layout(binding=4) uniform sampler water_flow_map_sampler;

#ifdef HAYLEN_LIT
// The world as the water mirrors it in the view, in linear light times the exposure of the view. It takes a slot past those of the materials of apps and reads through the sampler of the lights, since the other textures of the water take the ones that materials have.
layout(binding=20) uniform texture2D water_mirror;

// The index of refraction of water, and the meters that a reflection over the screen looks ahead.
const float kWaterIndex = 1.333;
const float kWaterReach = 200.0;

// The light of the mirrored world that a ray from the water meets, with the share of the sky that it takes the place of. The ray meets the mirrored world as far from the water as the eye stands from it, so the waves tilt what lies far away more than what stands in the water.
vec4 water3d_mirrored(vec3 point, vec3 direction, float roughness) {
    vec4 reached = vec4(point + direction * distance(haylen_eye.xyz, point), 1.0);
    int count = int(water_reflection.y + 0.5);
    for (int index = 0; index < count; ++index) {
        vec4 view = water_mirrors[index * 5];
        float ahead = dot(water_mirrors[index * 5 + 3], reached);
        if (abs(view.x - haylen_screen_light.w) > 0.5 || ahead <= 0.0) {
            continue;
        }

        vec4 inside = water_mirrors[index * 5 + 4];
        vec2 at = clamp(vec2(dot(water_mirrors[index * 5 + 1], reached), dot(water_mirrors[index * 5 + 2], reached)) / ahead, inside.xy, inside.zw);
        vec2 texels = vec2(textureSize(sampler2D(water_mirror, haylen_linear_sampler), 0));
        vec4 found = textureLod(sampler2D(water_mirror, haylen_linear_sampler), at, log2(max(texels.x, texels.y)) * roughness);
        return vec4(found.rgb / max(found.a, 1e-4) / view.w, found.a);
    }
    return vec4(0.0);
}

// The light that deep water gives off to every side, its color under the light of the sky above and of the suns.
vec3 water3d_depths(vec3 point) {
    vec3 light = haylen_sky_light(point, vec3(0.0, 1.0, 0.0));
    int count = int(haylen_light_counts.x + 0.5);
    for (int index = 0; index < count; ++index) {
        vec4 direction = haylen_light_direction(index);
        if (haylen_light_type(direction) == 0) {
            light += haylen_light_color(index).rgb * max(-direction.y, 0.0) / kHaylenPi;
        }
    }
    return water_color.rgb * light;
}

// The surface from under the water: a window onto the sky that the water bends together overhead, and around it the mirror of the depths, since past that angle no light leaves the water. A surface that blends covers only what it mirrors, so the window shows what lies behind it.
void water3d_from_below(HaylenFragment f, float foam, inout HaylenSurface s) {
    float cosine = clamp(dot(s.normal, f.view_direction), 0.0, 1.0);
    float bent = 1.0 - kWaterIndex * kWaterIndex * (1.0 - cosine * cosine);
    float mirrored = 1.0;
    vec3 above = vec3(0.0);
    if (bent > 0.0) {
        float leaving = sqrt(bent);
        vec2 waves = vec2((kWaterIndex * cosine - leaving) / (kWaterIndex * cosine + leaving), (cosine - kWaterIndex * leaving) / (cosine + kWaterIndex * leaving));
        mirrored = 0.5 * dot(waves, waves);
        vec3 out_of_water = refract(-f.view_direction, s.normal, kWaterIndex);
#ifdef HAYLEN_TRANSMISSION
        // What the view shows there counts only where it lies behind the surface.
        vec3 place = haylen_transmission_place(vec4(out_of_water, 0.0));
        place.z *= haylen_ray_scene(place.xy) * f.view_depth < 1.0 ? 1.0 : 0.0;
        above = haylen_transmission_light(f.world_position, place, out_of_water, 0.0);
#else
        above = haylen_sky_light(f.world_position, out_of_water);
#endif
    }

#ifdef HAYLEN_TRANSMISSION
    bool covers = true;
#else
    bool covers = haylen_draw_settings.z < 0.5;
#endif
    vec3 depths = water3d_depths(f.world_position);
    s.base_color = water_foam.rgb * foam;
    s.emission = (covers ? mix(above, depths, mirrored) : depths) * (1.0 - foam);
    s.alpha = covers ? 1.0 : mix(mirrored, 1.0, foam);
    s.transmission = 0.0;
    s.reflection = vec4(0.0, 0.0, 0.0, 1.0);
}
#endif

// The seconds after which the pattern that the current carries starts over.
const float kWaterFlowPeriod = 2.0;

// A value of 0 to 1 that hashes a cell of the plane, the same on every graphics API.
float water3d_hash(vec2 cell) {
    vec3 seeded = fract(vec3(cell.xyx) * 0.1031);
    seeded += dot(seeded, seeded.yzx + 33.33);
    return fract((seeded.x + seeded.y) * seeded.z);
}

// Value noise of 0 to 1 that blends the hashes of the corners of its cell smoothly, which fades to its mean of 0.5 where a cell spans less than two pixels, so far foam never breaks into specks.
float water3d_noise(vec2 at, vec4 moved) {
    vec2 place = at + moved.zw;
    vec2 cell = floor(place) + moved.xy;
    vec2 inside = fract(place);
    vec2 blend = inside * inside * (3.0 - 2.0 * inside);
    float bottom = mix(water3d_hash(cell), water3d_hash(cell + vec2(1.0, 0.0)), blend.x);
    float top = mix(water3d_hash(cell + vec2(0.0, 1.0)), water3d_hash(cell + vec2(1.0, 1.0)), blend.x);
    float shown = 1.0 - smoothstep(0.25, 0.5, max(fwidth(place.x), fwidth(place.y)));
    return mix(0.5, mix(bottom, top, blend.y), shown);
}

// The water inside an exclusion is cut away in every pass, so a dry hold shows its floor through the waves around it.
float haylen_coverage(HaylenFragment f) {
    int exclusions = clamp(int(water_exclusion_count.x + 0.5), 0, 8);
    vec4 place = vec4(f.world_position, 1.0);
    float covered = 1.0;
    for (int index = 0; index < exclusions; ++index) {
        vec3 inside = vec3(dot(water_exclusions[index * 3], place), dot(water_exclusions[index * 3 + 1], place), dot(water_exclusions[index * 3 + 2], place));
        if (max(abs(inside.x), max(abs(inside.y), abs(inside.z))) < 1.0) {
            covered = 0.0;
        }
    }
    return covered;
}

// The short waves of a pixel: their slope, their sharpness and the mean square of the slopes that the pixel is too large to show.
vec4 water3d_slopes(vec2 rest) {
    vec2 across = dFdx(rest) * haylen_texture_scale();
    vec2 along = dFdy(rest) * haylen_texture_scale();
    vec4 waves = vec4(0.0);
    for (int index = 0; index < 3; ++index) {
        vec4 cascade = water_cascades[index];
        vec4 square = textureGrad(sampler2DArray(water_slopes, water_slopes_sampler), vec3(rest * cascade.x + cascade.yz, float(index)), across * cascade.x, along * cascade.x);
        waves += vec4(square.xyz, max(square.w - dot(square.xy, square.xy), 0.0));
    }
    return waves;
}

// The slope of the wake along both axes and its foam at a pixel, whose slope fades out where the pixel spans more than a few texels, so far wakes never break into specks.
vec3 water3d_wake_look(vec2 rest) {
    vec2 at = rest * water_wake[0].x + water_wake[0].yz;
    float next = 1.0 / water_wake[0].w;
    vec3 here = water3d_wake(at);
    vec3 across = water3d_wake(at + vec2(next, 0.0));
    vec3 along = water3d_wake(at + vec2(0.0, next));
    vec3 height = vec3(here.x, across.x, along.x) + vec3(here.y, across.y, along.y) * water_wake[1].x;
    vec2 pixel = fwidth(at) * water_wake[0].w;
    float shown = 1.0 - smoothstep(4.0, 12.0, max(pixel.x, pixel.y));
    return vec3((height.yz - height.x) / water_wake[1].z * shown, here.z);
}

// The ripples and the foam of the water around a point, in ripples from the zero of the world: the tilt of the ripples along both axes and how much foam covers the water, by the coverage from 0 to 1 that the crests and the wakes ask for.
vec3 water3d_pattern(vec2 point, float travel, float coverage) {
    // Two sets of ripples that scroll across each other tilt the normal of the waves. Each ripple fades out where its phase turns by more than half a radian from one pixel to the next and is gone at a radian, as a texture takes a smaller level of its mipmap, so the ripples of far water never break into false lines and specks.
    vec4 phases = vec4(point.x * 1.7 + travel, point.y * 2.3 - travel * 0.8, (point.x + point.y) * 3.1 - travel * 1.3, (point.x - point.y) * 2.7 + travel * 1.1) + water_ripples;
    vec4 ripples = cos(phases) * (1.0 - smoothstep(vec4(0.5), vec4(1.0), fwidth(phases)));

    // The foam covers only the crests whose sharpness passes where the foam starts, so a swell whose crests stay under that sharpness never foams. Two octaves of noise that drift with the ripples set where the foam of a crest breaks off, and a sharper crest covers more of its noise, so its foam grows from a few flecks to whole whitecaps. The edge of each patch fades over one pixel at any distance, and a finer noise thins the foam inside it into streaks, so it never shows as a smooth smear, a flat sheet or a pattern of straight lines.
    vec2 drift = vec2(travel, -travel * 0.6);
    float breakup = water3d_noise(point * 2.0 + drift, water_cells[0]) * 0.65 + water3d_noise(point * 5.3 - drift * 1.7, water_cells[1]) * 0.35;
    float edge = coverage * 1.2 - 0.1 - breakup;
    float patches = clamp(edge / max(fwidth(edge), 1e-4) + 0.5, 0.0, 1.0);
    float streaks = water3d_noise(point * 11.0 + drift * 2.3, water_cells[2]);
    return vec3(ripples.xy + ripples.zw * 0.5, patches * mix(0.7, 1.0, streaks));
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    // The short waves of a wind take the place of the ripples, and those that a pixel is too large to show widen its highlight instead, so the glitter of the sun spreads over far water as it does over the sea.
    vec4 waves = vec4(0.0);
    if (water_detail.x > 0.0) {
        waves = water3d_slopes(f.custom0.yz);
    }

    vec3 wake = vec3(0.0);
    if (water_wake[1].w > 0.0) {
        wake = water3d_wake_look(f.custom0.yz);
    }

    float side = f.face_normal.y < 0.0 ? -1.0 : 1.0;
    float rough = water_surface.x * water_surface.x;
    float roughness = min(sqrt(sqrt(rough * rough + waves.w)), 1.0);

    // A current carries the ripples and the foam along. A pattern that ran on would stretch without end where the current changes from place to place, so two copies of it run for a while and start over, each while the other one shows.
    vec2 point = f.custom0.yz / max(water_surface.z, 1e-3);
    float travel = f.time * water_surface.w / max(water_surface.z, 1e-3);
    float coverage = max(max(smoothstep(water_foam.w, water_foam.w + 0.12, f.custom0.x + waves.z), f.custom0.w * 0.6), wake.z);
    vec3 pattern;
    if (water_flow.z > 0.0) {
        vec2 flow = water_flow.xy;
        if (water_flow.w > 0.0) {
            flow += textureLod(sampler2D(water_flow_map, water_flow_map_sampler), clamp(f.custom0.yz * water_flow_place.xy + water_flow_place.zw, vec2(0.0), vec2(1.0)), 0.0).xy;
        }

        vec2 carried = flow * kWaterFlowPeriod / max(water_surface.z, 1e-3);
        float first = fract(f.time / kWaterFlowPeriod);
        float second = fract(f.time / kWaterFlowPeriod + 0.5);
        pattern = mix(water3d_pattern(point - carried * (first - 0.5), travel, coverage), water3d_pattern(point - carried * (second - 0.5), travel, coverage), abs(2.0 * first - 1.0));
    } else {
        pattern = water3d_pattern(point, travel, coverage);
    }

    float foam = pattern.z;
    vec2 ripple = pattern.xy * water_surface.y * (1.0 - water_detail.x);
    vec2 slope = waves.xy + wake.xy;
    s.normal = normalize(f.face_normal + vec3(ripple.x, 0.0, ripple.y) - side * vec3(slope.x, 0.0, slope.y));
    s.base_color = mix(water_color.rgb, water_foam.rgb, foam);
    s.alpha = mix(water_color.a, 1.0, foam);
    s.roughness = mix(roughness, 0.8, foam);
    s.transmission = water_transmission.x * (1.0 - foam);
    s.ior = 1.333;
    s.refraction = kHaylenRefractionPlanar;
    s.thickness = water_transmission.y;
    s.attenuation_color = water_color.rgb;
    s.attenuation = 1.0 / max(water_transmission.z, 1e-3);
#ifdef HAYLEN_LIT
    if (side < 0.0) {
        water3d_from_below(f, foam, s);
    } else if (water_reflection.x > 1.5) {
        s.reflection = water3d_mirrored(f.world_position, reflect(-f.view_direction, s.normal), s.roughness);
    }
#ifdef HAYLEN_TRANSMISSION
    else if (water_reflection.x > 0.5) {
        s.reflection = haylen_scene_reflection(f.world_position, reflect(-f.view_direction, s.normal), kWaterReach, s.roughness);
    }
#endif
#endif
}
@end

// Water takes the normals of its grid, draws with the variants of `additive` when it blends or transmits in a view whose camera clears only its depth, and the shadows of its lights with their soft filters, blends or transmits the light behind it, fades by the depth of the water over what lies under it when its material is soft, and draws in the revealage of weighted transparency, the G-buffer when it is opaque, the mask of outlines and the shadow maps with the moments of the variance filters, and casts into the transmittance map of the shadows when it blends or transmits. Water in the views of two eyes that a pass of two views draws at once takes every variant of the views, soft, transmissive and `additive` ones among them, the G-buffer of their depth prepass, the revealage, the mask of their outlines and the casters of their planar shadows again with `stereo`.
@variants surface3d (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (additive) (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (additive) (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (coverage) (reveal) (normal) [logdepth]
@variants surface3d (coverage) (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (coverage) (caster) [depthmoments]
@variants surface3d (coverage) (caster) (transmittance)
@variants surface3d (coverage) (outline) (normal) [logdepth]
@variants surface3d (stereo) (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (stereo) (coverage) (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (stereo) (coverage) (caster)
@variants surface3d (stereo) (coverage) (outline) (normal) [logdepth]
@variants surface3d (stereo) (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (stereo) (additive) (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (stereo) (additive) (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (stereo) (coverage) (reveal) (normal) [logdepth]
