// The painted sky of the cove: a gradient from the horizon to the zenith, a sun and a moon with a soft ring, stars that come out at night and flat clouds that drift, on the sky dome contract of the engine.
@include haylen/3d/skydome3d.glsl

@block surface_vertex
@include_block haylen_skydome3d_vertex

void haylen_vertex(inout HaylenVertex v) {
    haylen_skydome(v);
}
@end

@block surface_fragment
@include_block haylen_skydome3d_fragment

// The colors in linear light. The alpha of the light is the share of the sun or the moon that shows, the alpha of the clouds how much of the sky they cover, and the alpha of the direction whether the disc is the moon, 1, or the sun, 0.
layout(binding=6) uniform island_sky {
    vec4 sky_zenith;
    vec4 sky_horizon;
    vec4 sky_light;
    vec4 sky_direction;
    vec4 sky_clouds;
    vec4 sky_stars;
};

float sky_hash(vec2 cell) {
    vec2 turned = fract(cell * vec2(0.1031, 0.1137));
    turned += dot(turned, turned.yx + 33.33);
    return fract((turned.x + turned.y) * turned.x);
}

float sky_noise(vec2 point) {
    vec2 cell = floor(point);
    vec2 inner = fract(point);
    vec2 blend = inner * inner * (3.0 - 2.0 * inner);
    float low = mix(sky_hash(cell), sky_hash(cell + vec2(1.0, 0.0)), blend.x);
    float high = mix(sky_hash(cell + vec2(0.0, 1.0)), sky_hash(cell + vec2(1.0, 1.0)), blend.x);
    return mix(low, high, blend.y);
}

// The height of the clouds over a point of their layer, from two sizes of billows.
float sky_billows(vec2 point) {
    return sky_noise(point) * 0.65 + sky_noise(point * 2.3 + 7.0) * 0.35;
}

// The stars of a direction: one round dot in some of the cells of a grid around the up axis, which twinkles slowly.
float sky_dots(vec3 direction, float time) {
    vec2 point = vec2(atan(direction.z, direction.x) * 24.0, asin(clamp(direction.y, -1.0, 1.0)) * 28.0);
    vec2 cell = floor(point);
    float seed = sky_hash(cell + 19.0);
    vec2 middle = vec2(0.3) + 0.4 * vec2(sky_hash(cell + 3.0), sky_hash(cell + 11.0));
    vec2 offset = fract(point) - middle;
    offset.x *= max(0.2, cos(asin(clamp(direction.y, -1.0, 1.0))));
    float reach = length(offset);
    float size = 0.05 + 0.05 * fract(seed * 17.0);
    float edge = max(fwidth(point.y), 0.01);
    float dot_share = 1.0 - smoothstep(size, size + edge, reach);
    float twinkle = 0.75 + 0.25 * sin(time * 1.3 + seed * 40.0);
    return step(0.72, seed) * dot_share * twinkle;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 direction = haylen_sky_direction(f);
    float height = max(direction.y, 0.0);
    vec3 color = mix(sky_horizon.rgb, sky_zenith.rgb, pow(height, 0.55));

    float stars = sky_dots(direction, f.time) * smoothstep(0.04, 0.3, direction.y);
    color += sky_stars.rgb * stars * sky_stars.a;

    // The disc of the sun is wide and warm, and the one of the moon has a bite of shade on one side.
    float toward = dot(direction, sky_direction.xyz);
    float angle = acos(clamp(toward, -1.0, 1.0));
    float disc = 1.0 - smoothstep(0.052, 0.056, angle);
    vec3 side = normalize(sky_direction.xyz + vec3(0.026, 0.02, 0.0));
    float bite = 1.0 - smoothstep(0.050, 0.054, acos(clamp(dot(direction, side), -1.0, 1.0)));
    disc *= 1.0 - bite * sky_direction.a;
    float ring = pow(max(toward, 0.0), 90.0) * 0.35 + pow(max(toward, 0.0), 12.0) * 0.16;
    color += sky_light.rgb * sky_light.a * ring;
    color = mix(color, sky_light.rgb * 2.2, disc * sky_light.a);

    // The clouds lie on a flat layer, lit from above with one step of shade below, and end before the horizon.
    vec2 layer = direction.xz / (height + 0.18) * 1.5 + vec2(f.time * 0.006, f.time * 0.002);
    float billows = sky_billows(layer);
    float start = 1.0 - sky_clouds.a;
    float cover = smoothstep(start, start + 0.05, billows) * smoothstep(0.03, 0.2, direction.y);
    float shade = smoothstep(start + 0.05, start + 0.13, sky_billows(layer + vec2(0.05, 0.09)));
    vec3 cloud = sky_clouds.rgb * mix(1.0, 0.84, shade);
    color = mix(color, cloud, cover * 0.92);

    s.base_color = color;
}
@end
