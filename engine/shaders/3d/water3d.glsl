// The surface of water on the surface contract of `haylen/3d/surface3d.glsl`: a flat grid whose vertices the Gerstner waves of its material move, the same waves that `math::GerstnerWaves3D` gives the buoyancy of 3D physics, so what floats rides the waves it shows, with the normal of the waves at each vertex, ripples that scroll over them, foam on the sharp crests, the light that passes through it where the view draws transmission, a fade by the depth of the water over what lies under it for a soft material, so the shallows show their bed and the line where it meets a hull is soft, and no water inside the boxes that keep it out, such as the dry hold of a boat. The water of a wind also reads the short waves of its spectrum, which the compute programs of `waterwaves3d.glsl` sum into images: they move the vertices where the grid is fine enough to follow them, tilt the normal of every pixel in place of the ripples and add the foam of their own crests.
@include haylen/3d/surface3d.glsl
@include haylen/3d/waves3d.glsl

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

@include_block haylen_waves3d

void haylen_vertex(inout HaylenVertex v) {
    vec2 rest = v.world_position.xz;
    HaylenWaves waves = haylen_waves(rest, water_grid.x + water_grid.y * distance(rest, v.eye.xz), v.previous);
    v.world_position += waves.moved;
    v.world_normal = normalize(vec3(-waves.slope.x, 1.0 - waves.lift, -waves.slope.y));
    v.custom0 = vec4(waves.crest, rest, waves.stirred);
}
@end

@block surface_fragment
@include_block water3d_maps
// The look of the water: its color in linear light with its alpha, the color of its foam with the sharpness of the crests where the foam starts, which reaches the mean steepness of the waves where all their crests meet, its roughness, the strength of the ripples, their size in meters and their speed in meters per second, and the light that passes through it: its share, its thickness in meters, over which the water comes to its own color from the shore on, and the distance in meters at which it keeps the share of its color. Then the boxes where the water never shows, such as the dry hold of a boat, which `Water3D` writes: their count, and three rows for each box that take a point of the world into the box, which spans -1 to 1 on each axis. Then what `Water3D` writes of the time of the water, the seconds since the last whole span that passed, and how far the ripples and the foam came in the spans before and lie from the zero of the waves where the origin of the world moved, and the current that carries them: its velocity along `x` and `z`, 1 while the water flows and 1 while a map adds the velocity of each place, with the scale and the offset that turn a place of the world into the coordinates of the map.
layout(binding=6) uniform water3d_material {
    vec4 water_color;
    vec4 water_foam;
    vec4 water_surface;
    vec4 water_transmission;
    vec4 water_exclusion_count;
    vec4 water_exclusions[24];
    vec4 water_time;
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
    vec4 reached = vec4(point + direction * haylen_draw_distance(point), 1.0);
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

// The light that deep water gives off to every side around a point, its color under the light of the sky above, whose place the light of the grids of light probes takes by its share, and of the suns, the same that fills a view under water.
vec3 water3d_depths(vec3 point) {
    vec3 up = vec3(0.0, 1.0, 0.0);
    vec3 sky = haylen_environment_irradiance(up);
    vec3 suns = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);
    for (int index = 0; index < count; ++index) {
        vec4 direction = haylen_light_direction(index);
        if (haylen_light_type(direction) == 0) {
            suns += haylen_light_color(index).rgb * max(-direction.y, 0.0);
        } else {
            sky += haylen_sky_color(index, up);
        }
    }

    vec3 probes = vec3(0.0);
    float left = 1.0;
    if (kHaylenWorldEffects) {
        vec3 below;
        left = haylen_grid_light(haylen_find_cluster(dot(haylen_depth_row, vec4(point, 1.0))), point, vec3(0.0), up, probes, below);
    }
    return water_color.rgb * (sky * left + probes + suns) / kHaylenPi;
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
        above = haylen_transmission_light(f.world_position, place, out_of_water, 0.0, haylen_draw_fog(f.world_position));
#else
        above = haylen_media_cover(haylen_sky_light(f.world_position, out_of_water), haylen_media_sky_fog(haylen_draw_ray_start(f.world_position), out_of_water));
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

// The seconds after which the pattern that the current carries starts over, a whole number of times in a span of `Water3D`.
const float kWaterFlowPeriod = 2.0;

// A value of 0 to 1 that hashes a cell of the plane, the same on every graphics API.
float water3d_hash(vec2 cell) {
    vec3 seeded = fract(vec3(cell.xyx) * 0.1031);
    seeded += dot(seeded, seeded.yzx + 33.33);
    return fract((seeded.x + seeded.y) * seeded.z);
}

// Value noise of 0 to 1 that blends the hashes of the corners of its cell smoothly, with its slope along both axes and how much of it the pixels show, which falls to 0 where a cell spans less than two pixels, so what reads it fades it to its mean there and far foam never breaks into specks. The columns of `pixel` are how far the coordinates move from the pixel to the ones beside and below it.
vec4 water3d_noise(vec2 at, mat2 pixel, vec4 moved) {
    vec2 place = at + moved.zw;
    vec2 cell = floor(place) + moved.xy;
    vec2 inside = fract(place);
    vec2 blend = inside * inside * (3.0 - 2.0 * inside);
    vec2 lower = vec2(water3d_hash(cell), water3d_hash(cell + vec2(1.0, 0.0)));
    vec2 upper = vec2(water3d_hash(cell + vec2(0.0, 1.0)), water3d_hash(cell + vec2(1.0, 1.0)));
    vec2 sides = mix(lower, upper, blend.y);
    vec2 slope = 6.0 * inside * (1.0 - inside) * vec2(sides.y - sides.x, mix(upper.x - lower.x, upper.y - lower.y, blend.x));
    vec2 span = abs(pixel[0]) + abs(pixel[1]);
    float shown = 1.0 - smoothstep(0.25, 0.5, max(span.x, span.y));
    return vec4(mix(sides.x, sides.y, blend.x), slope, shown);
}

// Bends a mirrored ray that rises less over a horizon than the ray of still water does, so it flattens toward that horizon and never dips under it.
vec3 water3d_over_horizon(vec3 mirrored, vec3 up, float still) {
    float rise = dot(mirrored, up);
    if (rise >= still) {
        return mirrored;
    }
    return normalize(mirrored + up * (still * exp(rise / still - 1.0) - rise));
}

// The normal that the eye sees at a pixel whose ripples tilt the surface of the mesh. The eye sees no ripple that leans away from it, since the ones before it hide it, and a ray that runs down from a wave meets other water that mirrors the sky. So the mirrored ray stays over the horizon of the mesh, under which the water would turn gray, and over the level of the water, under which it would show the ground of the sky. Still water and the ripples that lean toward the eye keep their normal.
vec3 water3d_facing(vec3 normal, vec3 mesh_normal, vec3 toward) {
    // At the edge of a crest, the normal of the mesh turns until the eye sees it.
    vec3 up = normalize(mesh_normal + toward * max(0.001 - dot(toward, mesh_normal), 0.0));
    vec3 mirrored = water3d_over_horizon(reflect(-toward, normal), up, dot(toward, up));
    mirrored = water3d_over_horizon(mirrored, vec3(0.0, 1.0, 0.0), max(toward.y, 0.001));
    return normalize(toward + mirrored);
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
vec4 water3d_slopes(vec2 rest, mat2 pixel) {
    vec2 across = pixel[0] * haylen_texture_scale();
    vec2 along = pixel[1] * haylen_texture_scale();
    vec4 waves = vec4(0.0);
    for (int index = 0; index < 3; ++index) {
        vec4 cascade = water_cascades[index];
        vec4 square = textureGrad(sampler2DArray(water_slopes, water_slopes_sampler), vec3(rest * cascade.x + cascade.yz, float(index)), across * cascade.x, along * cascade.x);
        waves += vec4(square.xyz, max(square.w - dot(square.xy, square.xy), 0.0));
    }
    return waves;
}

// The slope of the wake along both axes and its foam at a pixel, whose slope fades out where the pixel spans more than a few texels, so far wakes never break into specks.
vec3 water3d_wake_look(vec2 rest, mat2 pixel) {
    vec2 at = rest * water_wake[0].x + water_wake[0].yz;
    float next = 1.0 / water_wake[0].w;
    vec3 here = water3d_wake(at);
    vec3 across = water3d_wake(at + vec2(next, 0.0));
    vec3 along = water3d_wake(at + vec2(0.0, next));
    vec3 height = vec3(here.x, across.x, along.x) + vec3(here.y, across.y, along.y) * water_wake[1].x;
    vec2 texels = (abs(pixel[0]) + abs(pixel[1])) * water_wake[0].x * water_wake[0].w;
    float shown = 1.0 - smoothstep(4.0, 12.0, max(texels.x, texels.y));
    return vec3((height.yz - height.x) / water_wake[1].z * shown, here.z);
}

// The ripples that the current carries the pattern over in one period at a point of the water.
vec2 water3d_carried(vec2 rest) {
    vec2 flow = water_flow.xy;
    if (water_flow.w > 0.0) {
        flow += textureLod(sampler2D(water_flow_map, water_flow_map_sampler), clamp(rest * water_flow_place.xy + water_flow_place.zw, vec2(0.0), vec2(1.0)), 0.0).xy;
    }
    return flow * kWaterFlowPeriod / max(water_surface.z, 1e-3);
}

// The radians that the phase of each of the four ripples turns by over the size of the ripples, along the way it turns fastest.
const vec4 kWaterRippleNumbers = vec4(1.7, 2.3, 4.384, 3.818);

// The ripples and the foam of the water around a point, in ripples from the zero of the world: the tilt of the normal along both axes, how much foam covers the water, by the coverage that the crests and the wakes ask for, from 0 for none to 1 for dense foam, and the share of the light that reaches the foam.
vec4 water3d_pattern(vec2 point, mat2 pixel, float travel, float coverage) {
    // Two sets of ripples that scroll across each other tilt the normal of the waves. Each ripple fades out where a pixel spans more than half a radian of it and is gone at a radian, by the length of the pixel over the water in any direction, as a texture takes a smaller level of its mipmap, so the ripples of far water never break into specks, and those whose crests run away from the eye never stay behind alone as a fan of straight lines.
    vec4 phases = vec4(point.x * 1.7 + travel, point.y * 2.3 - travel * 0.8, (point.x + point.y) * 3.1 - travel * 1.3, (point.x - point.y) * 2.7 + travel * 1.1) + water_ripples;
    float span = length(pixel[0]) + length(pixel[1]);
    vec4 ripples = cos(phases) * (1.0 - smoothstep(vec4(0.5), vec4(1.0), span * kWaterRippleNumbers));
    vec2 tilt = (ripples.xy + ripples.zw * 0.5) * water_surface.y * (1.0 - water_detail.x);

    // Most of the water carries no foam, whose web is the costliest part of the pattern.
    if (coverage <= 0.0) {
        return vec4(tilt, 0.0, 1.0);
    }

    // The foam is a web of threads around cells, the lines where two octaves of noise that drift with the ripples pass their mean. A wide octave bends the first ones and those bend the second ones, so no thread follows the cells of its noise. The slope of each octave tells how much it bends the next one from pixel to pixel.
    vec2 drift = vec2(travel, -travel * 0.6);
    vec4 wide = water3d_noise(point * 1.3 + drift * 0.65, pixel * 1.3, water_cells[0]);
    vec2 bend = vec2(2.2, -2.2) * (wide.x - 0.5);
    mat2 bent = outerProduct(vec2(2.2, -2.2), wide.yz * pixel * 1.3);
    mat2 thread_pixel = pixel * 5.3 + bent;
    vec4 threads = water3d_noise(point * 5.3 - drift * 1.7 + bend, thread_pixel, water_cells[1]);
    mat2 fine_pixel = pixel * 14.7 - bent + outerProduct(vec2(2.4), threads.yz * thread_pixel);
    vec4 fine = water3d_noise(point * 14.7 + drift * 2.3 - bend + 2.4 * (threads.x - 0.5), fine_pixel, water_cells[2]);
    vec2 ridges = 1.0 - abs(2.0 * vec2(threads.x, fine.x) - 1.0);
    vec3 octaves = vec3(0.25, 0.45, 0.3);
    float shown = dot(octaves, vec3(wide.w, threads.w, fine.w));
    float web = mix(0.38, dot(octaves, vec3(wide.x, ridges * ridges)), shown);

    // The wide octave eats into the rim of the foam, so no smooth outline follows a crest. A thin film that the water shows through starts the foam, and its threads grow opaque over a wide band of the web as the coverage rises, until dense foam keeps only its deepest cells open. Where the web is finer than the pixels, the band grows until its mean gives the foam as much cover as its threads and cells have up close, so far foam keeps still and never thins out as the view moves away.
    float covered = max(coverage - 0.7 * (1.0 - mix(0.5, wide.x, wide.w)) * (1.0 - min(coverage, 1.0)), 0.0);
    float film = 0.5 * smoothstep(0.0, 1.0, covered) * mix(0.6, mix(0.15, 1.0, ridges.x), threads.w);
    float body = 0.94 * smoothstep(mix(-0.42, 0.0, shown), mix(0.58, 0.42, shown), web - 0.86 + covered * 0.76);
    float foam = (1.0 - (1.0 - body) * (1.0 - film)) * min(covered * 8.0, 1.0);

    // The threads stand over the water, round on their top, so the light shades them as the rough surface they are, and less of it reaches the cells between them.
    vec2 sides = clamp((1.0 - 2.0 * vec2(threads.x, fine.x)) * 2.5, vec2(-1.0), vec2(1.0)) * vec2(threads.w * 0.5, fine.w * 0.4);
    tilt -= (sides.x * threads.yz + sides.y * fine.yz) * min(foam * 1.5, 1.0);
    return vec4(tilt, foam, mix(1.0, clamp(0.6 + 0.8 * web, 0.0, 1.0), shown));
}

// How far the water between the surface and what lies behind it shows its own color, from 0 at the shore, where the light passes as through clear water, to 1 where the view crosses the thickness of the material. Water that lets no light through shows it everywhere.
float water3d_deepness(HaylenFragment f) {
#ifdef HAYLEN_TRANSMISSION
    float scene = haylen_scene_distance();
    if (water_transmission.x > 0.0 && scene > 0.0) {
        return smoothstep(0.0, max(water_transmission.y, 1e-3), scene - f.view_depth);
    }
#endif
    return 1.0;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    // How far the water moves from the pixel to the ones beside and below it, which everything that fades by the size of a pixel reads.
    vec2 rest = f.custom0.yz;
    mat2 pixel = mat2(dFdx(rest), dFdy(rest));

    // The short waves of a wind take the place of the ripples, and those that a pixel is too large to show widen its highlight instead, so the glitter of the sun spreads over far water as it does over the sea.
    vec4 waves = vec4(0.0);
    if (water_detail.x > 0.0) {
        waves = water3d_slopes(rest, pixel);
    }

    vec3 wake = vec3(0.0);
    if (water_wake[1].w > 0.0) {
        wake = water3d_wake_look(rest, pixel);
    }

    float side = f.face_normal.y < 0.0 ? -1.0 : 1.0;
    float rough = water_surface.x * water_surface.x;
    float roughness = min(sqrt(sqrt(rough * rough + waves.w)), 1.0);

    // A current carries the ripples and the foam along. A pattern that ran on would stretch without end where the current changes from place to place, so two copies of it run for a while and start over, each while the other one shows.
    float ripples = 1.0 / max(water_surface.z, 1e-3);
    vec2 point = rest * ripples;
    float travel = water_time.x * water_surface.w * ripples;

    // The foam covers only the crests whose sharpness passes where the foam starts, so a swell whose crests stay under that sharpness never foams, and the foam of a crest grows dense well past it.
    float crest = 1.3 * (1.0 - exp(-max(f.custom0.x + waves.z - water_foam.w, 0.0) / 0.22));
    float coverage = max(max(crest, f.custom0.w * 0.6), wake.z);
    vec4 pattern;
    if (water_flow.z > 0.0) {
        vec2 carried = water3d_carried(rest);
        mat2 bent = mat2(water3d_carried(rest + pixel[0]) - carried, water3d_carried(rest + pixel[1]) - carried);
        float first = fract(water_time.x / kWaterFlowPeriod);
        float second = fract(water_time.x / kWaterFlowPeriod + 0.5);
        vec4 one = water3d_pattern(point - carried * (first - 0.5), pixel * ripples - bent * (first - 0.5), travel, coverage);
        vec4 other = water3d_pattern(point - carried * (second - 0.5), pixel * ripples - bent * (second - 0.5), travel, coverage);
        pattern = mix(one, other, abs(2.0 * first - 1.0));
    } else {
        pattern = water3d_pattern(point, pixel * ripples, travel, coverage);
    }

    float foam = pattern.z;
    vec2 slope = waves.xy + wake.xy;
    s.normal = normalize(f.face_normal + side * vec3(pattern.x - slope.x, 0.0, pattern.y - slope.y));
    if (side > 0.0) {
        // The mirror of the water stays over the horizon, while the matte foam keeps the tilt of its threads, so the light shades both of their sides.
        s.normal = normalize(mix(water3d_facing(s.normal, f.face_normal, f.view_direction), s.normal, foam));
    }
    float deepness = water3d_deepness(f);
    s.base_color = mix(mix(vec3(1.0), water_color.rgb, deepness), water_foam.rgb * pattern.w, foam);
    s.alpha = mix(water_color.a, 1.0, foam);
    s.roughness = mix(roughness, 0.8, foam);
    s.transmission = mix(1.0, water_transmission.x, deepness) * (1.0 - foam);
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
@variants surface3d (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth] [worldeffects]
@variants surface3d (coverage) (lit) (normal) (shadows) [pcss] [moments] [occlusion] [soft] [logdepth] (lampshadows)
@variants surface3d (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (additive) (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (additive) (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (coverage) (reveal) (normal) [logdepth]
@variants surface3d (coverage) (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (coverage) (caster) [depthmoments]
@variants surface3d (coverage) (caster) (transmittance)
@variants surface3d (coverage) (outline) (normal) [logdepth]
@variants surface3d (stereo) (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth] [worldeffects]
@variants surface3d (stereo) (coverage) (lit) (normal) (shadows) [pcss] [moments] [occlusion] [soft] [logdepth] (lampshadows)
@variants surface3d (stereo) (coverage) (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (stereo) (coverage) (caster)
@variants surface3d (stereo) (coverage) (outline) (normal) [logdepth]
@variants surface3d (stereo) (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (stereo) (additive) (coverage) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [soft] [logdepth]
@variants surface3d (stereo) (additive) (coverage) (lit) (normal) (shadows) [pcss] [moments] (occlusion) (transmission) [logdepth]
@variants surface3d (stereo) (coverage) (reveal) (normal) [logdepth]
