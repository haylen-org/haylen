// The program of the volumes of `graphics3d::Volume3D`, which marches the ray of each pixel through the box of a volume and gathers the light that its values give. The renderer draws the inner faces of the box, so a camera inside it sees the volume as one outside it does, and the ray ends where the box, the opaque scene, a crop or a clip plane ends it.
// Each step takes the mean of the transfer function between the values at its two ends, from integrals that the engine works out once for a table, so a narrow band of the transfer shows whole however far apart the steps lie, and the alpha stays the same for any step.
@feature lit HAYLEN_LIT
@feature shadows HAYLEN_SHADOWS
@constant pcss HAYLEN_PCSS
@constant moments HAYLEN_MOMENTS
@constant worldeffects HAYLEN_WORLD_EFFECTS
@feature occlusion HAYLEN_OCCLUSION
@feature logdepth HAYLEN_LOG_DEPTH
@feature soft HAYLEN_SOFT
@feature outline HAYLEN_OUTLINE
@feature fragdepth HAYLEN_FRAGMENT_DEPTH
@feature additive HAYLEN_ADDITIVE
@feature coverage HAYLEN_COVERAGE
@feature stereo HAYLEN_STEREO
@include haylen/3d/draw3d.glsl
@include haylen/3d/view3d.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/alpha3d.glsl
@include haylen/3d/sampling3d.glsl
@include haylen/3d/lighting3d.glsl
@include haylen/3d/air3d.glsl
@include haylen/3d/media3d.glsl
@include haylen/noise.glsl

@vs volume3d_vs
@include_block haylen_view_block3d

in vec3 position;

@include_block haylen_instance3d

// The point of the face in the world with its distance along the camera, and its place in the box from 0 to 1.
out vec4 volume_world_place;
out vec3 volume_box_place;

// The rows of the matrix that takes a direction of the world into the box.
flat out vec3 volume_row_x;
flat out vec3 volume_row_y;
flat out vec3 volume_row_z;
flat out vec4 volume_tint;

void main() {
#ifdef HAYLEN_STORAGE_BUFFERS
    haylen_read_instance();
#endif
    mat4 model = haylen_rows_matrix(haylen_instance_row0, haylen_instance_row1, haylen_instance_row2);
    vec4 world = model * vec4(position, 1.0);
    gl_Position = haylen_view_projection * world;

    // The near and the far plane never clip the faces, since the fragment stage ends the ray at them.
    gl_Position.z = gl_Position.w * 0.5;
    volume_world_place = vec4(world.xyz, dot(haylen_view_depth_row, world));
    volume_box_place = position + 0.5;

    vec3 across_x = cross(model[1].xyz, model[2].xyz);
    float inverse_size = 1.0 / dot(model[0].xyz, across_x);
    volume_row_x = across_x * inverse_size;
    volume_row_y = cross(model[2].xyz, model[0].xyz) * inverse_size;
    volume_row_z = cross(model[0].xyz, model[1].xyz) * inverse_size;
    volume_tint = haylen_instance_tint;
}
@end

@fs volume3d_fs
// The light of the screen belongs to the opaque surfaces behind the volume, and a volume has no layers over its light, so the stage takes the lights of the simple models without the images of the screen.
#undef HAYLEN_OCCLUSION
#define HAYLEN_SIMPLE
#ifdef HAYLEN_LIT
#define HAYLEN_LIGHTING
#endif
@include_block haylen_draw_block3d

in vec4 volume_world_place;
in vec3 volume_box_place;
flat in vec3 volume_row_x;
flat in vec3 volume_row_y;
flat in vec3 volume_row_z;
flat in vec4 volume_tint;

layout(location=0) out vec4 haylen_frag_color;
#ifdef HAYLEN_ADDITIVE
layout(location=1) out vec4 haylen_frag_additive;
#endif

// The counts of the values along the box with the light that a meter of an alpha of 1 takes, the counts of the blocks of the empty space with the values along a block, the scale and the offset that take a value into the window with the emission, the step in values with the most steps of a ray, the strength of the noise and its gain, the cells of the noise along the box with its octaves, the drift of the noise in cells with its seed, and the corners of the crop.
layout(binding=6) uniform volume3d_settings {
    vec4 volume_counts;
    vec4 volume_blocks;
    vec4 volume_window;
    vec4 volume_march;
    vec4 volume_noise;
    vec4 volume_drift;
    vec4 volume_crop_low;
    vec4 volume_crop_high;
};

layout(binding=0) uniform texture3D volume3d_values;
layout(binding=0) uniform sampler volume3d_values_sampler;

// For each block of values, how many blocks away the nearest one lies that shows something, 0 for one that does itself.
layout(binding=1) uniform texture3D volume3d_spaces;

// The transfer function: its colors times their alpha with the alpha in the first row, and the integrals of that row from its start in the second one.
@sample_type volume3d_transfer unfilterable_float
layout(binding=2) uniform texture2D volume3d_transfer;
@sampler_type volume3d_texel_sampler nonfiltering
layout(binding=1) uniform sampler volume3d_texel_sampler;

@include_block haylen_world_effects3d
@include_block haylen_shadings3d
@include_block haylen_view3d
@include_block haylen_gamut3d
@include_block haylen_view_lights3d
@include_block haylen_srgb
@include_block haylen_alpha3d
@include_block haylen_expand3d
@include_block haylen_sampling3d
@include_block haylen_lighting3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block haylen_view_fog3d
@include_block haylen_surface_fog3d
@include_block haylen_noise

// The most steps of a ray, which `Volume3D::kMaxSteps` repeats, with room for the ends of the clip planes.
const int kVolumeTurns = 1040;

// The clip planes that cut a piece out of the middle of a ray, two for each piece.
const int kVolumeGaps = 4;

// The share of the light of the pixel that the steps gather before the lights reach the next one.
const float kVolumeLightShare = 1.0 / 64.0;

// The light through the volume below which the rest of the ray no longer shows.
const float kVolumeOpaque = 0.002;

// The part of the ray inside the volume in meters from the point of the face, and the count of the pieces that clip planes cut out of it. The normal of the face where the ray enters is that of a side of the crop or of a clip plane, and zero where the ray starts inside the volume.
struct VolumeRay {
    vec3 direction;
    vec3 box_direction;
    float start;
    float end;
    vec3 face;
    int gaps;
};

// The pieces that clip planes cut out of the middle of the ray, each with the normal of the face where the ray goes on. They stand outside the ray, since HLSL writes an array of a structure only at an index that its compiler knows.
vec2 volume_gaps[kVolumeGaps];
vec3 volume_gap_faces[kVolumeGaps];

// A value in the window with the transfer at it and the integral of the transfer up to it.
struct VolumeSample {
    float place;
    vec4 color;
    vec4 integral;
};

// Keeps the part of the ray where a number that grows evenly along it is not below 0, behind a face with the normal.
void volume_keep(inout VolumeRay ray, float at_face, float in_meter, vec3 normal) {
    if (abs(in_meter) < 1e-20) {
        ray.end = at_face < 0.0 ? ray.start - 1.0 : ray.end;
        return;
    }

    float crossing = -at_face / in_meter;
    if (in_meter > 0.0) {
        ray.face = crossing > ray.start ? normal : ray.face;
        ray.start = max(ray.start, crossing);
    } else {
        ray.end = min(ray.end, crossing);
    }
}

// Each set of clip planes cuts away what lies behind all of its planes, one piece of the ray, which a set of one plane takes from an end of it.
void volume_clip(inout VolumeRay ray) {
    int count = int(haylen_draw_clip_sets.x);
    int ends = int(haylen_draw_clip_sets.y);
    vec2 cut = vec2(-1e20, 1e20);
    vec3 face = vec3(0.0);
    for (int index = 0; index < count; ++index) {
        vec4 plane = haylen_draw_clip_planes[index];
        float inside = dot(plane.xyz, volume_world_place.xyz) - plane.w;
        float rise = dot(plane.xyz, ray.direction);
        if (abs(rise) < 1e-20) {
            cut.y = inside >= 0.0 ? -1e20 : cut.y;
        } else if (rise > 0.0) {
            face = -inside / rise < cut.y ? -plane.xyz : face;
            cut.y = min(cut.y, -inside / rise);
        } else {
            cut.x = max(cut.x, -inside / rise);
        }

        if (((ends >> index) & 1) == 0) {
            continue;
        }

        if (cut.x < cut.y) {
            if (cut.x <= ray.start) {
                ray.face = cut.y > ray.start ? face : ray.face;
                ray.start = max(ray.start, cut.y);
            } else if (cut.y >= ray.end) {
                ray.end = min(ray.end, cut.x);
            } else if (ray.gaps < kVolumeGaps) {
                volume_gaps[ray.gaps] = cut;
                volume_gap_faces[ray.gaps] = face;
                ++ray.gaps;
            }
        }
        cut = vec2(-1e20, 1e20);
    }
}

// The ray of the pixel through the box, from the near plane of the camera to the opaque surface behind the pixel at most, which the mask of outlines looks through.
VolumeRay volume_ray() {
    VolumeRay ray;
    ray.direction = haylen_draw_ray_direction(volume_world_place.xyz);
    ray.box_direction = vec3(dot(volume_row_x, ray.direction), dot(volume_row_y, ray.direction), dot(volume_row_z, ray.direction));
    ray.start = -1e20;
    ray.end = 1e20;
    ray.face = vec3(0.0);
    ray.gaps = 0;

    mat3 sides = mat3(normalize(volume_row_x), normalize(volume_row_y), normalize(volume_row_z));
    for (int axis = 0; axis < 3; ++axis) {
        volume_keep(ray, volume_box_place[axis] - volume_crop_low[axis], ray.box_direction[axis], -sides[axis]);
        volume_keep(ray, volume_crop_high[axis] - volume_box_place[axis], -ray.box_direction[axis], sides[axis]);
    }

    // The depth of clip space times its w and the w itself grow evenly along the ray in every projection, so the near and the far plane end it wherever they stand, those of a tilted projection too.
    vec4 face = vec4(volume_world_place.xyz, 1.0);
    float depth = dot(haylen_draw_clip_depth, face);
    float depth_rise = dot(haylen_draw_clip_depth.xyz, ray.direction);
    float w = dot(haylen_draw_clip_w, face);
    float w_rise = dot(haylen_draw_clip_w.xyz, ray.direction);
    volume_keep(ray, depth, depth_rise, vec3(0.0));
    volume_keep(ray, w - depth, w_rise - depth_rise, vec3(0.0));

#ifdef HAYLEN_SOFT
    float scene = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_view_depth_sampler, ivec2(gl_FragCoord.xy)), haylen_draw_depth);
    if (scene > 0.0) {
        volume_keep(ray, 1.0 / scene - volume_world_place.w, -dot(haylen_depth_row.xyz, ray.direction), vec3(0.0));
    }
#endif
    volume_clip(ray);
    return ray;
}

vec3 volume_place(VolumeRay ray, float along) {
    return volume_box_place + ray.box_direction * along;
}

// The value of the volume at a place of its box, which moving noise eats into.
float volume_value(vec3 place) {
    float value = textureLod(sampler3D(volume3d_values, volume3d_values_sampler), place, 0.0).r;
    if (volume_march.z > 0.0) {
        vec3 cell = place * volume_noise.xyz + volume_drift.xyz;
        float noise = haylen_fractal3d(cell, ivec3(1024), int(volume_noise.w + 0.5), volume_march.w, int(volume_drift.w));
        value *= 1.0 - volume_march.z * clamp(noise * 0.5 + 0.5, 0.0, 1.0);
    }
    return value;
}

vec4 volume_transfer_texel(int column, int row) {
    return texelFetch(sampler2D(volume3d_transfer, volume3d_texel_sampler), ivec2(column, row), 0);
}

// The transfer between two texels of its table is a line, so its integral between them is a square that this follows exactly, and the ends of the table go on past the window.
VolumeSample volume_look_up(float place) {
    float held = clamp(place, 0.0, 1.0) * 255.0;
    int column = min(int(held), 254);
    float share = held - float(column);
    vec4 first = volume_transfer_texel(column, 0);
    vec4 second = volume_transfer_texel(column + 1, 0);
    vec4 color = mix(first, second, share);
    vec4 integral = volume_transfer_texel(column, 1) + (first + (second - first) * (share * 0.5)) * (share / 255.0);
    return VolumeSample(place, color, integral + color * (place - clamp(place, 0.0, 1.0)));
}

VolumeSample volume_sample(VolumeRay ray, float along) {
    return volume_look_up(volume_value(volume_place(ray, along)) * volume_window.x + volume_window.y);
}

// The mean of the transfer from one value to another one, which the difference of the integrals gives wherever it keeps its digits.
vec4 volume_mean(VolumeSample from, VolumeSample to) {
    float change = to.place - from.place;
    vec4 mean = abs(change) > 1e-3 ? (to.integral - from.integral) / change : (from.color + to.color) * 0.5;
    return max(mean, vec4(0.0));
}

// How many meters the ray goes on from a place of the box through blocks that show nothing.
float volume_empty(vec3 place, vec3 box_direction) {
    vec3 blocks_in_box = volume_counts.xyz / volume_blocks.w;
    vec3 point = place * blocks_in_box;
    vec3 along = box_direction * blocks_in_box;
    ivec3 block = clamp(ivec3(floor(point)), ivec3(0), ivec3(volume_blocks.xyz + 0.5) - 1);
    float reach = floor(texelFetch(sampler3D(volume3d_spaces, volume3d_texel_sampler), block, 0).r * 255.0 + 0.5);
    if (reach < 0.5) {
        return 0.0;
    }

    vec3 low = vec3(block) - reach + 1.0;
    vec3 high = vec3(block) + reach;
    float meters = 1e20;
    for (int axis = 0; axis < 3; ++axis) {
        if (abs(along[axis]) > 1e-20) {
            meters = min(meters, ((along[axis] > 0.0 ? high[axis] : low[axis]) - point[axis]) / along[axis]);
        }
    }
    return max(meters, 0.0);
}

#ifdef HAYLEN_LIT
// The normal of the values at the point that the lights reach, turned toward the eye, the share of the light that the other side of the point takes, which is a half where the eye sees it from the side, and how much of a surface the point is: 1 where the values change fast, as at the skin of a scan, and 0 where they are even, as inside smoke, which scatters the light the same to every side.
vec3 volume_normal = vec3(0.0, 1.0, 0.0);
float volume_back = 0.0;
float volume_slope = 0.0;

// How much the values in the window change from a place to the next value along an offset.
float volume_change(vec3 place, vec3 offset) {
    float ahead = textureLod(sampler3D(volume3d_values, volume3d_values_sampler), place + offset, 0.0).r;
    float behind = textureLod(sampler3D(volume3d_values, volume3d_values_sampler), place - offset, 0.0).r;
    return (ahead - behind) * 0.5 * volume_window.x;
}

void volume_find_normal(vec3 place, vec3 direction) {
    vec3 texel = 1.0 / volume_counts.xyz;
    vec3 change = vec3(volume_change(place, vec3(texel.x, 0.0, 0.0)), volume_change(place, vec3(0.0, texel.y, 0.0)), volume_change(place, vec3(0.0, 0.0, texel.z)));

    vec3 rise = change * volume_counts.xyz;
    vec3 turned = volume_row_x * rise.x + volume_row_y * rise.y + volume_row_z * rise.z;
    float size = length(turned);
    volume_slope = size > 0.0 ? smoothstep(0.005, 0.03, length(change)) : 0.0;
    volume_normal = size > 0.0 ? turned / size : -direction;
    float away = dot(volume_normal, direction);
    volume_normal = away > 0.0 ? -volume_normal : volume_normal;
    volume_back = 0.5 - 0.5 * smoothstep(0.0, 0.2, abs(away));
}

// The first cells behind a side of the crop or a clip plane take the light as the face of the cut, so a cut through solid values reads as a flat face.
void volume_find_face(vec3 face, float share) {
    if (share > 0.0 && dot(face, face) > 0.0) {
        volume_normal = normalize(mix(volume_normal, face, share));
        volume_back *= 1.0 - share;
        volume_slope = mix(volume_slope, 1.0, share);
    }
}

// How much of a light from the direction the point reflects, before the color of the light.
float volume_reflect(vec3 direction) {
    float toward = dot(volume_normal, direction);
    return mix(0.25, mix(max(toward, 0.0), max(-toward, 0.0), volume_back), volume_slope);
}

vec3 haylen_surface_light(vec3 direction, vec3 color, vec3 attenuation, float specular) {
    return color * attenuation * (volume_reflect(direction) / kHaylenPi);
}

// The light that the lights of the view, their shadows and the sky send toward the eye from a point of the volume that reflects all of it.
vec3 volume_light(vec3 p, vec3 v) {
    HaylenLobes lobes = HaylenLobes(vec3(1.0), vec3(0.0), vec3(0.0), 1.0, 1.0, vec3(1.0), vec3(0.0), -1.0);
    vec3 direct = vec3(0.0);
    vec3 even = vec3(0.0);
    vec3 facing = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);
    for (int index = 0; index < 2048; ++index) {
        if (index >= count) {
            break;
        }

        vec4 direction = haylen_light_direction(index);
        if (!haylen_layers_reach(haylen_light_details(direction).yz)) {
            continue;
        }

        if (haylen_light_type(direction) != 0) {
            vec3 above = haylen_sky_color(index, volume_normal);
            vec3 below = haylen_sky_color(index, -volume_normal);
            facing += mix(above, below, volume_back);
            even += (above + below) * 0.5;
            continue;
        }

        vec4 color = haylen_light_color(index);
        vec3 lit = vec3(1.0);
#ifdef HAYLEN_SHADOWS
        int shadow = haylen_receives_shadows() ? int(haylen_light_extra(index).z + 0.5) - 1 : -1;
        if (shadow >= 0) {
            lit = mix(lit, haylen_sample_sun_shadow(shadow, p, -direction.xyz, -direction.xyz, 1.0), color.a);
        }
#endif
        if (kHaylenWorldEffects) {
            color.rgb *= haylen_light_cookie(direction, p);
        }
        direct += haylen_direct_light(lobes, volume_normal, v, -direction.xyz, color.rgb, lit);
    }

    int cluster = haylen_find_cluster(dot(haylen_depth_row, vec4(p, 1.0)));
    if (cluster >= 0) {
        int first = int(haylen_cluster_word(cluster * 2));
        int lights = int(haylen_cluster_word(cluster * 2 + 1));
        int known = int(haylen_light_counts.x + haylen_light_counts.y + 0.5);
        for (int index = 0; index < 2048; ++index) {
            if (index >= lights) {
                break;
            }

            // The decals of the cluster follow its lights in the list.
            int light = haylen_cluster_entry(first + index);
            if (light >= known) {
                break;
            }

            vec4 direction = haylen_light_direction(light);
            if (!haylen_layers_reach(haylen_light_details(direction).yz)) {
                continue;
            }

            vec3 toward = haylen_light_position(light).xyz - p;
            toward /= max(length(toward), 0.0001);
            if (haylen_light_type(direction) >= 5) {
                if (kHaylenWorldEffects) {
                    direct += haylen_light_area(light, lobes, toward, v, p);
                }
            } else {
                direct += haylen_light_point(light, lobes, toward, v, p, toward, 1.0);
            }
        }
    }

    // The first number of the irradiance of the environment is its mean over every normal.
    if (haylen_environment.x > 0.0 || haylen_environment.z > 0.0) {
        facing += mix(haylen_environment_irradiance(volume_normal), haylen_environment_irradiance(-volume_normal), volume_back);
        even += max(haylen_irradiance[0].rgb * 0.282095, vec3(0.0));
    }

    // The light of the grids of light probes around the point takes the place of the light of the sky by their share.
    if (kHaylenWorldEffects) {
        vec3 before;
        vec3 behind;
        float left = haylen_grid_light(cluster, p, vec3(0.0), volume_normal, before, behind);
        facing = facing * left + mix(before, behind, volume_back);
        even = even * left + (before + behind) * 0.5;
    }
    return max(direct + mix(even, facing, volume_slope) / kHaylenPi, vec3(0.0));
}
#endif

// The light and the share of what lies behind that a march from the eye leaves, with the place along the ray that shows the most and the mean of the places by what each one shows.
vec4 volume_gather(VolumeRay ray, out float shown, out float centered) {
    vec3 values = ray.box_direction * volume_counts.xyz;
    float reach = max(ray.end - ray.start, 0.0);
    float meters = max(volume_march.x / max(length(values), 1e-20), reach / volume_march.y);
    float cell = max(1.0 / max(length(values), 1e-20), meters);
    float density = volume_counts.w * volume_tint.a;

    // The first step, and the one after each cut, ends at a share of a step of its own for each pixel, which turns the rings of even steps into a grain that a still view keeps still.
    float first = meters * fract(haylen_screen_noise(gl_FragCoord.xy) + max(haylen_draw_settings.w, 0.0));
    float ahead = first;
    float along = ray.start;
    vec3 face = ray.face;
    float face_at = ray.start;
    vec4 gathered = vec4(0.0, 0.0, 0.0, 1.0);
    vec3 light = vec3(1.0);
    float waiting = 1.0;
    float most = 0.0;
    float reached = 0.0;
    bool known = false;
    VolumeSample from = VolumeSample(0.0, vec4(0.0), vec4(0.0));
    shown = ray.start;

    for (int turn = 0; turn < kVolumeTurns; ++turn) {
        if (along >= ray.end || gathered.a < kVolumeOpaque) {
            break;
        }

        // A step ends where a clip plane cuts the ray, and the march goes on past the piece that it cuts out.
        float limit = ray.end;
        bool cut = false;
        for (int index = 0; index < ray.gaps; ++index) {
            vec2 gap = volume_gaps[index];
            if (along >= gap.x && along < gap.y) {
                along = gap.y;
                face = volume_gap_faces[index];
                face_at = gap.y;
                cut = true;
            } else if (along < gap.x) {
                limit = min(limit, gap.x);
            }
        }
        if (cut) {
            ahead = first;
            known = false;
            continue;
        }

        float step_length = ahead > 0.0 ? ahead : meters;
        float empty = volume_empty(volume_place(ray, along), ray.box_direction);
        if (empty >= step_length) {
            along += step_length + floor((empty - step_length) / meters) * meters;
            ahead = 0.0;
            known = false;
            continue;
        }

        if (!known) {
            from = volume_sample(ray, along);
        }
        float next = min(along + step_length, limit);
        VolumeSample to = volume_sample(ray, next);
        vec4 mean = volume_mean(from, to);
        float extinction = density * mean.a;
        float share = gathered.a * (1.0 - exp(-extinction * (next - along)));
        if (share > 0.0) {
            float middle = (along + next) * 0.5;
            waiting += share;
            reached += share * middle;
#ifdef HAYLEN_LIT
            if (waiting >= kVolumeLightShare) {
                volume_find_normal(volume_place(ray, middle), ray.direction);
                volume_find_face(face, 1.0 - smoothstep(1.0, 2.0, (middle - face_at) / cell));
                light = volume_light(volume_world_place.xyz + ray.direction * middle, -ray.direction);
                waiting = 0.0;
            }
#endif
            gathered = haylen_media_step(gathered, mean.rgb * (light + volume_window.z), density, extinction, next - along);
            if (share > most) {
                most = share;
                shown = middle;
            }
        }

        from = to;
        known = true;
        ahead = 0.0;
        along = next;
    }
    centered = reached / max(1.0 - gathered.a, 1e-6);
    return gathered;
}

void main() {
    VolumeRay ray = volume_ray();
    float shown;
    float centered;
    vec4 gathered = volume_gather(ray, shown, centered);
    float alpha = 1.0 - gathered.a;
    if (alpha <= 0.0) {
        discard;
    }

    // The pixel takes the depth of the place that shows the most.
    vec4 point = vec4(volume_world_place.xyz + ray.direction * shown, 1.0);
    float w = dot(haylen_draw_clip_w, point);
#ifdef HAYLEN_LOG_DEPTH
    float depth = haylen_log_depth(w, haylen_log_depth_numbers);
#else
    float depth = dot(haylen_draw_clip_depth, point) / w;
#endif
    gl_FragDepth = depth;

#ifdef HAYLEN_OUTLINE
    // A pick takes the volume where its alpha reaches the least alpha of the pick, at the place that shows the most.
    float own = haylen_scene_inverse_distance(depth, haylen_draw_depth);
    if (haylen_draw_outline.z > 0.5) {
        if (alpha < haylen_draw_outline.y) {
            discard;
        }

        haylen_frag_color = haylen_pick_texel(1.0 / own);
        return;
    }

    // The mask of outlines takes the share of the volume in sight and the style, as it takes them of the surfaces.
    float scene = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_view_depth_sampler, ivec2(gl_FragCoord.xy)), haylen_draw_depth);
    float seen = scene * (1.0 - haylen_draw_outline.y) <= own ? 1.0 : 0.0;
    haylen_frag_color = vec4(1.0, seen, haylen_draw_outline.x, 1.0);
#else
    // The march ends at the light that no longer shows, so its alpha reaches 1 there.
    float covered = min(alpha / (1.0 - kVolumeOpaque), 1.0);
    vec3 light = gathered.rgb / alpha * volume_tint.rgb;

    // The fog of the view lies in front of the mean of the places that show, so it stays even along a deep volume and between two clouds behind each other.
    vec4 fogged = vec4(light, covered);
    if (kHaylenWorldEffects) {
        fogged = haylen_fog_surface(fogged, volume_world_place.xyz + ray.direction * centered, 1.0);
    }
    haylen_frag_color = vec4(haylen_view_light(fogged.rgb) * fogged.a, fogged.a);
#ifdef HAYLEN_ADDITIVE
    // A volume adds no light past its alpha to what lies behind the view.
    haylen_frag_additive = vec4(0.0, 0.0, 0.0, fogged.a);
#endif
#endif
}
@end

@program surface3d volume3d_vs volume3d_fs

// A volume blends over what lies behind it and reads the depth of the opaque surfaces, so it draws lit or unlit in the views, in those whose camera clears only its depth with `additive`, and in the mask of outlines, which a pick draws too.
@variants surface3d (coverage) (fragdepth) (soft) (lit) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (coverage) (fragdepth) (soft) [logdepth] [worldeffects]
@variants surface3d (additive) (coverage) (fragdepth) (soft) (lit) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (additive) (coverage) (fragdepth) (soft) [logdepth]
@variants surface3d (outline) (coverage) (fragdepth) [logdepth]
