// The light of the surfaces of 3D, which `haylen/surface3d.glsl` pastes into the fragment stage of every surface shader with `@include_block haylen_lighting3d`: the lights block of a view with its clusters, the shadows of its lights, the light of its screen and the copy of its light behind transmissive surfaces, and the metallic and roughness model of glTF that reflects them. A surface shader reaches it through its hook alone, which fills a `HaylenSurface`.
@block haylen_lighting3d
// The lights of the view, at most 128, which match `kMaxViewLights` of the renderer: the position of the camera and the exposure of the view, the count of the lights without a position, which come first, and of those with one, with 1 in its third number for a view of 8 bits, the row of the view matrix that gives the depth of a point along the camera, the logarithmic depth of the view, 1 over its near distance, 1 over the base 2 logarithm of its far distance over its near one, and 1 when depth is reversed, the numbers that give the distance of a fragment from its position with logarithmic depth, the clusters of the lights with a position, the size of a tile in pixels, the height of the image and 1 when its rows run from the bottom, and their near distance, the scale of their slices and their far distance, 1 in its first number when the effects of the view write the ambient occlusion into the occlusion image, and for each light its position and range, the direction its light travels and its type, its linear color times its intensity, and the cosine of the outer angle of a spot with the scale of its fade, the first tile of its shadows plus 1 and the channel of the occlusion image that holds its contact shadows, or the linear ground color of a hemisphere times its intensity.
#ifndef HAYLEN_CASTER
layout(binding=3) uniform haylen_surface_lights {
    vec4 haylen_eye;
    vec4 haylen_light_counts;
    vec4 haylen_depth_row;
    vec4 haylen_log_depth_numbers;
    vec4 haylen_fragment_numbers;
    vec4 haylen_cluster_tiles;
    vec4 haylen_cluster_slices;
    vec4 haylen_screen_light;
    vec4 haylen_light_positions[128];
    vec4 haylen_light_directions[128];
    vec4 haylen_light_colors[128];
    vec4 haylen_light_extras[128];
};

// The pixel of the fragment counted from the top of the image, which the clusters of the lights and the noise of the screen read, so they fall on the same pixels on every graphics API.
vec2 haylen_pixel_from_top() {
    return vec2(gl_FragCoord.x, haylen_cluster_tiles.w > 0.5 ? haylen_cluster_tiles.z - gl_FragCoord.y : gl_FragCoord.y);
}
#endif

#if defined(HAYLEN_SOFT) || defined(HAYLEN_TRANSMISSION)
// The depth of the opaque and masked surfaces of the view, which its G-buffer holds, one sample for each pixel, which a soft surface reads through a sampler of its own and a transmissive surface through the sampler of the occlusion image.
@sample_type haylen_view_depth depth
layout(binding=14) uniform texture2D haylen_view_depth;

// 1 over the distance along the camera of a depth of the depth image of the view, through its logarithm for a view of logarithmic depth and otherwise through the four numbers of the draw block, `(z * depth + w) / (x * depth + y)`, so the far plane of a projection without one gives 0, where nothing lies.
float haylen_scene_inverse_distance(float depth, vec4 numbers) {
#ifdef HAYLEN_LOG_DEPTH
    float spread = haylen_log_depth_numbers.z > 0.5 ? 1.0 - depth : depth;
    return haylen_log_depth_numbers.x * exp2(-spread / haylen_log_depth_numbers.y);
#else
    return (numbers.z * depth + numbers.w) / (numbers.x * depth + numbers.y);
#endif
}
#endif
#ifdef HAYLEN_SOFT
@sampler_type haylen_view_depth_sampler nonfiltering
layout(binding=11) uniform sampler haylen_view_depth_sampler;
#endif

#ifdef HAYLEN_LIT
// The clusters of the lights with a position: a texel of four bytes for each cluster, the first of its lights in the list in the first three and their count in the fourth, and the list of their places in the lights block, one byte each.
layout(binding=6) uniform texture2D haylen_cluster_table;
layout(binding=6) uniform sampler haylen_cluster_table_sampler;
layout(binding=7) uniform texture2D haylen_cluster_lights;
layout(binding=7) uniform sampler haylen_cluster_lights_sampler;

// The linearly transformed cosines of the reflection of GGX that rectangle lights read, across the roughness and down the square root of 1 minus the cosine of the view: the inverse matrix by its entries at the corners, and the share of light that the reflection keeps, the share that Fresnel adds at a grazing view and the middle entry of the matrix.
layout(binding=9) uniform texture2D haylen_ltc_matrices;
layout(binding=9) uniform sampler haylen_ltc_sampler;
layout(binding=10) uniform texture2D haylen_ltc_amplitudes;
layout(binding=10) uniform sampler haylen_ltc_amplitudes_sampler;
#endif
#ifdef HAYLEN_SHADOWS
// The shadows of the view, at most 20 tiles of the shadow atlas, which match `kMaxShadowTiles` of the renderer: the direction the camera looks along with the count of the cascades of the sun, the far distance of each cascade, the distance where the shadows of the sun end with the scale of their fade and of the blend between cascades, the size of a texel of the atlas, and for each tile the matrix from the world to its place in the atlas and its depth, the size in meters of one of its texels, at one meter from the light for a perspective tile, with the biases of the light, and the rectangle that keeps its lookups inside it.
layout(binding=4) uniform haylen_surface_shadows {
    vec4 haylen_shadow_forward;
    vec4 haylen_shadow_splits;
    vec4 haylen_shadow_fade;
    vec4 haylen_shadow_atlas_texel;
    mat4 haylen_shadow_matrices[20];
    vec4 haylen_shadow_tiles[20];
    vec4 haylen_shadow_rects[20];
};

@sample_type haylen_shadow_atlas depth
layout(binding=5) uniform texture2D haylen_shadow_atlas;
layout(binding=5) uniform samplerShadow haylen_shadow_sampler;
#endif
#ifdef HAYLEN_OCCLUSION
// The occlusion image of the view, the share of the light of the sky that reaches each pixel in its red channel and the shares of the direct light of the lights with contact shadows in the others, which the effects of the view wrote at its size.
@sampler_type haylen_view_occlusion_sampler nonfiltering
layout(binding=8) uniform texture2D haylen_view_occlusion;
layout(binding=8) uniform sampler haylen_view_occlusion_sampler;
// The images of the reflections and the indirect light of the view, light without exposure premultiplied by the share in their alpha that it replaces of the light of the sky, which read at each pixel through the sampler of the occlusion image. A view whose effects write neither of them binds an image of one black texel in its place, which every pixel reads.
layout(binding=11) uniform texture2D haylen_view_reflections;
layout(binding=12) uniform texture2D haylen_view_indirect;
#endif
#ifdef HAYLEN_TRANSMISSION
// The copy of the light of the view that the transmissive surfaces show behind them, the light times the exposure of the view, kept compressed in a view of 8 bits, with smaller mip levels that blur it for rough surfaces, and the turn of the world into the clip space of the view with the size of the view in pixels, 1 when its rows run from the bottom and the count of the mip levels of the copy.
layout(binding=5) uniform haylen_surface_transmission {
    mat4 haylen_transmission_view_projection;
    vec4 haylen_transmission_pixels;
};
layout(binding=13) uniform texture2D haylen_view_copy;
layout(binding=11) uniform sampler haylen_view_copy_sampler;
#endif

#ifdef HAYLEN_LIT
const float kHaylenPi = 3.14159265;

// A perfect mirror would reflect a light of no size as a point of endless brightness, so the highlight keeps the width of a roughness of about 0.045.
const float kHaylenMinAlpha = 0.002;

// The share of the change of the normal across a pixel that widens the highlight, and the most it widens it, as squared roughness.
const float kHaylenNormalVariance = 0.15;
const float kHaylenMaxWidening = 0.2;

// Widens the roughness by how much the normal turns across the pixel, from the creases of a normal texture or the curve of a mesh, so a highlight narrower than a pixel spreads over it instead of sparkling as the surface moves.
float haylen_filter_roughness(float roughness, vec3 n) {
    vec3 across = dFdx(n);
    vec3 down = dFdy(n);
    float variance = kHaylenNormalVariance * (dot(across, across) + dot(down, down));
    float alpha = roughness * roughness;
    float widened = clamp(alpha * alpha + min(2.0 * variance, kHaylenMaxWidening), 0.0, 1.0);
    return sqrt(sqrt(widened));
}

float haylen_distribution_ggx(float n_dot_h, float alpha) {
    float alpha2 = alpha * alpha;
    float spread = n_dot_h * n_dot_h * (alpha2 - 1.0) + 1.0;
    return alpha2 / (kHaylenPi * spread * spread);
}

// The visibility term of Smith, correlated by height, which holds the denominator of the specular reflection.
float haylen_visibility_smith(float n_dot_l, float n_dot_v, float alpha) {
    float alpha2 = alpha * alpha;
    float view_term = n_dot_l * sqrt(n_dot_v * n_dot_v * (1.0 - alpha2) + alpha2);
    float light_term = n_dot_v * sqrt(n_dot_l * n_dot_l * (1.0 - alpha2) + alpha2);
    return 0.5 / (view_term + light_term);
}

vec3 haylen_fresnel_schlick(vec3 f0, float v_dot_h) {
    float grazing = 1.0 - v_dot_h;
    float grazing2 = grazing * grazing;
    return f0 + (1.0 - f0) * (grazing2 * grazing2 * grazing);
}

// The share of the light of a sky of one radiance around the surface that the reflection of GGX sends toward the eye, as a scale of the reflectance at normal incidence and a bias, by an analytic fit of the integral over the hemisphere across the roughness and the angle of the view.
vec2 haylen_reflect_sky(float n_dot_v, float roughness) {
    vec4 fit = roughness * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
    float bias = min(fit.x * fit.x, exp2(-9.28 * n_dot_v)) * fit.x + fit.y;
    return vec2(-1.04, 1.04) * bias + fit.zw;
}

// The share of the reflection of the sky that the occlusion of a point leaves, narrower than the share of its diffuse light, since a smooth surface reflects the sky from one direction.
float haylen_occlude_reflection(float n_dot_v, float roughness, float occlusion) {
    return clamp(pow(max(n_dot_v + occlusion, 0.0), exp2(-16.0 * roughness - 1.0)) - 1.0 + occlusion, 0.0, 1.0);
}

// The light that the surface sends toward the eye for each lux that reaches it along `l`: the diffuse share of Lambert that the Fresnel reflection leaves, and the specular reflection of GGX.
vec3 haylen_reflect_light(vec3 n, vec3 v, vec3 l, vec3 diffuse_color, vec3 f0, float alpha) {
    float n_dot_l = dot(n, l);
    if (n_dot_l <= 0.0) {
        return vec3(0.0);
    }

    vec3 h = normalize(l + v);
    float n_dot_v = max(dot(n, v), 0.0001);
    float n_dot_h = max(dot(n, h), 0.0);
    float v_dot_h = max(dot(v, h), 0.0);
    vec3 fresnel = haylen_fresnel_schlick(f0, v_dot_h);
    vec3 diffuse = (1.0 - fresnel) * diffuse_color / kHaylenPi;
    vec3 specular = fresnel * (haylen_distribution_ggx(n_dot_h, alpha) * haylen_visibility_smith(n_dot_l, n_dot_v, alpha));
    return (diffuse + specular) * n_dot_l;
}

// A point or spot light fades with the square of its distance, as glTF asks, and to 0 at its range, smoothly enough that no edge shows.
float haylen_fade_with_distance(float distance, float range) {
    float ratio = distance / range;
    float ratio2 = ratio * ratio;
    float window = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);
    return window * window / max(distance * distance, 0.0001);
}

#ifdef HAYLEN_SHADOWS
// The share of a texel that the lookups of the shadows move along the normal of a surface edge on to the light, times the normal bias of the light.
const float kHaylenShadowOffset = 0.5;

// The steepest plane that the lookups of the shadows follow, as the tangent of its angle to the light, about 84 degrees, past which a surface takes almost no light and the depth of its plane would run away.
const float kHaylenMaxShadowSlope = 10.0;

// Nine lookups of the hardware comparison of depths at the one level of the atlas, which the loops of the lights may run without the slopes of a pixel, each the bilinear blend of four texels, weighted into a tent five texels wide around the point, so the edge of a shadow fades over its texels as a penumbra instead of showing them. Each lookup compares the depth that the plane of the surface has at its own place, from the depth at the point and the slope of the plane, so a surface at any angle to the light never shadows itself inside the tent.
float haylen_filter_shadow(vec2 point, float depth, vec2 slope) {
    vec2 size = 1.0 / haylen_shadow_atlas_texel.xy;
    vec2 texels = point * size;
    vec2 base = floor(texels + 0.5);
    vec2 share = texels + 0.5 - base;
    base = (base - 0.5) * haylen_shadow_atlas_texel.xy;
    vec3 weights_x = vec3(4.0 - 3.0 * share.x, 7.0, 1.0 + 3.0 * share.x);
    vec3 offsets_x = vec3((3.0 - 2.0 * share.x) / weights_x.x - 2.0, (3.0 + share.x) / 7.0, share.x / weights_x.z + 2.0);
    vec3 weights_y = vec3(4.0 - 3.0 * share.y, 7.0, 1.0 + 3.0 * share.y);
    vec3 offsets_y = vec3((3.0 - 2.0 * share.y) / weights_y.x - 2.0, (3.0 + share.y) / 7.0, share.y / weights_y.z + 2.0);
    float lit = 0.0;
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 3; ++x) {
            vec2 place = base + vec2(offsets_x[x], offsets_y[y]) * haylen_shadow_atlas_texel.xy;
            float plane = depth + dot(slope, place - point);
            lit += weights_x[x] * weights_y[y] * textureLod(sampler2DShadow(haylen_shadow_atlas, haylen_shadow_sampler), vec3(place, plane), 0.0);
        }
    }
    return lit / 144.0;
}

// The place of a point of the world in the atlas, with its depth.
vec3 haylen_project_shadow(int tile, vec3 point) {
    vec4 clip = haylen_shadow_matrices[tile] * vec4(point, 1.0);
    return clip.xyz / clip.w;
}

// The share of the light of one tile that reaches the point, from 0 in shadow to 1 in light. The point moves toward the light by the depth bias of the light, in texels of the tile, and the depth of the plane of its surface around it comes from two points of the plane a texel away, so every lookup of the filter compares the depth of the surface at its own place. A share of a texel along the normal, which grows with the angle between the surface and the light, moves only the place of the lookups, for a curved surface whose plane leaves it inside the filter, and keeps the depth where it is, so the shadow keeps its length.
float haylen_sample_shadow(int tile, vec3 p, vec3 surface_normal, vec3 l, float distance) {
    vec4 info = haylen_shadow_tiles[tile];
    float texel = info.y > 0.5 ? info.x * distance : info.x;
    float facing = clamp(dot(surface_normal, l), 0.0, 1.0);
    float angle = sqrt(1.0 - facing * facing);
    vec3 receiver = p + l * (info.z * texel);
    vec3 coordinate = haylen_project_shadow(tile, receiver);

    vec3 side = abs(surface_normal.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 first = normalize(cross(surface_normal, side)) * texel;
    vec3 second = cross(surface_normal, first);
    vec3 one = haylen_project_shadow(tile, receiver + first) - coordinate;
    vec3 two = haylen_project_shadow(tile, receiver + second) - coordinate;
    float determinant = one.x * two.y - two.x * one.y;
    vec2 slope = abs(determinant) > 1e-12 ? vec2(one.z * two.y - two.z * one.y, one.x * two.z - two.x * one.z) / determinant : vec2(0.0);
    slope *= min(1.0, kHaylenMaxShadowSlope * facing / max(angle, 1e-4));

    // A texel of the tile holds the depth of its middle, which the plane leaves by its slope over half a texel and the blend of four texels by a whole one, so the depth moves toward the light by that much.
    float toward = haylen_project_shadow(tile, receiver + l * texel).z - coordinate.z;
    float spread = sign(toward) * dot(abs(slope), haylen_shadow_atlas_texel.xy);

    vec2 place = haylen_project_shadow(tile, receiver + surface_normal * (info.w * texel * kHaylenShadowOffset * angle)).xy;
    vec4 rect = haylen_shadow_rects[tile];
    vec2 clamped = clamp(place, rect.xy, rect.zw);
    return haylen_filter_shadow(clamped, coordinate.z + spread + dot(slope, clamped - coordinate.xy), slope);
}

// The share of the light of the sun that reaches the point, from the cascade that holds its distance along the camera, blended into the next cascade near its far end and faded to full light near the end of the shadows.
float haylen_sample_sun_shadow(int first, vec3 p, vec3 surface_normal, vec3 l) {
    float depth = dot(p - haylen_eye.xyz, haylen_shadow_forward.xyz);
    int cascades = int(haylen_shadow_forward.w + 0.5);
    if (depth >= haylen_shadow_fade.x) {
        return 1.0;
    }

    int cascade = cascades - 1;
    for (int index = 0; index < 4; ++index) {
        if (index < cascades && depth < haylen_shadow_splits[index]) {
            cascade = index;
            break;
        }
    }

    float lit = haylen_sample_shadow(first + cascade, p, surface_normal, l, 1.0);
    float start = cascade == 0 ? 0.0 : haylen_shadow_splits[cascade - 1];
    float blend = clamp((depth - haylen_shadow_splits[cascade]) * haylen_shadow_fade.z / (haylen_shadow_splits[cascade] - start) + 1.0, 0.0, 1.0);
    if (blend > 0.0 && cascade + 1 < cascades) {
        lit = mix(lit, haylen_sample_shadow(first + cascade + 1, p, surface_normal, l, 1.0), blend);
    }

    float fade = clamp((haylen_shadow_fade.x - depth) * haylen_shadow_fade.y, 0.0, 1.0);
    return mix(1.0, lit, fade);
}
#endif

// The integral of the clamped cosine over pi across the edge from one corner to the next of a polygon on the sphere of directions, as a vector whose z is the share of the edge, with a fitted form of the angle over its sine, divided by 2 pi, that holds its precision at every angle.
vec3 haylen_integrate_edge(vec3 from, vec3 to) {
    float x = dot(from, to);
    float y = abs(x);
    float a = 0.8543985 + (0.4965155 + 0.0145206 * y) * y;
    float b = 3.4175940 + (4.1616724 + y) * y;
    float v = a / b;
    float angle_over_sine = x > 0.0 ? v : 0.5 * inversesqrt(max(1.0 - x * x, 1e-7)) - v;
    return cross(from, to) * angle_over_sine;
}

// The share of a rectangle of four corners, around a point in the frame of a normal and a view, that the clamped cosine turned by the inverse matrix gathers, past the part of the rectangle below the horizon of the surface, which its corners cut away. The corners run clockwise seen from the point, so the lit side gathers a negative sum.
float haylen_integrate_rectangle(mat3 to_local, vec3 p, vec3 corners[4]) {
    vec3 local[4];
    for (int index = 0; index < 4; ++index) {
        local[index] = to_local * (corners[index] - p);
    }

    // Each edge keeps the part above the horizon: a corner above it, and the point where an edge crosses it.
    vec3 clipped[5];
    int count = 0;
    for (int index = 0; index < 4; ++index) {
        vec3 from = local[index];
        vec3 to = local[index < 3 ? index + 1 : 0];
        if (from.z > 0.0) {
            clipped[count] = from;
            count += 1;
        }
        if ((from.z > 0.0) != (to.z > 0.0)) {
            clipped[count] = mix(from, to, from.z / (from.z - to.z));
            count += 1;
        }
    }

    if (count < 3) {
        return 0.0;
    }

    vec3 sum = vec3(0.0);
    vec3 first = normalize(clipped[0]);
    vec3 previous = first;
    for (int index = 1; index < 5; ++index) {
        if (index >= count) {
            break;
        }
        vec3 next = normalize(clipped[index]);
        sum += haylen_integrate_edge(previous, next);
        previous = next;
    }
    sum += haylen_integrate_edge(previous, first);
    return max(-sum.z, 0.0);
}

// The light of a rectangle light, whose luminance reaches the point from every point of its lit side: the reflection of GGX through the linearly transformed cosine of the roughness and the angle of the view, scaled by the share it keeps with the Fresnel reflection, and the diffuse light of a plain cosine.
vec3 haylen_light_rectangle(int index, vec3 n, vec3 v, vec3 p, vec3 diffuse_color, vec3 f0, float alpha) {
    vec4 place = haylen_light_positions[index];
    vec3 facing = haylen_light_directions[index].xyz;
    vec4 extra = haylen_light_extras[index];
    vec3 across = extra.xyz;
    vec3 up = normalize(cross(facing, across)) * extra.w;
    vec3 center = place.xyz;
    vec3 corners[4] = vec3[4](center - across - up, center + across - up, center + across + up, center - across + up);

    vec3 tangent = v - n * dot(v, n);
    tangent = dot(tangent, tangent) > 1e-8 ? normalize(tangent) : normalize(cross(n, abs(n.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0)));
    mat3 frame = transpose(mat3(tangent, cross(n, tangent), n));

    // The table runs from 0 to 1 across the roughness and down the square root of 1 minus the cosine of the view, through the middles of its 64 cells, and has one level, which the loops of the lights read without the slopes of a pixel.
    vec2 cell = vec2(sqrt(alpha), sqrt(1.0 - clamp(dot(n, v), 0.0, 1.0))) * (63.0 / 64.0) + 0.5 / 64.0;
    vec4 matrix = textureLod(sampler2D(haylen_ltc_matrices, haylen_ltc_sampler), cell, 0.0);
    vec4 amplitude = textureLod(sampler2D(haylen_ltc_amplitudes, haylen_ltc_amplitudes_sampler), cell, 0.0);
    // The table keeps the inverse by its rows: its first row and first column, first row and last column, last row and first column and last row and last column, and its middle entry with the amplitudes.
    mat3 inverse = mat3(vec3(matrix.x, 0.0, matrix.z), vec3(0.0, amplitude.z, 0.0), vec3(matrix.y, 0.0, matrix.w));
    float specular = haylen_integrate_rectangle(inverse * frame, p, corners);
    float diffuse = haylen_integrate_rectangle(frame, p, corners);
    vec3 reflected = f0 * amplitude.x + (1.0 - f0) * amplitude.y;

    float distance = length(center - p);
    float ratio = distance / place.w;
    float ratio2 = ratio * ratio;
    float window = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);
    return (reflected * specular + diffuse_color * diffuse) * (haylen_light_colors[index].rgb * window * window);
}

#ifdef HAYLEN_OCCLUSION
// The occlusion image of the light of the screen at the pixel, which the lit surface reads once.
vec4 haylen_screen_shares = vec4(1.0);

// The share of the direct light of a directional, point or spot light that its contact shadows leave, from the channel of the occlusion image that its fourth extra names, or all of it for a light without them.
float haylen_contact_share(int index) {
    int channel = int(haylen_light_extras[index].w + 0.5);
    return channel == 1 ? haylen_screen_shares.g : (channel == 2 ? haylen_screen_shares.b : (channel == 3 ? haylen_screen_shares.a : 1.0));
}
#endif

// The direct light of a point or spot light, which fades with its distance and, for a spot, toward the edge of its cone, and which the shadows of a light that casts them and its contact shadows hold back.
vec3 haylen_light_point(int index, vec3 n, vec3 v, vec3 p, vec3 surface_normal, vec3 diffuse_color, vec3 f0, float alpha) {
    vec4 place = haylen_light_positions[index];
    vec3 to_light = place.xyz - p;
    float distance = length(to_light);
    vec3 l = to_light / max(distance, 0.0001);
    float fade = haylen_fade_with_distance(distance, place.w);
    vec4 extra = haylen_light_extras[index];
    int type = int(haylen_light_directions[index].w + 0.5);
    if (type == 2) {
        float along = clamp((dot(-l, haylen_light_directions[index].xyz) - extra.x) * extra.y, 0.0, 1.0);
        fade *= along * along;
    }
#ifdef HAYLEN_OCCLUSION
    fade *= haylen_contact_share(index);
#endif
#ifdef HAYLEN_SHADOWS
    int shadow = int(extra.z + 0.5) - 1;
    if (shadow >= 0 && fade > 0.0) {
        // A point light keeps the six faces of its cube in turn, and the point looks in the face of the axis along which it lies farthest from the light.
        if (type == 1) {
            vec3 away = abs(to_light);
            int face = away.x >= away.y && away.x >= away.z ? (to_light.x < 0.0 ? 0 : 1) : (away.y >= away.z ? (to_light.y < 0.0 ? 2 : 3) : (to_light.z < 0.0 ? 4 : 5));
            shadow += face;
        }
        fade *= haylen_sample_shadow(shadow, p, surface_normal, l, distance);
    }
#endif
    return haylen_reflect_light(n, v, l, diffuse_color, f0, alpha) * (haylen_light_colors[index].rgb * fade);
}

// The cluster of the pixel at the depth, by its tile across the image, counted from the top, and its slice of depth, or -1 past the far distance of the clusters, where no light with a position reaches.
int haylen_find_cluster(float depth) {
    if (depth >= haylen_cluster_slices.z) {
        return -1;
    }

    vec2 pixel = haylen_pixel_from_top();
    int column = min(int(pixel.x / haylen_cluster_tiles.x), 15);
    int row = min(int(pixel.y / haylen_cluster_tiles.y), 8);
    int slice = depth <= haylen_cluster_slices.x ? 0 : clamp(int(floor(log(depth / haylen_cluster_slices.x) * haylen_cluster_slices.y)), 0, 23);
    return (slice * 9 + row) * 16 + column;
}

// The color of an ambient or hemisphere light, which acts as a sky around the surface, seen when looking along a direction: the color of an ambient light from every side, and the color of the side of the sky of a hemisphere light that the direction points to, blended across the horizon.
vec3 haylen_sky_color(int index, vec3 facing) {
    vec4 direction = haylen_light_directions[index];
    vec3 color = haylen_light_colors[index].rgb;
    if (int(direction.w + 0.5) == 3) {
        return color;
    }
    return mix(haylen_light_extras[index].rgb, color, 0.5 - 0.5 * dot(facing, direction.xyz));
}

// The light of the surface: the direct light of each light without a position and of each light of the cluster of the pixel, which the shadows of a light that casts them hold back, and the light of the ambient and hemisphere lights, which act as a sky of their colors around the surface, whose diffuse light the occlusion darkens, since it comes from every side, and whose reflection it darkens by the narrower share that a surface reflects the sky from. A hemisphere light reflects the color of the side of its sky that the reflection of the view points to, turned toward the normal as the roughness spreads the reflection.
vec3 haylen_light_surface(vec3 n, vec3 v, vec3 p, vec3 surface_normal, vec3 base, float metallic, float roughness, float occlusion, float transmission, float ior) {
    // A dielectric reflects at a head-on view the share that its index of refraction gives, 0.04 for the default of 1.5, and the light that passes through a transmissive surface takes the place of the light it scatters.
    vec3 diffuse_color = base * (1.0 - metallic) * (1.0 - transmission);
    float reflectance = (ior - 1.0) / (ior + 1.0);
    vec3 f0 = mix(vec3(reflectance * reflectance), base, metallic);
    float alpha = max(roughness * roughness, kHaylenMinAlpha);
    float n_dot_v = max(dot(n, v), 0.0001);
    vec3 reflected = normalize(mix(reflect(-v, n), n, alpha));
    vec3 direct = vec3(0.0);
    vec3 ambient = vec3(0.0);
    vec3 sky = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);
#ifdef HAYLEN_OCCLUSION
    haylen_screen_shares = texelFetch(sampler2D(haylen_view_occlusion, haylen_view_occlusion_sampler), ivec2(gl_FragCoord.xy), 0);
#endif

    for (int index = 0; index < 128; ++index) {
        if (index >= count) {
            break;
        }

        vec4 direction = haylen_light_directions[index];
        vec3 color = haylen_light_colors[index].rgb;
        int type = int(direction.w + 0.5);
        if (type == 0) {
            float lit = 1.0;
#ifdef HAYLEN_SHADOWS
            int shadow = int(haylen_light_extras[index].z + 0.5) - 1;
            if (shadow >= 0) {
                lit = haylen_sample_sun_shadow(shadow, p, surface_normal, -direction.xyz);
            }
#endif
#ifdef HAYLEN_OCCLUSION
            lit *= haylen_contact_share(index);
#endif
            direct += haylen_reflect_light(n, v, -direction.xyz, diffuse_color, f0, alpha) * (color * lit);
        } else {
            ambient += haylen_sky_color(index, n);
            sky += haylen_sky_color(index, reflected);
        }
    }

    int cluster = haylen_find_cluster(dot(haylen_depth_row, vec4(p, 1.0)));
    if (cluster >= 0) {
        uint cell = uint(cluster);
        vec4 entry = texelFetch(sampler2D(haylen_cluster_table, haylen_cluster_table_sampler), ivec2(int(cell % 64u), int(cell / 64u)), 0) * 255.0 + 0.5;
        int first = int(entry.r) + int(entry.g) * 256 + int(entry.b) * 65536;
        int lights = int(entry.a);
        for (int index = 0; index < 128; ++index) {
            if (index >= lights) {
                break;
            }

            uint place = uint(first + index);
            int light = int(texelFetch(sampler2D(haylen_cluster_lights, haylen_cluster_lights_sampler), ivec2(int(place % 256u), int(place / 256u)), 0).r * 255.0 + 0.5);
            if (int(haylen_light_directions[light].w + 0.5) == 5) {
                direct += haylen_light_rectangle(light, n, v, p, diffuse_color, f0, alpha);
            } else {
                direct += haylen_light_point(light, n, v, p, surface_normal, diffuse_color, f0, alpha);
            }
        }
    }

#ifdef HAYLEN_OCCLUSION
    occlusion *= mix(1.0, haylen_screen_shares.r, haylen_screen_light.x);
#endif
    // A sky that gives a surface facing it the illuminance E has the radiance E / pi in every direction.
    vec3 diffuse_light = ambient * occlusion;
    vec3 mirrored = sky / kHaylenPi * haylen_occlude_reflection(n_dot_v, roughness, occlusion);
#ifdef HAYLEN_OCCLUSION
    // The indirect light of the screen adds the light it found and keeps the light of the sky for the share of its rays that found nothing, and the reflections of the screen replace the reflection of the sky by the share they found. An image of one texel gives its texel to every pixel.
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 bounce_last = textureSize(sampler2D(haylen_view_indirect, haylen_view_occlusion_sampler), 0) - 1;
    ivec2 found_last = textureSize(sampler2D(haylen_view_reflections, haylen_view_occlusion_sampler), 0) - 1;
    vec4 bounced = texelFetch(sampler2D(haylen_view_indirect, haylen_view_occlusion_sampler), min(pixel, bounce_last), 0);
    vec4 found = texelFetch(sampler2D(haylen_view_reflections, haylen_view_occlusion_sampler), min(pixel, found_last), 0);
    diffuse_light = diffuse_light * (1.0 - bounced.a) + bounced.rgb;
    mirrored = mirrored * (1.0 - found.a) + found.rgb;
#endif
    vec2 sky_share = haylen_reflect_sky(n_dot_v, roughness);
    return direct + diffuse_color / kHaylenPi * diffuse_light + mirrored * (f0 * sky_share.x + sky_share.y);
}
#endif

#ifdef HAYLEN_TRANSMISSION
// The share of the half size of the view, from its edges inward, over which the light behind a transmissive surface turns from the copy of the light of the view to the light of the sky, so what bends out of the view never ends at a hard line.
const float kHaylenTransmissionEdge = 0.1;

// The light of the sky that comes from a direction, the radiance E / pi of the ambient and hemisphere lights of the view, which shows behind a transmissive surface where its light comes from outside the view.
vec3 haylen_sky_light(vec3 direction) {
    vec3 sky = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);
    for (int index = 0; index < 128; ++index) {
        if (index >= count) {
            break;
        }

        if (int(haylen_light_directions[index].w + 0.5) != 0) {
            sky += haylen_sky_color(index, direction);
        }
    }
    return sky / kHaylenPi;
}

// Where the light that leaves the volume of a transmissive surface meets the scene, as a point, or as a direction with a w of 0: on the plane that faces the camera at the distance whose reciprocal the scene gives, inside the volume where the scene lies closer than the point where the light leaves, as the floor of a pool does, and along the light where nothing lies or the light runs away from the plane. The distance that the light crossed inside the volume comes back in `crossed`.
vec4 haylen_transmission_hit(vec3 p, vec3 inside, float chord, vec3 exit_point, vec3 leaving, float scene_inverse, out float crossed) {
    float exit_depth = dot(haylen_depth_row, vec4(exit_point, 1.0));
    if (exit_depth * scene_inverse > 1.0) {
        float entry_depth = dot(haylen_depth_row, vec4(p, 1.0));
        float inside_along = max(dot(haylen_depth_row.xyz, inside), 1e-4);
        crossed = clamp((1.0 - entry_depth * scene_inverse) / (inside_along * scene_inverse), 0.0, chord);
        return vec4(p + inside * crossed, 1.0);
    }

    crossed = chord;
    float along = dot(haylen_depth_row.xyz, leaving) * scene_inverse;
    if (along <= 0.0) {
        return vec4(leaving, 0.0);
    }
    return vec4(exit_point * along + leaving * (1.0 - exit_depth * scene_inverse), along);
}

// The point of the copy of the light of the view, from 0 to 1, where a point or a direction of the world shows, with the share of the copy it takes in its third number: 1 inside the view, fading to 0 at its edges and behind the camera.
vec3 haylen_transmission_place(vec4 hit) {
    vec4 clip = haylen_transmission_view_projection * hit;
    vec2 device = clip.xy / max(clip.w, 1e-6);
    if (haylen_transmission_pixels.z < 0.5) {
        device.y = -device.y;
    }
    float inside_view = clamp((1.0 - max(abs(device.x), abs(device.y))) / kHaylenTransmissionEdge, 0.0, 1.0);
    return vec3(device * 0.5 + 0.5, clip.w > 0.0 ? inside_view : 0.0);
}

// 1 over the distance of the opaque scene at a point of the view, from 0 to 1, blended between the four pixels of the depth of the G-buffer around it. On a flat surface 1 over the distance changes linearly across the screen, so the blend follows a floor or a wall seen at any angle without steps.
float haylen_transmission_scene(vec2 place, vec4 depth_numbers) {
    vec2 texel = place * haylen_transmission_pixels.xy - 0.5;
    vec2 corner = floor(texel);
    vec2 weight = texel - corner;
    ivec2 last = ivec2(haylen_transmission_pixels.xy) - 1;
    ivec2 first = clamp(ivec2(corner), ivec2(0), last);
    ivec2 second = clamp(ivec2(corner) + 1, ivec2(0), last);
    float top_left = haylen_scene_inverse_distance(texelFetch(sampler2D(haylen_view_depth, haylen_view_occlusion_sampler), first, 0).r, depth_numbers);
    float top_right = haylen_scene_inverse_distance(texelFetch(sampler2D(haylen_view_depth, haylen_view_occlusion_sampler), ivec2(second.x, first.y), 0).r, depth_numbers);
    float bottom_left = haylen_scene_inverse_distance(texelFetch(sampler2D(haylen_view_depth, haylen_view_occlusion_sampler), ivec2(first.x, second.y), 0).r, depth_numbers);
    float bottom_right = haylen_scene_inverse_distance(texelFetch(sampler2D(haylen_view_depth, haylen_view_occlusion_sampler), second, 0).r, depth_numbers);
    return mix(mix(top_left, top_right, weight.x), mix(bottom_left, bottom_right, weight.x), weight.y);
}

// The light behind a transmissive surface that passes through it. The ray of the view bends into the surface by the index of refraction and crosses the volume that the refraction describes, as thick as the thickness: a thin wall lets it through as it came, a sphere tangent to the surface at the point bends it out again where it leaves, as far from the center as it came in, so it never reflects inside, and a slab lets it out parallel to how it came in. The light that leaves meets the scene on the plane of the opaque surface behind the pixel, which the depth of the G-buffer holds, and once more on the plane of the surface it reached there, and the copy of the light of the view shows what lies at that point, or the light of the sky where the point lies outside the view. The copy blurs by the roughness of the material as the index of refraction spreads it, and by how far the first guess moves across the pixel, so a view that the volume shrinks never sparkles. The light takes the base color, the attenuation color over the distance it crossed, and the share that the surface does not reflect.
vec3 haylen_transmit_light(vec3 n, vec3 v, vec3 p, vec3 base, float metallic, float roughness, float transmission, float ior, int refraction, float thickness, vec3 attenuation_color, float attenuation, vec4 depth_numbers) {
    vec3 inside = refract(-v, n, 1.0 / ior);
    float entering = max(-dot(n, inside), 1e-4);
    float chord = 0.0;
    vec3 leaving = -v;
    if (thickness > 0.0 && refraction == kHaylenRefractionSphere) {
        // Where the rounding of a grazing ray would leave no light, the light leaves along the sphere, the limit of the exact ray.
        chord = thickness * entering;
        vec3 exit_normal = normalize(inside * chord + n * (thickness * 0.5));
        float cosine = dot(inside, exit_normal);
        float k = max(1.0 - ior * ior * (1.0 - cosine * cosine), 0.0);
        leaving = normalize(ior * inside + (sqrt(k) - ior * cosine) * exit_normal);
    } else if (thickness > 0.0 && refraction == kHaylenRefractionPlanar) {
        chord = thickness / entering;
    }
    vec3 exit_point = p + inside * chord;

    float crossed = 0.0;
    float scene = haylen_scene_inverse_distance(texelFetch(sampler2D(haylen_view_depth, haylen_view_occlusion_sampler), ivec2(gl_FragCoord.xy), 0).r, depth_numbers);
    vec3 guess = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, scene, crossed));
    float reached_scene = haylen_transmission_scene(guess.xy, depth_numbers);
    vec3 place = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, reached_scene, crossed));

    vec2 guess_texels = guess.xy * haylen_transmission_pixels.xy;
    float footprint = max(length(dFdx(guess_texels)), length(dFdy(guess_texels)));
    float spread = roughness * clamp(ior * 2.0 - 2.0, 0.0, 1.0);
    float level = max(log2(max(haylen_transmission_pixels.x, haylen_transmission_pixels.y)) * spread, log2(max(footprint, 1.0)));
    vec3 copied = textureLod(sampler2D(haylen_view_copy, haylen_view_copy_sampler), place.xy, min(level, haylen_transmission_pixels.w - 1.0)).rgb;
    if (haylen_light_counts.z > 0.5) {
        copied = haylen_expand_light(copied);
    }
    vec3 behind = mix(haylen_sky_light(leaving), copied / haylen_eye.w, place.z);

    vec3 tint = attenuation > 0.0 ? pow(attenuation_color, vec3(crossed * attenuation)) : vec3(1.0);
    float reflectance = (ior - 1.0) / (ior + 1.0);
    float f0 = reflectance * reflectance;
    float fresnel = f0 + (1.0 - f0) * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 5.0);
    return behind * base * tint * (transmission * (1.0 - metallic) * (1.0 - fresnel));
}
#endif
@end
