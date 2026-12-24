// The programs that fill the grid of the fog of a view of 3D on a device with compute. The grid splits what the view sees into columns and rows of its image and slices of the distance from the eye. The program `foggrid3d_light` measures in each cell how much of the light a meter of the fog of the view and of its volumes takes away and the light that a meter scatters toward the eye, from the fog itself and from every light that reaches the cell, with one lookup of its shadows. The program `foggrid3d_march` then gathers the cells of each column from the eye on, so a surface finds the fog in front of it with a few reads of one slice, as `haylen/3d/media3d.glsl` reads them.
@include haylen/3d/brdf3d.glsl
@include haylen/3d/draw3d.glsl
@include haylen/3d/lighting3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/media3d.glsl
@include haylen/3d/tone3d.glsl
@include haylen/tone.glsl

@feature shadows HAYLEN_SHADOWS
// The header of the lights knows views of two eyes, whose grids fill one eye after the other, so no program declares the variant.
@feature stereo HAYLEN_STEREO

@block foggrid3d_params
// The grid of one eye of the view: the rays of its pixels, as `ViewRays3D` holds them, how many cells lie in a pixel with the place of the corner of the image across the columns and down the rows and the meters that the grid reaches, its columns, rows and slices with the slices of each doubling, the grid of the frame before, how many of its columns and rows span its image with the place of the corner of that image, its columns, rows and slices with the slices of each doubling, the matrix from the world to the clip space of that frame, the eye of that frame with the share of its light that a cell keeps, 0 for none, and the direction that it looked along with 1 for parallel rays, the matrix from the world to the image that the clusters of the lights split, with the size of that image in pixels and the first cell of the eye in this grid and in the one before, the shift of the sample inside its cell with the meters that the grid before reached, and how much brighter the exposure of this frame is than that of the one before.
layout(binding=0) uniform foggrid3d_params_block {
    vec4 fog_origin;
    vec4 fog_origin_across;
    vec4 fog_origin_down;
    vec4 fog_direction;
    vec4 fog_direction_across;
    vec4 fog_direction_down;
    vec4 fog_grid;
    vec4 fog_size;
    vec4 fog_past_grid;
    vec4 fog_past_size;
    mat4 fog_past_clip;
    vec4 fog_past_eye;
    vec4 fog_past_forward;
    mat4 fog_cluster_clip;
    vec4 fog_cluster_pixels;
    vec4 fog_shift;
    vec4 fog_exposure;
};

uvec2 fog_pack(vec4 value) {
    return uvec2(packHalf2x16(value.rg), packHalf2x16(value.ba));
}

vec4 fog_unpack(uvec2 halves) {
    return vec4(unpackHalf2x16(halves.x), unpackHalf2x16(halves.y));
}
@end

@cs foggrid3d_light_cs
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;
@include_block foggrid3d_params

// The cells of this frame and those of the frame before: the light that a meter scatters toward the eye, times the exposure of the view, and the share of the light that a meter takes away, as its logarithm.
layout(binding=2) buffer foggrid3d_cells {
    uvec2 fog_cells[];
};
layout(binding=4) readonly buffer foggrid3d_past_cells {
    uvec2 fog_past_cells[];
};

@include_block haylen_brdf3d
@include_block haylen_gamut3d
@include_block haylen_srgb
@include_block haylen_view_lights3d
@include_block haylen_media3d
@include_block haylen_fog3d
@include_block haylen_cluster_words3d
@include_block haylen_light_records3d
@include_block haylen_light_profiles3d
@include_block haylen_light_fade3d
@include_block haylen_cookie_place3d

layout(binding=7) uniform texture2DArray haylen_light_layers;
layout(binding=9) uniform sampler haylen_linear_sampler;
layout(binding=13) uniform texture2DArray haylen_decal_layers;

// The fog takes the light of the grids of light probes that light the first layer, so a grid for a few instances alone leaves it as it is.
bool haylen_layers_reach(vec2 layers) {
    return (uint(layers.x + 0.5) & 1u) != 0u;
}

@include_block haylen_light_grids3d

#ifdef HAYLEN_SHADOWS
@include_block haylen_shadow_atlas3d
@include_block haylen_shadow_places3d
@include_block haylen_sun_cascade3d

// The share of the light of one tile that reaches a point in the air, with one comparison of the depth, which the hardware blends from four texels, tinted by the transparent casters in front of it. The point moves toward the light by the depth bias of the light, as a surface does.
vec3 fog_shadow(int tile, vec3 p, vec3 l, float distance) {
    vec4 info = haylen_shadow_tiles[tile];
    float texel = info.y > 0.0 ? info.x * distance : info.x;
    vec3 place = haylen_project_shadow(tile, p + l * (info.z * texel));
    vec4 rect = haylen_shadow_rects[tile];
    vec2 held = clamp(place.xy, rect.xy, rect.zw);
    vec3 tint = haylen_shadow_filters[tile].x > kHaylenTransmittanceMode - 0.5 ? haylen_shadow_tint(held, place.z, vec2(0.0)) : vec3(1.0);
    return tint * textureLod(sampler2DShadow(haylen_shadow_atlas, haylen_shadow_sampler), vec3(held, place.z), 0.0);
}

// The share of the light of the sun that reaches a point, from the cascade that holds its distance along the camera, faded to full light near the end of the shadows.
vec3 fog_sun_shadow(int first, vec3 p, vec3 l) {
    float depth = dot(p - fog_origin.xyz, haylen_shadow_forward.xyz);
    if (depth >= haylen_shadow_fade.x) {
        return vec3(1.0);
    }

    float fade = clamp((haylen_shadow_fade.x - depth) * haylen_shadow_fade.y, 0.0, 1.0);
    return mix(vec3(1.0), fog_shadow(first + haylen_sun_cascade(depth), p, l, 1.0), fade);
}
#endif

// The color that the cookie of a light lets through toward a point, blurred over the width of the cell around the point.
vec3 fog_cookie(vec4 direction, vec3 p, float width) {
    vec4 details = haylen_light_details(direction);
    float layer = mod(details.w, 512.0);
    if (layer < 0.5) {
        return vec3(1.0);
    }

    int record = int(direction.w + 0.5) / 8;
    int type = haylen_light_type(direction);
    vec4 row_x = haylen_light(record, 1);
    vec4 row_y = haylen_light(record, 2);
    vec4 row_z = haylen_light(record, 3);
    vec4 here = vec4(p, 1.0);
    vec3 point = vec3(dot(row_x, here), dot(row_y, here), dot(row_z, here));
    vec2 place = haylen_cookie_place(type, point);

    // The picture of a directional light spans the same meters everywhere, and that of any other light as many as the point lies away from it, about.
    float spanned = type == 0 ? 1.0 / max(length(row_x.xyz), 1e-6) : max(length(point) / max(length(row_x.xyz), 1e-6), 1e-4);
    vec2 size = vec2(textureSize(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), 0).xy);
    float level = log2(max(width / spanned * max(size.x, size.y), 1.0));
    vec2 repeats = type == 0 ? vec2(1.0) : (type == 1 ? vec2(1.0, 0.0) : vec2(0.0));
    vec2 held = mix(clamp(place, 0.0, 1.0), fract(place), repeats);
    vec3 color = haylen_decode_srgb(textureLod(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), vec3(held, layer - 1.0), level).rgb);
    return haylen_cookie_caustics(color, type, row_z, p);
}

// The share of the light of a light that the fog scatters, 1 for a light without a record of details.
float fog_share(vec4 direction) {
    int record = int(direction.w + 0.5) / 8;
    return record > 0 ? floor(haylen_light(record, 0).w / 512.0) / 256.0 : 1.0;
}

// How the light of a light with a position fades to 0 at its range, besides the square of its distance.
float fog_window(float distance, float range) {
    float ratio = distance / range;
    float window = clamp(1.0 - ratio * ratio * ratio * ratio, 0.0, 1.0);
    return window * window;
}

// The share of the light of a point or spot light that its shadows let through to a point in the air, by the strength of its shadows.
vec3 fog_near_shadow(int index, vec4 direction, vec3 p, vec3 l, float distance) {
#ifdef HAYLEN_SHADOWS
    int shadow = int(haylen_light_extra(index).z + 0.5) - 1;
    if (shadow >= 0) {
        shadow += haylen_light_type(direction) == 1 ? haylen_shadow_face(l) : 0;
        return mix(vec3(1.0), fog_shadow(shadow, p, l, distance), haylen_light_color(index).a);
    }
#endif
    return vec3(1.0);
}

// The light of a light with a position and without a cone that a point in the air scatters toward the eye, as it would light a surface that faces it. The light grows no brighter than at half the size of the cell, so a cell that holds the light itself never outshines the ones around it by the place of its sample.
vec3 fog_light_near(int index, vec4 direction, vec3 p, vec3 ray, float width, float least, float anisotropy) {
    vec4 place = haylen_light_position(index);
    vec3 to_light = place.xyz - p;
    float distance = length(to_light);
    vec3 l = to_light / max(distance, 0.0001);
    vec4 extra = haylen_light_extra(index);
    vec3 color = haylen_light_color(index).rgb * haylen_media_phase(dot(ray, l), anisotropy);
    int type = haylen_light_type(direction);
    float held = max(distance, least);

    // The luminance of a rectangle or disk light reaches the point over the solid angle of its area, which shines from its lit side alone.
    if (type >= 5) {
        float area = 4.0 * length(extra.xyz) * extra.w * (type == 6 ? 0.785398163 : 1.0);
        return color * (min(area * max(dot(-l, direction.xyz), 0.0) / (held * held), 6.28318531) * fog_window(distance, place.w));
    }

    float fade = distance < place.w ? haylen_fade_with_distance(held, place.w) : 0.0;
    if (extra.x > 0.5) {
        fade *= haylen_light_profile(int(extra.x + 0.5) - 1, -l, direction.xyz, extra.y);
    }
    if (fade <= 0.0) {
        return vec3(0.0);
    }
    return color * fade * fog_cookie(direction, p, width) * fog_near_shadow(index, direction, p, l, distance);
}

// The meters where a ray enters and leaves a cone, by the ray from the point of the cone, the direction of the cone and the cosine of its angle. A ray that misses the cone leaves it before it enters.
vec2 fog_cone_span(vec3 from, vec3 ray, vec3 axis, float cosine) {
    float climb = dot(ray, axis);
    float height = dot(from, axis);
    float square = cosine * cosine;
    float a = climb * climb - square;
    float b = climb * height - square * dot(ray, from);
    float c = height * height - square * dot(from, from);
    a = abs(a) < 1e-6 ? -1e-6 : a;
    float inside = b * b - a * c;
    float sum = -(b + (b < 0.0 ? -1.0 : 1.0) * sqrt(max(inside, 0.0)));
    vec2 roots = vec2(sum / a, abs(sum) > 1e-12 ? c / sum : 0.0);
    roots = vec2(min(roots.x, roots.y), max(roots.x, roots.y));

    // A ray closer to the direction of the cone than its angle stays inside from its last crossing on, or up to its first one when it runs back toward the light, and any other one is inside between the two, in the cone or in its image behind the light.
    if (a > 0.0) {
        return climb > 0.0 ? vec2(roots.y, 1e9) : vec2(-1e9, roots.x);
    }
    return inside > 0.0 && height + climb * 0.5 * (roots.x + roots.y) > 0.0 ? roots : vec2(1.0, -1.0);
}

// The points of the part of a ray inside the cone of a spot light that take its light.
const int kFogConePoints = 3;

// How far the edge of a cone fades on each side, in widths of a cell, so the blend between the cells shows none of them.
const float kFogConeEdge = 1.5;

// The mean light of a spot light that the part of a ray across a cell scatters toward the eye. A cell lies next to others as wide as itself, and near its light a cone is narrower than that, so a point alone would find the whole cell in the cone or outside it. The points lie in the part of the ray inside the cone, which counts by its share of the cell, and the cone widens by the fade of its edge on every side and spreads the same light over it, so the light of a cone changes evenly from cell to cell and keeps its sum however few of them hold it.
vec3 fog_light_cone(int index, vec4 direction, vec3 origin, vec3 ray, vec2 cell, float width, float anisotropy) {
    vec4 place = haylen_light_position(index);
    vec4 extra = haylen_light_extra(index);
    float outer = extra.x;
    float inner = min(outer + 1.0 / extra.y, 1.0);
    float fade = kFogConeEdge * width;

    // Every point as near to the cone as the fade lies in the same cone moved back along its direction.
    float back = 2.0 * fade / sqrt(max(1.0 - outer * outer, 1e-6));
    vec3 from = origin - place.xyz;
    vec2 span = fog_cone_span(from + direction.xyz * back, ray, direction.xyz, outer);
    span = vec2(max(span.x, cell.x), min(span.y, cell.y));
    if (span.x >= span.y) {
        return vec3(0.0);
    }

    vec3 light = vec3(0.0);
    for (int point = 0; point < kFogConePoints; ++point) {
        vec3 away = from + ray * mix(span.x, span.y, (float(point) + 0.5 + fog_shift.z) / float(kFogConePoints));
        float distance = length(away);
        float along = dot(away, direction.xyz);

        // The squares of the distances over the sphere around the light from the direction of the cone to the point and to the angles of the cone, which follow the cosines of the angles, so the light of the cone is a function of them.
        float sphere = 2.0 * distance * distance;
        float reach = sqrt(sphere * (1.0 - outer)) + fade;
        float core = max(sqrt(sphere * (1.0 - inner)) - fade, 0.0);
        float edge = max(reach * reach - core * core, 1e-12);
        float share = clamp((reach * reach - (sphere - 2.0 * distance * along)) / edge, 0.0, 1.0);
        float starts = smoothstep(-fade, fade, along);
        float shown = share * share * starts * fog_window(distance, place.w);
        if (shown <= 0.0) {
            continue;
        }

        // The sum of the light over a sphere is a third of the outer square and two thirds of the inner one, which the wider cone keeps, and it stays bounded at the light itself.
        float spread = 2.0 * (3.0 - outer - 2.0 * inner) / max(reach * reach + 2.0 * core * core, 1e-12);

        // The points beside and behind the light take the direction, the shadows and the picture of the cone in front of it.
        vec3 ahead = away + direction.xyz * (sqrt(along * along + fade * fade) - along);
        vec3 l = -normalize(ahead);
        vec3 lit = place.xyz + away + direction.xyz * max(0.01 - along, 0.0);
        light += (shown * spread * haylen_media_phase(dot(ray, l), anisotropy)) * fog_cookie(direction, lit, width) * fog_near_shadow(index, direction, lit, l, distance);
    }
    return haylen_light_color(index).rgb * light * ((span.y - span.x) / (float(kFogConePoints) * (cell.y - cell.x)));
}

// The cluster of the lights that holds a point, less than 0 for none.
int fog_cluster(vec3 p) {
    vec4 clip = fog_cluster_clip * vec4(p, 1.0);
    vec2 pixel = vec2(clip.w + clip.x, clip.w - clip.y) * 0.5 / max(clip.w, 1e-6) * fog_cluster_pixels.xy;
    return haylen_cluster_at(max(pixel, vec2(0.0)), dot(haylen_depth_row, vec4(p, 1.0)));
}

// The light around a point of the fog along a ray, as the mean of its radiance: that of the environment from the side that the ray looks toward, whose place the light probes around the point take by the share of their grids.
vec3 fog_around(int cluster, vec3 p, vec3 ray) {
    vec3 around = haylen_environment_irradiance(ray) * 0.318309886;
    vec3 probes;
    vec3 same;
    float left = haylen_grid_light(cluster, p, vec3(0.0), vec3(0.0), probes, same);
    return around * left + probes * 0.318309886;
}

// The light that the lights of the view scatter toward the eye in a cell around a point of a ray in a cluster, which the ray crosses between two of its meters, for a medium of an anisotropy. An ambient light has no direction to scatter from, so the color of the fog stands for it.
vec3 fog_scattered(int cluster, vec3 p, vec3 origin, vec3 ray, vec2 cell, float width, float least, float anisotropy) {
    vec3 light = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);
    for (int index = 0; index < 2048; ++index) {
        if (index >= count) {
            break;
        }

        vec4 direction = haylen_light_direction(index);
        float share = fog_share(direction);
        if (haylen_light_type(direction) != 0 || share <= 0.0) {
            continue;
        }

        vec4 color = haylen_light_color(index);
        vec3 lit = color.rgb * fog_cookie(direction, p, width);
#ifdef HAYLEN_SHADOWS
        int shadow = int(haylen_light_extra(index).z + 0.5) - 1;
        if (shadow >= 0) {
            lit *= mix(vec3(1.0), fog_sun_shadow(shadow, p, -direction.xyz), color.a);
        }
#endif
        light += lit * (share * haylen_media_phase(dot(ray, -direction.xyz), anisotropy));
    }

    if (cluster < 0) {
        return light;
    }

    int first = int(haylen_cluster_word(cluster * 2));
    int near = int(haylen_cluster_word(cluster * 2 + 1));
    int known = int(haylen_light_counts.x + haylen_light_counts.y + 0.5);
    for (int index = 0; index < 2048; ++index) {
        // What follows the lights of the cluster in its list is no light.
        int place = index < near ? haylen_cluster_entry(first + index) : known;
        if (place >= known) {
            break;
        }

        vec4 direction = haylen_light_direction(place);
        float share = fog_share(direction);
        if (share > 0.0) {
            bool cone = haylen_light_type(direction) == 2;
            light += share * (cone ? fog_light_cone(place, direction, origin, ray, cell, width, anisotropy) : fog_light_near(place, direction, p, ray, width, least, anisotropy));
        }
    }
    return light;
}

// The light of a point of the world in the frame before, which the grid of that frame holds, with a share of how much of it the grid holds: 1 inside the grid and 0 past its edges.
vec4 fog_past(vec3 p, out float found) {
    vec4 clip = fog_past_clip * vec4(p, 1.0);
    vec3 from = p - fog_past_eye.xyz;
    float meters = fog_past_forward.w > 0.5 ? dot(from, fog_past_forward.xyz) : length(from);
    ivec3 size = ivec3(fog_past_size.xyz + 0.5);
    vec2 image = vec2(clip.w + clip.x, clip.w - clip.y) * 0.5 / max(clip.w, 1e-6);
    vec3 place = vec3(image * fog_past_grid.xy + fog_past_grid.zw, haylen_media_slice(meters, haylen_media_slices(fog_shift.w, fog_past_size.w))) - 0.5;
    bool inside = clip.w > 0.0 && all(greaterThanEqual(place, vec3(-0.5))) && all(lessThanEqual(place, vec3(size) - 0.5));
    found = inside ? 1.0 : 0.0;

    ivec3 corner = clamp(ivec3(floor(place)), ivec3(0), size - 2);
    vec3 share = clamp(place - vec3(corner), 0.0, 1.0);
    int cell = int(fog_cluster_pixels.w) + (corner.z * size.y + corner.y) * size.x + corner.x;
    int area = size.x * size.y;
    vec4 sum = vec4(0.0);
    for (int index = 0; index < 8; ++index) {
        ivec3 offset = ivec3(index & 1, (index >> 1) & 1, index >> 2);
        vec3 weight = mix(1.0 - share, share, vec3(offset));
        sum += fog_unpack(fog_past_cells[cell + offset.x + offset.y * size.x + offset.z * area]) * (weight.x * weight.y * weight.z);
    }
    return sum;
}

// The origin and the direction, as long as a meter, of the ray through a place of the grid.
void fog_ray(vec2 place, out vec3 origin, out vec3 direction) {
    vec2 pixel = (place - fog_grid.yz) / fog_grid.x;
    origin = fog_origin.xyz + fog_origin_across.xyz * pixel.x + fog_origin_down.xyz * pixel.y;
    direction = normalize(fog_direction.xyz + fog_direction_across.xyz * pixel.x + fog_direction_down.xyz * pixel.y);
}

void main() {
    ivec3 size = ivec3(fog_size.xyz + 0.5);
    ivec3 cell = ivec3(gl_GlobalInvocationID);
    if (any(greaterThanEqual(cell, size))) {
        return;
    }

    vec2 slices = haylen_media_slices(fog_grid.w, fog_size.w);
    float near = haylen_media_depth(float(cell.z), slices);
    float far = haylen_media_depth(float(cell.z + 1), slices);
    vec3 origin;
    vec3 ray;
    fog_ray(vec2(cell.xy) + 0.5 + fog_shift.xy, origin, ray);
    float meters = mix(near, far, 0.5 + fog_shift.z);
    vec3 p = origin + ray * meters;

    // The fog of the view takes away in the cell what its function takes along the ray across it, as if it were even inside the cell.
    float before = max(haylen_fog_through(origin + ray * near, ray, near), 1e-5);
    float after = max(haylen_fog_through(origin + ray * far, ray, far), 1e-5);
    float extinction = max(log(before / after), 0.0) / (far - near);
    bool lit = haylen_fog_volume_numbers.x > 0.5;
    vec4 light = vec4(0.0, 0.0, 0.0, extinction);

    // What the fog of the view and its volumes scatter of each color in a meter, how much of their light comes from around them, and the mean of their anisotropies by what each one scatters.
    vec3 scatters = lit ? vec3(haylen_fog_sun_light.w * extinction) : vec3(0.0);
    vec3 surrounded = lit ? haylen_fog_light.rgb * (haylen_fog_limits.w * extinction) : vec3(0.0);
    float turned = scatters.g * haylen_fog_sun.w;
    float weight = scatters.g;
    light.rgb = (lit ? haylen_fog_light.rgb * (1.0 - haylen_fog_limits.w) : haylen_fog_color(ray)) * extinction;

    float start = max(near, haylen_view_reach(origin, ray));
    int volumes = haylen_volume_count();
    for (int index = 0; index < kHaylenFogVolumes; ++index) {
        if (index >= volumes) {
            break;
        }

        int row = index * 8;
        vec3 inner;
        vec3 along;
        haylen_volume_ray(row, origin, ray, inner, along);
        vec2 span = haylen_volume_crossing(inner, along, vec3(1.0), haylen_fog_volumes[row + 3].z > 0.5);
        span = vec2(max(span.x, start), min(span.y, far));
        if (span.x >= span.y) {
            continue;
        }

        float taken = haylen_volume_thickness(row, inner, along, span, 1) / (far - near);
        vec4 own = haylen_fog_volumes[row + 4];
        vec3 scattered = haylen_fog_volumes[row + 7].rgb * taken;
        float share = max(max(scattered.r, scattered.g), scattered.b);
        light += vec4(own.rgb * ((1.0 - own.a) * taken), taken);
        surrounded += own.rgb * (own.a * taken);
        scatters += scattered;
        turned += share * haylen_fog_volumes[row + 3].y;
        weight += share;
    }

    if (light.a > 0.0) {
        int cluster = fog_cluster(p);
        if (any(greaterThan(surrounded, vec3(0.0)))) {
            light.rgb += surrounded * fog_around(cluster, p, ray);
        }

        if (weight > 0.0) {
            float forward = dot(p - fog_origin.xyz, haylen_depth_row.xyz);
            float width = length(fog_direction_across.xyz * forward + fog_origin_across.xyz) / fog_grid.x;
            float least = 0.5 * pow(width * width * (far - near), 0.333333333);
            light.rgb += scatters * fog_scattered(cluster, p, origin, ray, vec2(near, far), width, least, turned / weight);
        }

        // A light with an intensity below 0 takes light away, and the fog never goes darker than black.
        light.rgb = clamp(light.rgb * haylen_eye.w, vec3(0.0), vec3(65504.0));
    }

    if (fog_past_eye.w > 0.0) {
        vec3 middle_origin;
        vec3 middle_ray;
        fog_ray(vec2(cell.xy) + 0.5, middle_origin, middle_ray);
        float found = 0.0;
        vec4 past = fog_past(middle_origin + middle_ray * haylen_media_depth(float(cell.z) + 0.5, slices), found);
        light = mix(light, vec4(past.rgb * fog_exposure.x, past.a), found * fog_past_eye.w);
    }

    fog_cells[int(fog_cluster_pixels.z) + (cell.z * size.y + cell.y) * size.x + cell.x] = fog_pack(light);
}
@end

@cs foggrid3d_march_cs
layout(local_size_x=8, local_size_y=8) in;
@include_block foggrid3d_params

layout(binding=2) readonly buffer foggrid3d_cells {
    uvec2 fog_cells[];
};
layout(binding=6) buffer foggrid3d_gathered {
    uvec2 fog_gathered[];
};

@include_block haylen_media3d

void main() {
    ivec3 size = ivec3(fog_size.xyz + 0.5);
    ivec2 column = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(column, size.xy))) {
        return;
    }

    vec2 slices = haylen_media_slices(fog_grid.w, fog_size.w);
    int cell = int(fog_cluster_pixels.z) + column.y * size.x + column.x;
    float near = 0.0;
    vec4 gathered = vec4(0.0, 0.0, 0.0, 1.0);
    for (int slice = 0; slice < size.z; ++slice) {
        float far = haylen_media_depth(float(slice + 1), slices);
        vec4 light = fog_unpack(fog_cells[cell]);
        gathered = haylen_media_step(gathered, light.rgb, 1.0, light.a, far - near);
        fog_gathered[cell] = fog_pack(min(gathered, vec4(65504.0)));
        near = far;
        cell += size.x * size.y;
    }
}
@end

@program foggrid3d_light foggrid3d_light_cs
@variants foggrid3d_light [shadows]
@program foggrid3d_march foggrid3d_march_cs
